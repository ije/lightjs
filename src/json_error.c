// Finds out why JSON.parse rejected a text. The parser only knows that it did.
#include "embed.h"
#include <stdio.h>
#include <string.h>

typedef const unsigned char *text_t;

typedef struct {
  text_t at;
  const char *reason;  // NULL for a token that nothing explains
} json_scan;

// The first byte of U+0000, which no other character has.
#define NUL_LEAD 0xc0
// The first bytes from here on start characters above U+00FF.
#define WIDE_LEAD 0xc4
#define FAIL(why) return s->reason = (why), 0

static int json_digit(int c) {
  return c >= '0' && c <= '9';
}

static void json_space(json_scan *s) {
  while (*s->at == ' ' || *s->at == '\t' || *s->at == '\n' || *s->at == '\r') s->at++;
}

static int json_string(json_scan *s) {
  for (s->at++; *s->at != '"'; s->at++) {
    if (!*s->at) FAIL("Unterminated string");
    if (*s->at < 32 || *s->at == NUL_LEAD) FAIL("Bad control character in string literal");
    if (*s->at != '\\') continue;
    if (!*++s->at) return 0;
    if (*s->at == 'u') {
      for (int i = 0; i < 4; i++) {
        int c = *++s->at | 32;
        if (!json_digit(*s->at) && (c < 'a' || c > 'f')) FAIL("Bad Unicode escape");
      }
    } else if (*s->at >= WIDE_LEAD) {
      return 0;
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

static int json_word(json_scan *s, const char *word) {
  while (*word && *s->at == (unsigned char)*word) s->at++, word++;
  if (!*word) return 1;
  if (*s->at == '-' || json_digit(*s->at)) FAIL("Unexpected number");
  if (*s->at == '"') FAIL("Unexpected string");
  return 0;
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
    } else {
      const char *word = c == 't' ? "true" : c == 'f' ? "false" : c == 'n' ? "null" : NULL;
      if (!word || !json_word(s, word)) return 0;
    }
    for (;;) {
      json_space(s);
      if (!depth) {
        if (*s->at) FAIL("Unexpected non-whitespace character after JSON");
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

static int json_size(int lead) {
  return lead < 0xc0 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
}

// Count the UTF-16 units before a place.
static int json_count(text_t p, text_t end) {
  int units = 0;
  for (; p < end; p++) units += ((*p & 0xc0) != 0x80) + (*p >= 0xf0);
  return units;
}

// Copy UTF-16 units of the text. Half of a pair becomes a lone surrogate.
// The copy needs three bytes for each unit and one for the end.
static void json_units(char *out, text_t p, int start, int count) {
  for (int size; count > 0 && *p; p += size) {
    int units = 1 + (*p >= 0xf0);
    size = json_size(*p);
    if (start >= units) {
      start -= units;
      continue;
    }
    if (units == 2 && (start || count == 1)) {
      int c = (p[0] & 7) << 18 | (p[1] & 63) << 12 | (p[2] & 63) << 6 | (p[3] & 63);
      int half = start ? 0xdc00 | (c & 1023) : 0xd7c0 + (c >> 10);
      *out++ = (char)0xed;
      *out++ = (char)(0x80 | (half >> 6 & 63));
      *out++ = (char)(0x80 | (half & 63));
      count--;
    } else {
      memcpy(out, p, (size_t)size);
      out += size;
      count -= units;
    }
    start = 0;
  }
  *out = 0;
}

// Write the message of V8 for a text that is not JSON.
// Returns its length. out has room for 512 bytes.
__attribute__((visibility("hidden"))) ENGINE_ABI int js_json_error(const char *source, char *out, int raw) {
  char open[1024];
  text_t text = (text_t)source, p;
  json_scan s = {text, NULL};
  if (raw && (!*text || strchr("\t\n\r ", *text) || strchr("\t\n\r ", text[strlen(source) - 1])))
    return snprintf(out, 512, "Invalid value for JSON.rawJSON");
  // Only a primitive is raw JSON. The scan stops at the bracket.
  if (!raw || (*text != '{' && *text != '[')) json_text(&s, open, sizeof open);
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
  char token[4], part[64];
  int at = json_count(text, s.at), end = json_count(text, text + strlen(source));
  int head = end > 20 && at >= 10, tail = end > 20 && at + 10 < end, from = head ? at - 10 : 0;
  json_units(token, s.at, 0, 1);
  json_units(part, text, from, (tail ? at + 10 : end) - from);
  return snprintf(out, 512, "Unexpected token '%s', %s\"%s\"%s is not valid JSON", token, head ? "..." : "", part,
    tail ? "..." : "");
}
