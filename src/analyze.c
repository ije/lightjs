// ljs_analyze: the tokens, the requests and the types of a source. The parser
// calls the hooks below while ANALYSIS is set (parser_analysis.inc).
#include "debug.h"
#include <stdlib.h>
#include <string.h>

__attribute__((visibility("hidden"))) int js_compile_analysis(ljs_script **out, const char *source, int module, const char *jsx, void *analysis);
__attribute__((visibility("hidden"))) void js_free_analysis(ljs_script *s);

// A token while the parser runs.
struct token {
  uint32_t start, end;
  uint32_t next;   // start of the token after the statement or expression, or 0
  uint32_t value;  // text of a string, relative to the script
  uint16_t kind;   // TOK_*
  uint8_t erased;  // ERASED_*
  uint8_t flags;   // LJS_TOKEN_*
};

struct analysis {
  uint32_t flags, error, done;
  uintptr_t attempt, field;
  struct token *tokens;
  size_t count, capacity;
  uint32_t prefix;  // bytes before the source
  int module;       // has an import or export that is only types
};

_Static_assert(offsetof(struct analysis, error) == ANALYSIS_ERROR && offsetof(struct analysis, done) == ANALYSIS_DONE &&
  offsetof(struct analysis, attempt) == ANALYSIS_TRY && offsetof(struct analysis, field) == ANALYSIS_FIELD &&
  ANALYSIS_TYPESCRIPT == LJS_ANALYZE_TYPESCRIPT && ANALYSIS_ASSIGN == LJS_ANALYZE_ASSIGN, "analysis layout");

// Set in erased for the first token of a range.
#define ERASED_FIRST 128

#define STATE(s) ((struct analysis *)WORD(s, ANALYSIS))
#define OFFSET(s, p) ((uint32_t)((uintptr_t)(p) - WORD(s, SOURCE)))

// Common JS code can use return, and sloppy syntax that modules don't have.
#define PREFIX "(function(){"
#define SUFFIX "\n})"

// The parser went from the token at BEFORE, which ends at END, to a token K
// that ends at P. After a peek or a second parse it goes back first.
ENTRY void js_analysis_token(ljs_script *s, uintptr_t end, uintptr_t before, uintptr_t p, uint64_t k) {
  struct analysis *a = STATE(s);
  uint32_t from = OFFSET(s, end), current = OFFSET(s, before);
  size_t n = a->count;
  while (n && (a->tokens[n - 1].start >= from || a->tokens[n - 1].start > current)) n--;
  // The parser itself reads the rest of a regular expression, a template and JSX text.
  if (n && a->tokens[n - 1].start == current) {
    a->tokens[n - 1].end = from;
    // A lookahead could have marked it.
    if ((a->tokens[n - 1].erased & ~ERASED_FIRST) != ERASED_SPECIFIER) a->tokens[n - 1].erased = 0;
  }
  if (n == a->capacity) {
    size_t capacity = n ? n * 2 : 1024;
    struct token *list = realloc(a->tokens, capacity * sizeof *list);
    if (!list) {
      a->error = ANALYSIS_MEMORY;
      a->count = n;
      return;
    }
    a->tokens = list;
    a->capacity = capacity;
  }
  a->count = n + 1;
  a->tokens[n] = (struct token){
    .start = OFFSET(s, WORD(s, TOK_START)), .end = OFFSET(s, p), .kind = k,
    .value = k == TOK_STRING ? (uintptr_t)POINTER(WORD(s, TOK_VALUE)) - (uintptr_t)s : 0,
    .flags = WORD(s, TOK_NL) ? LJS_TOKEN_NEWLINE : 0
  };
}

// The first token that starts at START or later.
static size_t find(struct analysis *a, uint32_t start) {
  size_t low = 0, high = a->count;
  // Most ranges are short and end at the last token.
  for (size_t step = 8; step < high; step *= 4)
    if (a->tokens[high - step].start < start) {
      low = high - step;
      break;
    }
  while (low < high) {
    size_t middle = (low + high) / 2;
    if (a->tokens[middle].start < start) low = middle + 1;
    else high = middle;
  }
  return low;
}

static int is_word(ljs_script *s, const struct token *t, const char *word) {
  size_t length = strlen(word);
  return t->end - t->start == length && !memcmp((char *)WORD(s, SOURCE) + t->start, word, length);
}

