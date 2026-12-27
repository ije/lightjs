// Load the Intl data that make puts next to the test programs.
#include "lightjs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Return the status of ljs_set_intl_data, or 1 without the file.
static int load_intl(const char *program) {
  char path[4096];
  size_t end = strlen(program);
  while (end && program[end - 1] != '/' && program[end - 1] != '\\') end--;
  if (snprintf(path, sizeof path, "%.*slightjs-intl.bin", (int)end, program) >= (int)sizeof path) return 1;
  FILE *file = fopen(path, "rb");
  if (!file) return 1;
  // The data must stay valid.
  static char *data;
  size_t size = 1 << 22;
  data = malloc(size);
  size_t length = data ? fread(data, 1, size, file) : 0;
  fclose(file);
  return ljs_set_intl_data(data, length);
}
