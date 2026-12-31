#include "lightjs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>

static void CALLBACK on_alarm(void *data, BOOLEAN fired) {
  (void)data, (void)fired;
  TerminateProcess(GetCurrentProcess(), 142); // 128 + SIGALRM
}

static void alarm(unsigned seconds) {
  static HANDLE timer;
  if (timer) DeleteTimerQueueTimer(NULL, timer, NULL);
  timer = NULL;
  if (seconds) CreateTimerQueueTimer(&timer, NULL, on_alarm, NULL, seconds * 1000, 0,
                                     WT_EXECUTEINTIMERTHREAD | WT_EXECUTEONLYONCE);
}
#else
#include <unistd.h>
#endif

struct output {
  size_t length;
  char text[1 << 20];
};

static void append(struct output *out, const char *text, size_t length) {
  size_t room = sizeof out->text - out->length;
  if (length > room) length = room;
  memcpy(out->text + out->length, text, length);
  out->length += length;
}

static void print(const char *text, int last, void *context) {
  append(context, text, strlen(text));
  append(context, last ? "\n" : " ", 1);
}

// tests/fuzz.mjs sends the size and the source of each program. The reply is the
// status, the size of the output and the output. A crash or a timeout ends the
// process, and the runner reports its signal.
int main(int argc, char **argv) {
  if (argc != 2) return 2;
#ifdef _WIN32
  _setmode(0, _O_BINARY);
  _setmode(1, _O_BINARY);
#endif
  unsigned seconds = (unsigned)atoi(argv[1]);
  ljs_set_debug(getenv("FUZZ_DEBUG") != NULL);
  static char source[LJS_MAX_SOURCE + 1];
  static struct output out;
  size_t size;
  while (scanf("%zu", &size) == 1 && getchar() == '\n') {
    if (size > LJS_MAX_SOURCE || fread(source, 1, size, stdin) != size) return 2;
    source[size] = 0;
    out.length = 0;
    alarm(seconds);
    ljs_script *script;
    int realm = getenv("FUZZ_REALM") != NULL;
    int status = ljs_compile(&script, realm ? "" : source, NULL);
    if (!status && realm) {
      // Pages of a host run in a realm of their own.
      ljs_value value;
      ljs_script *child;
      ljs_set_print(script, print, &out);
      if (ljs_start(script, NULL) || !(child = ljs_new_realm(script, NULL))) return 2;
      ljs_code code = {NULL, source, size, NULL, 0};
      code.skeleton = ljs_skeleton(source, size, &code.skeleton_length);
      status = ljs_eval_code(child, &code, &value);
      if (!status) status = ljs_run(script, NULL);
      ljs_free(script);
      free((void *)code.skeleton);
    } else if (!status) {
      ljs_set_print(script, print, &out);
      status = ljs_run(script, NULL);
      ljs_free(script);
    }
    alarm(0);
    printf("%d %zu\n", status, out.length);
    fwrite(out.text, 1, out.length, stdout);
    fflush(stdout);
  }
  return 0;
}
