#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "lightjs.h"
#include "../src/engine.h"
#include "../src/threads.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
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
#endif

#define FIELD(base, offset, type) (*(type *)((char *)(base) + (offset)))

extern ENGINE_ABI int js_run(ljs_script *, const char **);

// The main agent receives text reports. Workers receive shared buffers.
struct message {
  struct message *next;
  void *buffer;
  uint64_t id;
  char text[];
};

struct agent {
  struct agent *next;
  struct threads *group;
  ljs_script *script;
  pthread_t thread;
  struct message *head, *tail;
  int left;
};

static void enqueue(struct agent *a, struct message *m) {
  m->next = NULL;
  if (a->tail) a->tail->next = m;
  else a->head = m;
  a->tail = m;
}

static struct message *dequeue(struct agent *a) {
  struct message *m = a->head;
  if (!m) return NULL;
  a->head = m->next;
  if (!a->head) a->tail = NULL;
  return m;
}

static struct agent *current(ljs_script *s) {
  ljs_script *root = FIELD(s, REALM_ROOT, ljs_script *);
  return FIELD(root, THREAD_DATA, struct agent *);
}

// Workers may hold views into the main script's arena until they exit.
static void join_workers(ljs_script *s) {
  struct agent *main = current(s);
  for (struct agent *a = main->next; a; a = a->next) pthread_join(a->thread, NULL);
  FIELD(s, THREAD_DATA, struct agent *) = NULL;
  for (struct agent *a = main, *next; a; a = next) {
    next = a->next;
    while (a->head) free(dequeue(a));
    if (a->script != s) ljs_free(a->script);
    free(a);
  }
}

ENGINE_ABI void js_agent_leave(ljs_script *s) {
  struct agent *a = current(s);
  if (!a) return;
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  if (!a->left && a->script != g->main) g->workers--;
  a->left = 1;
  pthread_cond_broadcast(&g->signal);
  pthread_mutex_unlock(&g->lock);
}

static void *worker(void *arg) {
  struct agent *a = arg;
  js_run(a->script, NULL);
  js_agent_leave(a->script);
  return NULL;
}

ENGINE_ABI int js_agent_start(ljs_script *s, const char *body) {
  struct agent *main = current(s);
  if (!main) {
    struct threads *g = js_threads(s, 1);
    if (!g) return 0;
    main = calloc(1, sizeof *main);
    if (!main) return 0;
    main->script = g->main;
    main->group = g;
    FIELD(g->main, THREAD_DATA, struct agent *) = main;
    g->join = join_workers;
  }
  if (main->script != main->group->main) return 0;
  struct agent *a = calloc(1, sizeof *a);
  if (!a) return 0;
  const char *setup = FIELD(s, REALM_SETUP, const char *);
  ljs_module source = { "<agent>", body, 0 };
  if (ljs_compile_script_with_prelude(&a->script, &source, setup, NULL, NULL, NULL)) {
    free(a);
    return 0;
  }
  struct threads *g = main->group;
  a->group = g;
  ljs_set_realm_host(a->script, setup);
  FIELD(a->script, THREAD_GROUP, struct threads *) = g;
  FIELD(a->script, THREAD_DATA, struct agent *) = a;
  pthread_attr_t attr;
  pthread_attr_init(&attr);
  pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
  pthread_mutex_lock(&g->lock);
  int err = pthread_create(&a->thread, &attr, worker, a);
  pthread_attr_destroy(&attr);
  if (err) {
    pthread_mutex_unlock(&g->lock);
    ljs_free(a->script);
    free(a);
    return 0;
  }
  g->workers++;
  a->next = main->next;
  main->next = a;
  pthread_mutex_unlock(&g->lock);
  return 1;
}

ENGINE_ABI int js_agent_broadcast(ljs_script *s, void *buffer, uint64_t id) {
  struct agent *main = current(s);
  if (!main) return 1;
  struct threads *g = main->group;
  if (main->script != g->main) return 0;
  int ok = 1;
  pthread_mutex_lock(&g->lock);
  for (struct agent *a = main->next; a; a = a->next) {
    if (a->left) continue;
    struct message *m = malloc(sizeof *m);
    if (!m) {
      ok = 0;
      break;
    }
    m->buffer = buffer;
    m->id = id;
    enqueue(a, m);
  }
  pthread_cond_broadcast(&g->signal);
  pthread_mutex_unlock(&g->lock);
  return ok;
}

ENGINE_ABI void *js_agent_receive(ljs_script *s, uint64_t *id) {
  struct agent *a = current(s);
  if (!a || a->script == a->group->main) return NULL;
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  while (!g->stop && !a->head) pthread_cond_wait(&g->signal, &g->lock);
  struct message *m = dequeue(a);
  pthread_mutex_unlock(&g->lock);
  if (!m) return NULL;
  *id = m->id;
  void *buffer = m->buffer;
  free(m);
  return buffer;
}

ENGINE_ABI int js_agent_report(ljs_script *s, const char *text) {
  struct agent *a = current(s);
  if (!a) return 0;
  size_t n = strlen(text) + 1;
  struct message *m = malloc(sizeof *m + n);
  if (!m) return 0;
  memcpy(m->text, text, n);
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  enqueue(current(g->main), m);
  pthread_mutex_unlock(&g->lock);
  return 1;
}

ENGINE_ABI size_t js_agent_get(ljs_script *s, char *out, size_t capacity) {
  struct agent *a = current(s);
  if (!a) return 0;
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  struct message *r = dequeue(current(g->main));
  pthread_mutex_unlock(&g->lock);
  if (!r) return 0;
  size_t n = strlen(r->text) + 1;
  if (n <= capacity) memcpy(out, r->text, n);
  free(r);
  return n;
}

