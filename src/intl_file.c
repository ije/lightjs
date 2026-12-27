// Write the Intl data to a file for hosts.
#include <stdio.h>

extern const char js_intl_file[], js_intl_file_end[];

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: %s file\n", argv[0]);
    return 1;
  }
  FILE *file = fopen(argv[1], "wb");
  size_t length = js_intl_file_end - js_intl_file;
  if (!file || fwrite(js_intl_file, 1, length, file) != length || fclose(file)) {
    perror(argv[1]);
    return 1;
  }
  return 0;
}
