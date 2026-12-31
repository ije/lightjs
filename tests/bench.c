#include "lightjs.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static int report(int status) {
  switch (status) {
    case LJS_OK: return 0;
    case LJS_INVALID: fputs("invalid script\n", stderr); break;
    case LJS_LIMIT: fputs("engine limit\n", stderr); break;
    case LJS_REFERENCE: fputs("ReferenceError\n", stderr); break;
    case LJS_TYPE: fputs("TypeError\n", stderr); break;
    default: fprintf(stderr, "error %d\n", status);
  }
  return 1;
}

static int run(const char *source) {
  ljs_script *script;
  int status = ljs_compile(&script, source, NULL);
  if (status) return report(status);
  status = ljs_run(script, NULL);
  ljs_free(script);
  return report(status);
}

int main(int argc, char **argv) {
#ifdef _WIN32
  _setmode(0, _O_BINARY);
  _setmode(1, _O_BINARY);
#endif
  int eval = argc > 1 && !strcmp(argv[1], "-e");
  if (eval && argc == 3) return run(argv[2]);
  if (eval || argc > 2) {
    fprintf(stderr, "usage: %s [-e code | file]\n", argv[0]);
    return 1;
  }

  const char *path = argc == 2 ? argv[1] : NULL;
  static char data[LJS_MAX_SOURCE + 1];
  FILE *file = path ? fopen(path, "rb") : stdin;
  if (!file) {
    perror(path);
    return 1;
  }
  size_t length = fread(data, 1, sizeof data, file);
  int failed = ferror(file);
  if (failed) perror(path ? path : "stdin");
  if (path) fclose(file);
  if (failed) return 1;
  if (length == sizeof data) return report(LJS_LIMIT);
  data[length] = 0;
  if (!memchr(data, 0, length)) return run(data);

  // The C API encodes U+0000 as C0 80.
  size_t end = length;
  for (size_t i = 0; i < length; i++) end += !data[i];
  if (end >= sizeof data) return report(LJS_LIMIT);
  data[end] = 0;
  while (end > length) {
    char c = data[--length];
    if (!c) {
      data[--end] = '\x80';
      c = '\xc0';
    }
    data[--end] = c;
  }
  return run(data);
}