struct fixture {
  struct fixture *next;
  ljs_module module;
  char path[PATH_MAX];
  char text[];
};

struct checkout {
  const char *root;
  struct fixture *files;
  int missing;
};

static const ljs_module *load(const char *from, const char *specifier, void *context) {
  static const ljs_module module_source = { "<module source>", NULL, 0 };
  if (!strcmp(specifier, module_source.name)) return &module_source;
  struct checkout *checkout = context;
  char path[PATH_MAX], full[PATH_MAX];
  const char *slash = strrchr(from, '/');
  size_t n = slash ? (size_t)(slash + 1 - from) : 0;
  if (n + strlen(specifier) >= sizeof(path) || *specifier == '/') goto missing;
  memcpy(path, from, n);
  strcpy(path + n, specifier);
  n = strlen(checkout->root);
#ifdef _WIN32
  if (!_fullpath(full, path, sizeof full) || _access(full, 0)) goto missing;
  for (char *p = full; *p; p++) if (*p == '\\') *p = '/';
#else
  if (!realpath(path, full)) goto missing;
#endif
  if (strncmp(full, checkout->root, n) || full[n] != '/') goto missing;
  for (struct fixture *p = checkout->files; p; p = p->next)
    if (!strcmp(p->path, full)) return &p->module;
  FILE *fp = fopen(full, "rb");
  if (!fp) goto missing;
  long length = fseek(fp, 0, SEEK_END) ? -1 : ftell(fp);
  struct fixture *file = length < 0 || length > LJS_MAX_SOURCE ? NULL : malloc(sizeof(*file) + length + 1);
  rewind(fp);
  if (!file || fread(file->text, 1, length, fp) != (size_t)length) {
    free(file);
    fclose(fp);
    goto missing;
  }
  fclose(fp);
  file->text[length] = 0;
  file->next = checkout->files;
  checkout->files = file;
  strcpy(file->path, full);
  file->module = (ljs_module){file->path, file->text, (size_t)length};
  return &file->module;
missing:
  checkout->missing = 1;
  return NULL;
}

static void completion(const char *text, int last, void *context) {
  char *result = context;
  if (strncmp(text, "Test262:AsyncTest", 17)) return;
  if (*result || !last || strpbrk(text, "\r\n") || strlen(text) > 120 ||
      (strcmp(text, "Test262:AsyncTestComplete") && strncmp(text, "Test262:AsyncTestFailure:", 25)))
    text = "invalid completion";
  strcpy(result, text);
}

static int read_text(char *data, size_t size, size_t capacity) {
  if (size >= capacity || fread(data, 1, size, stdin) != size) return 0;
  data[size] = 0;
  return 1;
}

// tests/test262.mjs sends one request per variant and reads results from stderr.
int main(int argc, char **argv) {
  enum { COMPILE_ONLY = 1, ASYNC = 2, MODULE = 4, NO_BLOCK = 8 };
  if (argc != 3) return 2;
#ifdef _WIN32
  _setmode(0, _O_BINARY);
  _setmode(1, _O_BINARY);
#endif
  ljs_set_debug(getenv("TEST262_DEBUG") != NULL);
  static char source[LJS_MAX_SOURCE + 1], prelude[LJS_MAX_SOURCE + 1], path[PATH_MAX];
  size_t size, prefix, path_length;
  int flags;
  while (scanf("%d %zu %zu %zu", &flags, &size, &prefix, &path_length) == 4 && getchar() == '\n') {
    if (!read_text(source, size, sizeof source) || !read_text(prelude, prefix, sizeof prelude) ||
        !read_text(path, path_length, sizeof path)) return 2;
    alarm(10);
    struct checkout checkout = { .root = argv[1] };
    ljs_module module = { path, source, size };
    ljs_script *script;
    size_t offset;
    int status = flags & MODULE
      ? ljs_compile_module(&script, &module, prelude, load, &checkout, &offset)
      : ljs_compile_script_with_prelude(&script, &module, prefix ? prelude : NULL, load, &checkout, &offset);
    if (status == LJS_RESOLUTION && checkout.missing) {
      fprintf(stderr, "harness error missing dependency\n");
    } else if (status) {
      fprintf(stderr, "compile %d %zu\n", status, offset);
    } else {
      char result[121] = "";
      ljs_set_realm_host(script, argv[2]);
      if (flags & ASYNC) ljs_set_print(script, completion, result);
      FIELD(script, THREAD_NO_BLOCK, size_t) = flags & NO_BLOCK;
      FIELD(script, REPORT_UNCAUGHT, size_t) = 1;
      if (!(flags & COMPILE_ONLY)) status = ljs_run(script, NULL);
      const char *name = FIELD(script, UNCAUGHT, const char *);
      size_t unhandled = FIELD(script, UNHANDLED, size_t);
      if (unhandled) fprintf(stderr, "unhandled %zu ", unhandled);
      if (status && FIELD(script, GLOBAL_END, size_t)) {
        fprintf(stderr, "harness error prelude %d\n", status);
      } else if ((flags & ASYNC) && !status) {
        fprintf(stderr, "async %s\n", *result ? result : "missing completion");
      } else if (name && (strpbrk(name, "\r\n") || strlen(name) > 80)) {
        fprintf(stderr, "run %d invalid error name\n", status);
      } else {
        fprintf(stderr, "run %d%s%s\n", status, name && *name ? " " : "", name ? name : "");
      }
      ljs_free(script);
    }
    while (checkout.files) {
      struct fixture *file = checkout.files;
      checkout.files = file->next;
      free(file);
    }
    alarm(0);
  }
  return 0;
}
