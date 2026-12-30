// Finds out why JSON.parse rejected a text. The parser only knows that it did.
#include "embed.h"
#include <stdio.h>
#include <string.h>

typedef const unsigned char *text_t;

typedef struct {
  text_t at;
  const char *reason;  // NULL for a token that nothing explains
} json_scan;

#define FAIL(why) return s->reason = (why), 0

static const char json_trailing[] = "Unexpected non-whitespace character after JSON";

static int json_digit(int c) {
  return c >= '0' && c <= '9';
}

static void json_space(json_scan *s) {
  while (*s->at == ' ' || *s->at == '\t' || *s->at == '\n' || *s->at == '\r') s->at++;
}

// C0 80 is U+0000 in WTF-8.
static int json_string(json_scan *s) {
  for (s->at++; *s->at != '"'; s->at++) {
    if (!*s->at) FAIL("Unterminated string");
    if (*s->at < 32 || *s->at == 0xc0) FAIL("Bad control character in string literal");
    if (*s->at != '\\') continue;
    if (!*++s->at) return 0;
    if (*s->at == 'u') {
      for (int i = 0; i < 4; i++) {
        int c = *++s->at | 32;
        if (!json_digit(*s->at) && (c < 'a' || c > 'f')) FAIL("Bad Unicode escape");
      }
    } else if (!strchr("\"\\/bfnrt", *s->at)) {
      FAIL("Bad escaped character");
    }
  }
  s->at++;
  return 1;
}

static int json_number(json_scan *s) {
  if (*s->at == '-' && !json_digit(*++s->at)) FAIL("No number after minus sign");
  if (*s->at++ == '0' && json_digit(*s->at)) FAIL("Unexpected number");
  while (json_digit(*s->at)) s->at++;
  if (*s->at == '.') {
    if (!json_digit(*++s->at)) FAIL("Unterminated fractional number");
    while (json_digit(*s->at)) s->at++;
  }
  if ((*s->at | 32) == 'e') {
    s->at++;
    if (*s->at == '+' || *s->at == '-') s->at++;
    if (!json_digit(*s->at)) FAIL("Exponent part is missing a number");
    while (json_digit(*s->at)) s->at++;
  }
  return 1;
}

static int json_word(json_scan *s) {
  const char *word = *s->at == 't' ? "true" : *s->at == 'f' ? "false" : "null";
  while (*word && *s->at == (unsigned char)*word) s->at++, word++;
  return !*word;
}

// Read the key and the colon of a member.
static int json_key(json_scan *s, const char *why) {
  json_space(s);
  if (*s->at != '"') FAIL(why);
  if (!json_string(s)) return 0;
  json_space(s);
  if (*s->at != ':') FAIL("Expected ':' after property name");
  s->at++;
  return 1;
}

// The brackets that are open need a byte each. Below limit levels, the reason
// stays unknown.
static int json_text(json_scan *s, char *open, size_t limit) {
  size_t depth = 0;
  for (;;) {
    json_space(s);
    int c = *s->at;
    if (c == '{' || c == '[') {
      if (depth == limit) return 0;
      s->at++;
      json_space(s);
      if (*s->at != c + 2) {
        open[depth++] = (char)c;
        if (c == '{' && !json_key(s, "Expected property name or '}'")) return 0;
        continue;
      }
      s->at++;
    } else if (c == '"') {
      if (!json_string(s)) return 0;
    } else if (c == '-' || json_digit(c)) {
      if (!json_number(s)) return 0;
    } else if (!json_word(s)) {
      return 0;
    }
    for (;;) {
      json_space(s);
      if (!depth) {
        if (*s->at) FAIL(json_trailing);
        return 1;
      }
      int object = open[depth - 1] == '{';
      if (*s->at == ',') {
        s->at++;
        if (object && !json_key(s, "Expected double-quoted property name")) return 0;
        break;
      }
      if (*s->at != (object ? '}' : ']'))
        FAIL(object ? "Expected ',' or '}' after property value" : "Expected ',' or ']' after array element");
      s->at++;
      depth--;
    }
  }
}

// Move by one UTF-16 unit, or by both units of a character.
static text_t json_step(text_t p, int way) {
  do p += way;
  while ((*p & 0xc0) == 0x80);
  return p;
}

// Write the message of V8 for a text that is not JSON.
// Returns its length. out has room for 512 bytes.
__attribute__((visibility("hidden"))) ENGINE_ABI int js_json_error(const char *source, char *out, int raw) {
  char open[1024];
  text_t text = (text_t)source, p;
  json_scan s = {text, NULL};
  // Only a primitive without space around it is raw JSON.
  int primitive = !raw || !strchr("\t\n\r {[", *text), valid = primitive && json_text(&s, open, sizeof open);
  if (raw && (!*text || valid || s.reason == json_trailing)) return snprintf(out, 512, "Invalid value for JSON.rawJSON");
  if (s.reason) {
    int position = 0, line = 1, start = 0;
    for (p = text; p < s.at; p++) {
      if ((*p & 0xc0) != 0x80) position += *p >= 0xf0 ? 2 : 1;
      if (*p == '\n' || (*p == '\r' && p[1] != '\n')) line++, start = position;
    }
    return snprintf(out, 512, "%s%s at position %d (line %d column %d)", s.reason,
      strstr(s.reason, "JSON") ? "" : " in JSON", position, line, position - start + 1);
  }
  if (!*s.at) return snprintf(out, 512, "Unexpected end of JSON input");
  static const char *const words[] = {"undefined", "NaN", "Infinity", "[object Object]"};
  for (int i = 0; i < 4; i++)
    if (!strcmp(source, words[i])) return snprintf(out, 512, "\"%s\" is not valid JSON", source);
  // Show ten units on both sides of the token in a text of more than twenty.
  text_t from = s.at, to = s.at, end;
  int before = 0, after = 0, size = (int)(json_step(s.at, 1) - s.at);
  while (from > text && before < 10) from = json_step(from, -1), before += *from >= 0xf0 ? 2 : 1;
  while (*to && after < 10) after += *to >= 0xf0 ? 2 : 1, to = json_step(to, 1);
  int more = 0;
  for (p = text; *p && more < 21; p = json_step(p, 1)) more += *p >= 0xf0 ? 2 : 1;
  end = to;
  if (more < 21) {
    from = text;
    end = text + strlen(source);
  }
  return snprintf(out, 512, "Unexpected token '%.*s', %s\"%.*s\"%s is not valid JSON", size, s.at,
    from > text ? "..." : "", (int)(end - from), from, *end ? "..." : "");
}