ENTRY void js_analysis_erase(ljs_script *s, uintptr_t start, uint64_t kind) {
  struct analysis *a = STATE(s);
  size_t from = find(a, OFFSET(s, start)), to = find(a, OFFSET(s, WORD(s, TOK_START)));
  if (from == to) return;
  if (kind == ERASED_SPECIFIER) {
    if (to < a->count && a->tokens[to].kind == ',') to++;
  } else if (kind == ERASED_STATEMENT) {
    // The words before the part that the parser skipped
    for (; from; from--) {
      struct token *t = a->tokens + from - 1;
      if (t->kind != TOK_IMPORT && t->kind != TOK_EXPORT && t->kind != TOK_DEFAULT && !is_word(s, t, "type")) break;
    }
    a->module |= a->tokens[from].kind == TOK_IMPORT || a->tokens[from].kind == TOK_EXPORT;
  } else if (kind == ERASED_MEMBER && from && is_word(s, a->tokens + from - 1, "static")) from--;
  a->tokens[from].erased = kind | ERASED_FIRST;
  while (++from < to) a->tokens[from].erased = kind;
}

ENTRY void js_analysis_extent(ljs_script *s, uintptr_t start, uint64_t statement) {
  struct analysis *a = STATE(s);
  size_t i = find(a, OFFSET(s, start));
  if (i == a->count) return;
  a->tokens[i].next = OFFSET(s, WORD(s, TOK_START));
  if (statement) a->tokens[i].flags |= LJS_TOKEN_STATEMENT;
}

ENTRY void js_analysis_function(ljs_script *s, uintptr_t start, uintptr_t end) {
  struct analysis *a = STATE(s);
  if (OFFSET(s, start) < a->prefix) return;
  for (size_t i = find(a, OFFSET(s, start)), to = find(a, OFFSET(s, end)); i < to; i++)
    a->tokens[i].flags |= LJS_TOKEN_FUNCTION;
}

// Write spaces over a range. Line breaks and tabs stay. A longer character
// becomes spaces of as many bytes and UTF-16 units, so all offsets and columns
// stay too.
static void blank(char *p, char *end) {
  while (p < end) {
    unsigned char c = *p;
    size_t n = c < 0xc0 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    if (n > (size_t)(end - p)) n = end - p;
    if (n == 1) {
      if (c != '\n' && c != '\r' && c != '\t') *p = ' ';
    } else if (n == 2) memcpy(p, "\xc2\xa0", 2);
    else if (n == 4) memcpy(p, " \xef\xbb\xbf", 4);
    else if (memcmp(p, "\xe2\x80\xa8", 3) && memcmp(p, "\xe2\x80\xa9", 3)) memcpy(p, "\xe2\x80\x82", 3);
    p += n;
  }
}

// Whether a line ends between two places.
static int has_break(const char *p, const char *end) {
  for (; p < end; p++)
    if (*p == '\n' || *p == '\r' || (end - p > 2 && !memcmp(p, "\xe2\x80", 2) && (p[2] & 0xfe) == (char)0xa8)) return 1;
  return 0;
}

