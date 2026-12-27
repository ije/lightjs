// What the tests need from POSIX on Windows.
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <stdlib.h>
#include <windows.h>
#undef min
#undef max

#define ALARM_EXIT 142  // 128 + SIGALRM, as a shell reports it

static CALLBACK void on_alarm(void *data, BOOLEAN fired) {
  (void)data, (void)fired;
  TerminateProcess(GetCurrentProcess(), ALARM_EXIT);
}

static inline void set_alarm(unsigned seconds) {
  static HANDLE timer;
  if (timer) DeleteTimerQueueTimer(NULL, timer, NULL);
  timer = NULL;
  if (seconds) CreateTimerQueueTimer(&timer, NULL, on_alarm, NULL, seconds * 1000, 0, WT_EXECUTEINTIMERTHREAD | WT_EXECUTEONLYONCE);
}
#define alarm set_alarm

static inline char *real_path(const char *path, char *out) {
  if (!_fullpath(out, path, PATH_MAX) || _access(out, 0)) return NULL;
  for (char *p = out; *p; p++) if (*p == '\\') *p = '/';
  return out;
}
#define realpath real_path

static inline void binary_streams(void) {
  _setmode(0, _O_BINARY);
  _setmode(1, _O_BINARY);
}
#else
#define binary_streams()
#endif