// Erase the types in CODE and drop their tokens. Returns an error or 0.
static int erase(struct analysis *a, char *code, size_t *place) {
  const char *source = code;
#define WORD_IS(t, word) ((t)->end - (t)->start == sizeof(word) - 1 && !memcmp(source + (t)->start, word, sizeof(word) - 1))
  size_t count = 0;
  for (size_t i = 0; i < a->count;) {
    struct token *t = a->tokens + i;
    if (!t->erased) {
      a->tokens[count++] = *t;
      i++;
      continue;
    }
    int kind = t->erased & ~ERASED_FIRST;
    size_t end = i + 1;
    while (end < a->count && a->tokens[end].erased == kind) end++;
    const struct token *previous = count ? a->tokens + count - 1 : NULL;
    const struct token *next = end < a->count && !a->tokens[end].erased ? a->tokens + end : NULL;
    char *from = code + t->start, *to = code + a->tokens[end - 1].end;
    uint16_t last = previous ? previous->kind : ';', k = next ? next->kind : 0;
    char first = next ? code[next->start] : 0;
    int newline = previous && next && has_break(code + previous->start, code + next->start);
    int follows = first == '(' || first == '[' || first == '`', put = 0;
    char old = *from;
    blank(from, to);
    switch (kind) {
    case ERASED_AS:
      if (follows && newline) put = ';';
      break;
    case ERASED_STATEMENT:
      follows |= first == '+' || first == '-' || first == '/' || first == '<';
      if (follows && last != ';') put = ';';
      break;
    case ERASED_MODIFIER:
      if (previous && WORD_IS(previous, "static")) break;
      // fall through
    case ERASED_MEMBER:
      if ((first == '[' || first == '*' || k == TOK_IN || k == TOK_INSTANCEOF) && last != ';' && last != '{') put = ';';
      break;
    case ERASED_ASSERTION:
      if (newline && (last == TOK_RETURN || last == TOK_THROW || last == TOK_YIELD)) {
        *place = t->start;
        return ANALYSIS_ASSERTION;
      }
      // Without the type, a brace would start a block, and a function a declaration.
      if ((last == TOK_ARROW || t->flags & LJS_TOKEN_STATEMENT) && (first == '{' || k == TOK_FUNCTION || k == TOK_CLASS))
        memcpy(from, "0||", 3);
      break;
    case ERASED_TYPE:
      if (!newline) break;
      if (last == ')' && k == TOK_ARROW) {
        // The arrow must be on the line of the parenthesis.
        code[previous->start] = ' ';
        char *p = to - 1;
        while ((*p & 0xc0) == 0x80) p--;
        *p++ = ')';
        if (to - p == 1) *p = ' ';
        else if (to - p == 2) memcpy(p, "\xc2\xa0", 2);
        else if (to - p == 3) memcpy(p, "\xe2\x80\x82", 3);
      } else if (old == '<' && first == '(' && (last == TOK_RETURN || last == TOK_THROW || last == TOK_YIELD ||
                 (last == TOK_NAME && WORD_IS(previous, "async")))) {
        code[next->start] = ' ';
        put = '(';
      } else if (old == ':' && last == TOK_NAME && k != ';' && k != '}' && k != '=' && k != ',' && k != ')' &&
                 (WORD_IS(previous, "get") || WORD_IS(previous, "set") || WORD_IS(previous, "static") || WORD_IS(previous, "accessor")))
        put = ';';  // Else get: T would be a modifier of the next member.
      break;
    }
    if (put) *from = put;
    i = end;
  }
  a->count = count;
  return 0;
#undef WORD_IS
}

// Replace the engine's kinds. A token of JSX can have the text after it.
static void classify(struct analysis *a, const char *source, ljs_token *out, size_t *count) {
  size_t n = 0, depth = 0;
  for (size_t i = 0; i < a->count; i++) {
    struct token *t = a->tokens + i;
    uint32_t length = t->end - t->start;
    const char *text = source + t->start;
    ljs_token token = {t->start, t->end, t->next, LJS_TOKEN_PUNCTUATOR, t->flags};
    if (t->kind == TOK_NAME || t->kind >= TOK_KEYWORD) token.kind = LJS_TOKEN_NAME;
    else if (t->kind == TOK_NUMBER) token.kind = LJS_TOKEN_NUMBER;
    else if (t->kind == TOK_STRING) token.kind = LJS_TOKEN_STRING;
    else if (t->kind == TOK_PRIVATE) token.kind = LJS_TOKEN_PRIVATE;
    else if (t->kind == '{') a->tokens[depth++].erased = 0;
    else if (*text == '`' || (t->kind == '}' && depth && a->tokens[--depth].erased)) {
      // Nothing is erased now, so the open braces of templates are noted there.
      token.kind = LJS_TOKEN_TEMPLATE;
      if (text[length - 1] == '{') a->tokens[depth++].erased = 1;
    } else if (t->kind == '}') token.end = t->start + 1;
    else if (*text == '/' && length > 2) token.kind = LJS_TOKEN_REGEXP;
    else if (t->kind == '>') token.end = t->start + 1;
    else if (t->kind == '=' && length > 1) {
      token.end = t->start + 1;
      out[n++] = token;
      uint32_t at = 1;
      while (text[at] != '"' && text[at] != '\'') at++;
      token = (ljs_token){t->start + at, t->end, 0, LJS_TOKEN_STRING, t->flags};
    }
    out[n++] = token;
  }
  *count = n;
}

// Collect the requests. Their text goes behind the list.
static int collect(ljs_script *s, struct analysis *a, ljs_analysis *out) {
  size_t strings = 0, bytes = 0, count = 0;
  for (size_t i = 0; i < a->count; i++) {
    if (a->tokens[i].kind != TOK_STRING) continue;
    strings++;
    bytes += a->tokens[i].end - a->tokens[i].start;
  }
  // An escape is never shorter than its character.
  ljs_request *list = out->requests = malloc(strings * sizeof *list + bytes + 1);
  if (!list) return 0;
  char *text = (char *)(list + strings);
  const struct token *end = a->tokens + a->count;
  for (const struct token *t = a->tokens; t + 1 < end; t++) {
    // A key or a member can have these names too.
    if (t->kind != TOK_IMPORT && t->kind != TOK_EXPORT) continue;
    const struct token *u = t + 1, *name = NULL, *last = t;
    uint8_t kind;
    if (t->flags & LJS_TOKEN_STATEMENT && u->kind != '(' && u->kind != '.') {
      out->module = 1;
      while (last + 1 < end && last[1].start < t->next) last++;
      if (t->kind == TOK_EXPORT) {
        if (u->kind != '{' && u->kind != '*') continue;
        kind = u->kind == '*' && !is_word(s, u + 1, "as") ? LJS_REQUEST_EXPORT_ALL : LJS_REQUEST_EXPORT;
      } else if (is_word(s, u, "defer") && u[1].kind == '*') kind = LJS_REQUEST_DEFER;
      else if (is_word(s, u, "source") && u[1].kind == TOK_NAME && (!is_word(s, u + 1, "from") || is_word(s, u + 2, "from")))
        kind = LJS_REQUEST_SOURCE;
      else kind = LJS_REQUEST_IMPORT;
      if (u->kind == TOK_STRING) name = u;
      for (int depth = 0; u < last && !name; u++) {
        depth += (u->kind == '{') - (u->kind == '}');
        if (!depth && u[1].kind == TOK_STRING && is_word(s, u, "from")) name = u + 1;
      }
    } else if (t->kind == TOK_IMPORT && (t == a->tokens || (t[-1].kind != '.' && t[-1].kind != TOK_OPTIONAL))) {
      kind = LJS_REQUEST_DYNAMIC;
      if (u->kind == '.' && end - u > 2) {
        if (is_word(s, u + 1, "defer")) kind = LJS_REQUEST_DYNAMIC_DEFER;
        else if (is_word(s, u + 1, "source")) kind = LJS_REQUEST_DYNAMIC_SOURCE;
        u += 2;
      }
      if (u->kind == '(' && end - u > 2 && u[1].kind == TOK_STRING && (u[2].kind == ',' || u[2].kind == ')')) name = u + 1;
      int depth = 0;
      for (last = u; name && last + 1 < end; last++) {
        depth += (last->kind == '(' || last->kind == '{' || last->kind == '[') - (last->kind == ')' || last->kind == '}' || last->kind == ']');
        if (!depth) break;
      }
    }
    if (!name) continue;
    list[count++] = (ljs_request){text, t->start, last->end, name->start, name->end, kind};
    text = stpcpy(text, (char *)s + name->value) + 1;
  }
  out->request_count = count;
  return 1;
}

// Parse SOURCE as a module, or as the body of a function in a script.
// Returns LJS_OK, or an error with *PLACE and the kind in *ERROR.
static int parse(ljs_analysis *out, const char *source, size_t length, unsigned flags, int module, size_t *place, uint32_t *error) {
  size_t prefix = module ? 0 : sizeof PREFIX - 1;
  struct analysis a = {.flags = flags, .prefix = prefix};
  char *text = malloc(length + sizeof PREFIX + sizeof SUFFIX);
  if (!text) return LJS_LIMIT;
  memcpy(text, PREFIX, prefix);
  memcpy(text + prefix, source, length);
  strcpy(text + prefix + length, module ? "" : SUFFIX);
  int hashbang = !strncmp(source, "#!", 2);
  if (hashbang && !module) memcpy(text + prefix, "//", 2);
  ljs_script *s;
  int status = js_compile_analysis(&s, text, module, flags & LJS_ANALYZE_JSX ? "jsx" : NULL, &a);
  if (!s) {
    free(text);
    return status;
  }
  *place = WORD(s, START) - WORD(s, SOURCE);
  *error = a.error;
  if (a.error == ANALYSIS_MEMORY) status = LJS_LIMIT;
  else if (a.done) {
    if (module && WORD(s, MODULE_CURRENT))
      for (int i = 0; i < 3; i++) out->jsx |= !!WORD(WORD(s, MODULE_CURRENT), MODREC_JSX + 8 * i) << i;
    // The end of the file is the last token.
    while (a.count && (!a.tokens[a.count - 1].kind || a.tokens[a.count - 1].start >= prefix + length)) a.count--;
    size_t skip = 0;
    while (skip < a.count && a.tokens[skip].start < prefix) skip++;
    memmove(a.tokens, a.tokens + skip, (a.count -= skip) * sizeof *a.tokens);
    out->module = a.module;
    out->field = a.field ? a.field - WORD(s, SOURCE) - prefix + 1 : 0;
    *error = erase(&a, text, place);
    // An attribute of JSX splits into two tokens.
    ljs_token *tokens = out->tokens = *error ? NULL : malloc(a.count * 2 * sizeof *tokens + 1);
    if (*error) status = LJS_INVALID;
    else if (!tokens || !collect(s, &a, out)) status = LJS_LIMIT;
    else {
      classify(&a, text, tokens, &out->token_count);
      size_t count = out->token_count;
      for (size_t i = 0; i < count; i++) {
        if (!tokens[i].next) continue;
        size_t low = i, high = count;
        for (size_t step = 8; low + step < count; step *= 4)
          if (tokens[low + step].start >= tokens[i].next) {
            high = low + step;
            break;
          }
        while (low < high) {
          size_t middle = (low + high) / 2;
          if (tokens[middle].start < tokens[i].next) low = middle + 1;
          else high = middle;
        }
        tokens[i].next = low;
      }
      for (size_t i = 0; i < count; i++) tokens[i].start -= prefix, tokens[i].end -= prefix;
      for (size_t i = 0; i < out->request_count; i++) {
        ljs_request *r = out->requests + i;
        r->start -= prefix, r->end -= prefix, r->specifier_start -= prefix, r->specifier_end -= prefix;
      }
      memmove(text, text + prefix, length);
      text[length] = 0;
      if (hashbang) memcpy(text, "#!", 2);
      out->code = text;
      text = NULL;
      status = LJS_OK;
    }
  } else if (status == LJS_INVALID && !*error) {
    // The parser stops at import, or at the token after it.
    for (size_t i = a.count > 2 ? a.count - 2 : 0; i < a.count; i++)
      if (a.tokens[i].kind == TOK_IMPORT || a.tokens[i].kind == TOK_EXPORT) *error = ANALYSIS_NOT_MODULE;
  }
  *place = *place < prefix ? 0 : *place - prefix > length ? length : *place - prefix;
  js_free_analysis(s);
  free(a.tokens);
  free(text);
  return status;
}

int ljs_analyze(ljs_analysis **result, const char *source, unsigned flags, size_t *offset, const char **message) {
  static const char *const messages[] = {
    [ANALYSIS_ENUM] = "TypeScript `enum` is not supported",
    [ANALYSIS_NAMESPACE] = "TypeScript `namespace` with values is not supported",
    [ANALYSIS_PROPERTY] = "TypeScript parameter properties are not supported",
    [ANALYSIS_IMPORT_EQUALS] = "TypeScript `import a = b` is not supported",
    [ANALYSIS_EXPORT_EQUALS] = "TypeScript `export =` is not supported",
    [ANALYSIS_DECORATOR] = "TypeScript parameter decorators are not supported",
    [ANALYSIS_ASSERTION] = "A type assertion with a line break after it is not supported here, use `as`"
  };
  size_t place = 0;
  uint32_t error = 0;
  if (offset) *offset = 0;
  if (message) *message = NULL;
  if (!result) return LJS_INVALID;
  *result = NULL;
  if (!source) return LJS_INVALID;
  size_t length = strlen(source);
  if (length > LJS_MAX_SOURCE - sizeof PREFIX - sizeof SUFFIX) return LJS_LIMIT;
  ljs_analysis *out = calloc(1, sizeof *out);
  if (!out) return LJS_LIMIT;
  int status = LJS_INVALID;
  if (!(flags & LJS_ANALYZE_SCRIPT)) status = parse(out, source, length, flags, 1, &place, &error);
  if (status == LJS_INVALID && !error && !(flags & LJS_ANALYZE_MODULE)) {
    size_t second = 0;
    int other = parse(out, source, length, flags, 0, &second, &error);
    if (!other) out->script = 1;
    // With an import or export, the error of the module is the one to show.
    if (other != LJS_INVALID || error != ANALYSIS_NOT_MODULE || flags & LJS_ANALYZE_SCRIPT) status = other, place = second;
  }
  if (!status) {
    *result = out;
    return LJS_OK;
  }
  ljs_free_analysis(out);
  if (offset) *offset = place;
  if (message && error < sizeof messages / sizeof *messages) *message = messages[error];
  return status;
}

void ljs_free_analysis(ljs_analysis *a) {
  if (!a) return;
  free(a->code);
  free(a->tokens);
  free(a->requests);
  free(a);
}
