#include "lightjs.h"
#include "../src/engine.h"
#include "../src/threads.h"
#include <limits.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <libproc.h>
#endif

#ifdef LJS_PERF
// make profile runs "runner profile LOG" and logs samples and JIT events.
#ifndef __APPLE__
#error "The profiler needs macOS"
#endif
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>

#define MAX_SAMPLES (1 << 20)
#define INTERVAL_US 200

extern int js_compile(ljs_script *);
extern int js_wasm_parse(void *, const void *, size_t, const void *);

static struct sample {
  uintptr_t pc, function;
} perf_samples[MAX_SAMPLES];
static _Atomic unsigned perf_count;
static atomic_int perf_done;
static FILE *perf_log;

static uintptr_t word(const void *base, ptrdiff_t offset) {
  return *(const uintptr_t *)((const char *)base + offset);
}

// Log the header, the code and the text. The engine can reuse the address later.
static void put_code(const char *kind, uintptr_t function, const char *text, const char *code, size_t size) {
  if (!perf_log) return;
  size_t length = strnlen(text, 80);
  fprintf(perf_log, "code %u %s %lu %lu %zu %zu\n", perf_count, kind, function, (uintptr_t)code, size, length);
  fwrite(code, 1, size, perf_log);
  fwrite(text, 1, length, perf_log);
}

void js_perf_code(ljs_script *s, const char *desc, const char *code, size_t size, size_t optimized, size_t loop) {
  static const char *const kinds[] = {"baseline", "baseline-loop", "optimized", "optimized-loop"};
  // A function of eval code has a tagged pointer to its text.
  uintptr_t start = word(desc, FN_START);
  const char *text = (const char *)(start >> 48 ? start << 16 >> 16 : word(s, SOURCE_COPY) + start);
  put_code(kinds[!!optimized * 2 + !!loop], start, text, code, size);
}

void js_perf_native(const char *kind, const char *code, size_t size) {
  put_code(kind, 0, "", code, size);
}

static void event(const char *kind, uintptr_t function, unsigned op, size_t pc) {
  if (perf_log) fprintf(perf_log, "%s %lu %u %zu\n", kind, function, op, pc);
}

#ifdef __aarch64__
int js_vm_opt_allow(void) {
  return 1;
}

void js_vm_try_code(void) {}
void js_vm_opt_dump(void) {}

void js_vm_opt_exit(unsigned id, unsigned pc, size_t offset, unsigned op) {
  (void)id;
  event("exit", offset, op, pc);
}

// An inlined callee reports its own opcode under the outer function.
void js_vm_opt_fail(unsigned pc, unsigned op, unsigned nodes, const uint16_t *code, const uint16_t *end,
                    const uint8_t *sizes, size_t inner, size_t offset) {
  (void)nodes, (void)code, (void)end, (void)sizes;
  event("skip", offset, op, inner ? inner - 1 : pc);
}
#else
// previous is zero if the baseline compiler failed.
void js_perf_skip(const char *desc, const uint16_t *pc, size_t previous) {
  const uint16_t *code = (void *)word(desc, FNDESC_CODE), *end = (void *)word(desc, FNDESC_CODE_END);
  int inside = pc >= code && pc < end;
  event(previous ? "skip" : "fail", word(desc, FN_START), inside ? *pc : OP_COUNT, inside ? (pc - code) * 2 : 0);
}
#endif

// K can hold any value in the runtime, so read through the kernel.
static int peek(uintptr_t address, void *to, size_t size) {
  mach_vm_size_t n = size;
  return !mach_vm_read_overwrite(mach_task_self(), address, size, (mach_vm_address_t)to, &n) && n == size;
}

static uintptr_t frame_function(uintptr_t frame) {
  uintptr_t consts, header[2], code, start;
  _Static_assert(CODE_HDR_CODE == CODE_HDR_DESC + 8, "bytecode header");
  if (!peek(frame + FRAME_CONSTS, &consts, 8) || !peek(consts + CODE_HDR_DESC, header, 16) ||
      !peek(header[0] + FNDESC_CODE, &code, 8) || !code || code != header[1] ||
      !peek(header[0] + FN_START, &start, 8)) return UINTPTR_MAX;
  return start;
}

// Suspend the main thread to sample it. A timer signal favors kernel entries.
static void *sampler(void *arg) {
  thread_t thread = (thread_t)(uintptr_t)arg;
  while (!perf_done && perf_count < MAX_SAMPLES) {
    usleep(INTERVAL_US);
    if (thread_suspend(thread)) break;
#ifdef __aarch64__
    arm_thread_state64_t state;
    mach_msg_type_number_t n = ARM_THREAD_STATE64_COUNT;
    int error = thread_get_state(thread, ARM_THREAD_STATE64, (thread_state_t)&state, &n);
    uintptr_t pc = arm_thread_state64_get_pc(state), frame = state.__x[20];
#else
    x86_thread_state64_t state;
    mach_msg_type_number_t n = x86_THREAD_STATE64_COUNT;
    int error = thread_get_state(thread, x86_THREAD_STATE64, (thread_state_t)&state, &n);
    uintptr_t pc = state.__rip, frame = state.__r13;
#endif
    if (!error) {
      perf_samples[perf_count] = (struct sample){pc, frame_function(frame)};
      perf_count++;
    }
    thread_resume(thread);
  }
  return NULL;
}

static pthread_t perf_thread;

static int profile_start(const char *path) {
  if (!(perf_log = fopen(path, "w"))) return 0;
  setvbuf(perf_log, NULL, _IOFBF, 1 << 20);
  return !pthread_create(&perf_thread, NULL, sampler, (void *)(uintptr_t)mach_thread_self());
}

static int profile_stop(void) {
  perf_done = 1;
  pthread_join(perf_thread, NULL);
  fprintf(perf_log, "engine %lu\nwasm %lu\n", (uintptr_t)js_compile, (uintptr_t)js_wasm_parse);
  for (unsigned i = 0; i < perf_count; i++) {
    Dl_info info;
    const char *name = dladdr((void *)perf_samples[i].pc, &info) && info.dli_sname ? info.dli_sname : "?";
    fprintf(perf_log, "pc %lu %lu %s\n", perf_samples[i].pc, perf_samples[i].function, name);
  }
  int failed = fclose(perf_log);
  perf_log = NULL;
  return !failed;
}
#elif defined(LJS_VM_OPT_DEBUG)
int js_vm_opt_allow(void) {
  static unsigned count;
  const char *max = getenv("LJS_JIT_MAX");
  return !max || ++count <= strtoul(max, NULL, 10);
}

void js_vm_opt_exit(unsigned id, unsigned pc, size_t offset, unsigned op) {
  fprintf(stderr, "tier 2 exit pc=%u op=%u node=%u source=%zu\n", pc, op, id, offset);
}

void js_vm_try_code(size_t offset, size_t optimized) {
  fprintf(stderr, "%s try %s\n", optimized ? "tier 2" : "baseline", offset ? "loop" : "function");
}

void js_vm_opt_fail(unsigned pc, unsigned op, unsigned count,
    const uint16_t *code, const uint16_t *end, const uint8_t *sizes, size_t inner, size_t offset) {
  fprintf(stderr, "tier 2 skipped pc=%u op=%u nodes=%u source=%zu", pc, op, count, offset);
  if (inner) fprintf(stderr, " callee=%zu", inner - 1);
  fputc('\n', stderr);
  if (!getenv("LJS_JIT_BYTECODE")) return;
  for (const uint16_t *p = code; p < end; ) {
    fprintf(stderr, "%5td  %u", (p - code) * 2, *p);
    unsigned len = sizes[*p++] / 2;
    for (unsigned i = 0; i < len && p < end; i++) fprintf(stderr, " %d", (int16_t)*p++);
    fputc('\n', stderr);
  }
}

void js_vm_opt_dump(const uint32_t *nodes, unsigned id, const uint32_t *intervals, int loop,
    const uint32_t *code, const uint32_t *end, size_t offset) {
  fprintf(stderr, "tier 2 %s source=%zu\n", loop ? "loop" : "function", offset);
  if (getenv("LJS_JIT_CODE")) {
    for (; code < end; code++) fprintf(stderr, ".long 0x%08x\n", *code);
  }
  if (!getenv("LJS_JIT_DUMP")) return;
  for (; id; id = nodes[id * 8 + 7]) {
    const uint32_t *n = nodes + id * 8, *v = intervals + id * 4;
    fprintf(stderr, "%%%u op=%u rep=%u reg=%u (%u %u %u) imm=%x%08x snap=%u end=%u move=%u\n",
      id, n[0] & 255, n[0] >> 8 & 255, n[0] >> 24, n[1], n[2], n[3], n[5], n[4], n[6], v[0], v[1]);
  }
}
#endif

#ifdef LJS_TEST262
extern int js_run(ljs_script *, const char **);

struct message {
  struct message *next;
  void *buffer;
  uint64_t id;
};

struct agent {
  struct agent *next;
  struct threads *group;
  ljs_script *script;
  pthread_t thread;
  struct message *messages;
  struct report *reports;
  int left;
};

struct report {
  struct report *next;
  char text[];
};

static struct agent *current(ljs_script *s) {
  ljs_script *root = *(ljs_script **)((char *)s + REALM_ROOT);
  return *(struct agent **)((char *)root + THREAD_DATA);
}

// Workers may hold views into the main script's arena until they exit.
static void join_workers(ljs_script *s) {
  struct agent *main = current(s);
  for (struct agent *a = main->next; a; a = a->next) pthread_join(a->thread, NULL);
  while (main->next) {
    struct agent *a = main->next;
    main->next = a->next;
    while (a->messages) {
      struct message *m = a->messages;
      a->messages = m->next;
      free(m);
    }
    ljs_free(a->script);
    free(a);
  }
  while (main->reports) {
    struct report *r = main->reports;
    main->reports = r->next;
    free(r);
  }
  free(main);
  *(struct agent **)((char *)s + THREAD_DATA) = NULL;
}

void js_agent_leave(ljs_script *s) {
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

int js_agent_start(ljs_script *s, const char *body) {
  struct agent *main = current(s);
  if (!main) {
    struct threads *g = js_threads(s, 1);
    if (!g) return 0;
    main = calloc(1, sizeof *main);
    if (!main) return 0;
    main->script = g->main;
    main->group = g;
    *(struct agent **)((char *)g->main + THREAD_DATA) = main;
    g->join = join_workers;
  }
  if (main->script != main->group->main) return 0;
  struct agent *a = calloc(1, sizeof *a);
  if (!a) return 0;
  const char *setup = *(const char **)((char *)s + REALM_SETUP);
  ljs_module source = { "<agent>", body, 0 };
  if (ljs_compile_script_with_prelude(&a->script, &source, setup, NULL, NULL, NULL)) {
    free(a);
    return 0;
  }
  struct threads *g = main->group;
  a->group = g;
  ljs_set_realm_host(a->script, setup);
  *(struct threads **)((char *)a->script + THREAD_GROUP) = g;
  *(struct agent **)((char *)a->script + THREAD_DATA) = a;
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

int js_agent_broadcast(ljs_script *s, void *buffer, uint64_t id) {
  struct agent *main = current(s);
  if (!main) return 1;
  struct threads *g = main->group;
  int ok = main->script == g->main;
  pthread_mutex_lock(&g->lock);
  for (struct agent *a = main->next; ok && a; a = a->next) {
    if (a->left) continue;
    struct message *m = malloc(sizeof *m);
    if (!m) {
      ok = 0;
      break;
    }
    *m = (struct message){NULL, buffer, id};
    struct message **tail = &a->messages;
    while (*tail) tail = &(*tail)->next;
    *tail = m;
  }
  pthread_cond_broadcast(&g->signal);
  pthread_mutex_unlock(&g->lock);
  return ok;
}

void *js_agent_receive(ljs_script *s, uint64_t *id) {
  struct agent *a = current(s);
  if (!a || a->script == a->group->main) return NULL;
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  while (!g->stop && !a->messages) pthread_cond_wait(&g->signal, &g->lock);
  struct message *m = a->messages;
  if (m) a->messages = m->next;
  pthread_mutex_unlock(&g->lock);
  if (!m) return NULL;
  *id = m->id;
  void *buffer = m->buffer;
  free(m);
  return buffer;
}

int js_agent_report(ljs_script *s, const char *text) {
  struct agent *a = current(s);
  if (!a) return 0;
  struct report *report = malloc(sizeof *report + strlen(text) + 1);
  if (!report) return 0;
  strcpy(report->text, text);
  report->next = NULL;
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  struct report **tail = &current(g->main)->reports;
  while (*tail) tail = &(*tail)->next;
  *tail = report;
  pthread_mutex_unlock(&g->lock);
  return 1;
}

size_t js_agent_get(ljs_script *s, char *out, size_t capacity) {
  struct agent *a = current(s);
  if (!a) return 0;
  struct threads *g = a->group;
  pthread_mutex_lock(&g->lock);
  struct agent *main = current(g->main);
  struct report *r = main->reports;
  if (r) main->reports = r->next;
  pthread_mutex_unlock(&g->lock);
  if (!r) return 0;
  size_t n = strlen(r->text) + 1;
  if (n <= capacity) memcpy(out, r->text, n);
  free(r);
  return n;
}

// Each Test262 request gets a fresh script. Keep guest console output off the result pipe.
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
  if (!realpath(path, full) || strncmp(full, checkout->root, n) || full[n] != '/') goto missing;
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

int main(int argc, char **argv) {
  static char source[LJS_MAX_SOURCE + 1], prelude[LJS_MAX_SOURCE + 1], path[PATH_MAX];
  size_t size, prefix, name;
  int check;
  while (scanf("%d %zu %zu %zu", &check, &size, &prefix, &name) == 4 && getchar() == '\n') {
    if (size >= sizeof(source) || fread(source, 1, size, stdin) != size) return 2;
    source[size] = 0;
    alarm(3);
    int no_block = check & 8;
    check &= ~8;
    ljs_script *script;
    size_t offset;
    int status;
    struct checkout checkout = { .root = argc >= 2 ? argv[1] : NULL };
    if (name) {
      if (argc < 2 || prefix >= sizeof(prelude) || name >= sizeof(path) ||
          fread(prelude, 1, prefix, stdin) != prefix || fread(path, 1, name, stdin) != name) return 2;
      prelude[prefix] = path[name] = 0;
      ljs_module module = { path, source, size };
      if (check >= 4) {
        check -= 4;
        status = ljs_compile_module(&script, &module, prelude, load, &checkout, &offset);
      } else {
        status = ljs_compile_script_with_prelude(&script, &module, prefix ? prelude : NULL,
                                                 load, &checkout, &offset);
      }
    } else {
      status = ljs_compile(&script, source, &offset);
    }
    if (status == LJS_RESOLUTION && checkout.missing) {
      fprintf(stderr, "harness error missing dependency\n");
    } else if (status) {
      fprintf(stderr, "compile %d %zu\n", status, offset);
    } else {
      char result[121] = "";
#ifdef LJS_VM_PRELUDE
      if (*(void **)((char *)script + SCRIPT_DESC)) fprintf(stderr, "vm ");
#endif
      if (argc == 3) ljs_set_realm_host(script, argv[2]);
      if (check == 2) ljs_set_print(script, completion, result);
      *(size_t *)((char *)script + THREAD_NO_BLOCK) = no_block;
      *(size_t *)((char *)script + REPORT_UNCAUGHT) = 1;
      if (check != 1) status = ljs_run(script, NULL);
      const char *name = *(const char **)((char *)script + UNCAUGHT);
      size_t unhandled = *(size_t *)((char *)script + UNHANDLED);
      if (unhandled) fprintf(stderr, "unhandled %zu ", unhandled);
      if (status && *(size_t *)((char *)script + GLOBAL_END)) {
        fprintf(stderr, "harness error prelude %d\n", status);
      } else if (check == 2 && !status) {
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

#else
struct host {
  ljs_script *script;
  uint64_t pending, reading;
  pthread_t worker;
};

static void *read_input(void *arg) {
  struct host *h = arg;
  char data[256];
  usleep(5000);
  size_t n = fread(data, 1, sizeof data, stdin);
  if (ljs_resolve(h->script, h->reading, data, n)) abort();
  return NULL;
}

static void request(ljs_script *s, uint64_t id, const char *op, const char *arg, void *context) {
  struct host *h = context;
  if (s != h->script || !id) abort();
  if (!strcmp(op, "echo")) {
    if (ljs_resolve(s, id, arg, strlen(arg))) abort();
  } else if (!strcmp(op, "fail")) {
    if (ljs_reject(s, id, arg)) abort();
  } else if (!strcmp(op, "read")) {
    if (h->reading) abort();
    h->reading = id;
    if (pthread_create(&h->worker, NULL, read_input, h)) abort();
    return;
  } else {
    if (h->pending && ljs_reject(s, h->pending, "stale") != LJS_INVALID) abort();
    h->pending = id;
    return;
  }
  if (ljs_reject(s, id, "duplicate") != LJS_INVALID) abort();
}

static const ljs_module *load_module(const char *referrer, const char *specifier, void *context) {
  static const ljs_module modules[] = {
    {"order-a", "import 'order-b'; print('a')", 0}, {"order-b", "import 'order-wait'; print('b')", 0},
    {"order-c", "import 'order-wait'; print('c')", 0}, {"order-wait", "await 0", 0},
    {"failed", "await 0; throw new Error('dependency')", 0},
    {"parent", "import 'failed'; export const answer = 42", 0},
    {"delayed", "await new Promise(r => setTimeout(r, 0)); export const answer = 42;"
                "export function read() { return answer }", 0},
    {"rejected", "await new Promise(r => setTimeout(r, 0)); throw new Error('private')", 0},
  };
  static const ljs_module nameless = {NULL, "export let x = 1", 0};
  (void)referrer, (void)context;
  for (size_t i = 0; i < sizeof modules / sizeof *modules; i++)
    if (!strcmp(specifier, modules[i].name)) return &modules[i];
  return strcmp(specifier, "nameless") ? NULL : &nameless;
}

// Return the bytes that the process holds now.
static long footprint(void) {
#ifdef __APPLE__
  struct rusage_info_v0 info;
  return proc_pid_rusage(getpid(), RUSAGE_INFO_V0, (rusage_info_t *)&info) ? -1 : (long)info.ri_phys_footprint;
#else
  long pages = -1;
  FILE *f = fopen("/proc/self/statm", "r");
  if (!f) return -1;
  if (fscanf(f, "%*d %ld", &pages) != 1) pages = -1;
  fclose(f);
  return pages * sysconf(_SC_PAGESIZE);
#endif
}

// Take a kind, a source and a list of steps.
static int run_steps(int argc, char **argv) {
  setlocale(LC_ALL, "");
  ljs_script *script;
  ljs_module module = {"main.js", argv[2], 0};
  int status = !strcmp(argv[1], "module") ? ljs_compile_module(&script, &module, NULL, load_module, NULL, NULL)
    : !strcmp(argv[1], "loader") ? ljs_compile_script(&script, &module, load_module, NULL, NULL)
    : ljs_compile(&script, argv[2], NULL);
  if (status) {
    printf("compile %d\n", status);
    return 0;
  }
  if (!strcmp(argv[1], "realm")) ljs_set_realm_host(script, "globalThis");
  struct host h = { .script = script };
  const void *warm = NULL;
  for (int i = 3; i < argc; i++) {
    if (!strcmp(argv[i], "lazy")) {
      // The first two descriptors after the script are cold and warm.
      const char *root = *(char **)((char *)script + SCRIPT_DESC);
#ifdef __aarch64__
      const int stride = FNDESC_SIZE + 8; // and the word that names the compilation
#else
      const int stride = FNDESC_SIZE;
#endif
      if (*(void **)(root + stride + FNDESC_CODE)) abort();
      const void *code = *(void **)(root + 2 * stride + FNDESC_CODE);
      if (warm && code != warm) abort();
      warm = code;
      puts(code ? "compiled" : "deferred");
      continue;
    }
    if (!strcmp(argv[i], "op") || !strcmp(argv[i], "off")) {
      ljs_set_async_op(script, !strcmp(argv[i], "op") ? request : NULL, &h);
      continue;
    }
    if (!strcmp(argv[i], "resolve")) {
      char reply[] = "a\0b";
      if (ljs_resolve(script, h.pending, reply, 3)) return 1;
      memset(reply, 0, sizeof reply);
      continue;
    }
    if (!strcmp(argv[i], "stale")) {
      if (!h.pending || ljs_resolve(script, h.pending, NULL, 0) != LJS_INVALID) return 1;
      continue;
    }
    if (!strcmp(argv[i], "peak")) {
      struct rusage usage;
      getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
      usage.ru_maxrss >>= 10;
#endif
      printf("%ld\n", usage.ru_maxrss >> 10);
      continue;
    }
    if (!strcmp(argv[i], "memory")) {
      printf("%ld\n", footprint() >> 20);
      continue;
    }
    if (!strcmp(argv[i], "sleep")) {
      usleep(20000);
      continue;
    }
    const char *result = "stale";
    const char **out = !strcmp(argv[i], "discard") ? NULL : &result;
#ifdef __aarch64__
    // Keep caller values live in all eight callee-saved floating-point registers.
    register double d8 __asm__("d8") = 8, d9 __asm__("d9") = 9;
    register double d10 __asm__("d10") = 10, d11 __asm__("d11") = 11;
    register double d12 __asm__("d12") = 12, d13 __asm__("d13") = 13;
    register double d14 __asm__("d14") = 14, d15 __asm__("d15") = 15;
#define LIVE_FP "+w"(d8), "+w"(d9), "+w"(d10), "+w"(d11), "+w"(d12), "+w"(d13), "+w"(d14), "+w"(d15)
    __asm__ volatile("" : LIVE_FP);
#endif
    status = !strcmp(argv[i], "run") ? ljs_run(script, out) : ljs_poll(script, out);
#ifdef __aarch64__
    __asm__ volatile("" : LIVE_FP);
#undef LIVE_FP
    if (d8 != 8 || d9 != 9 || d10 != 10 || d11 != 11 || d12 != 12 || d13 != 13 || d14 != 14 || d15 != 15) {
      fputs("clobbered d8-d15\n", stderr);
      return 1;
    }
#endif
    if (out && (status == LJS_OK) != (result != NULL)) return 1;
    if (status == LJS_PENDING) puts("pending");
    else if (status) printf("error %d\n", status);
    else printf("ok %s\n", out ? result : "-");
  }
  if (h.reading) pthread_join(h.worker, NULL);
  ljs_free(script);
  return 0;
}

#ifndef CLOCK_MONOTONIC_RAW
#define CLOCK_MONOTONIC_RAW CLOCK_MONOTONIC
#endif

static const ljs_module *load_input(const char *from, const char *name, void *context) {
  const ljs_module *input = context;
  return !strcmp(from, "main.js") && !strcmp(name, input->name) ? input : NULL;
}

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

int main(int argc, char **argv) {
  if (argc > 4 && !strcmp(argv[1], "poll")) return run_steps(argc - 1, argv + 1);
#ifdef LJS_PERF
  if (argc == 3 && !strcmp(argv[1], "profile")) {
    if (!profile_start(argv[2])) return 1;
    argc = 1;
  }
#endif
  if (argc > 4) return 1;
  ljs_script *script;
  const char *source;
  if (argc > 1 && !strcmp(argv[1], "-e")) {
    if (argc != 3) {
      fprintf(stderr, "usage: %s [-e code | file]\n", argv[0]);
      return 1;
    }
    source = argv[2];
  } else if (argc == 4) {
    source = argv[1];
  } else {
    static char data[LJS_MAX_SOURCE + 1];
    FILE *file = argc == 2 ? fopen(argv[1], "rb") : stdin;
    if (!file) {
      perror(argv[1]);
      return 1;
    }
    size_t length = fread(data, 1, sizeof data, file);
    int failed = ferror(file);
    if (failed) perror(argc == 2 ? argv[1] : "stdin");
    if (file != stdin) fclose(file);
    if (failed) return 1;
    if (length == sizeof data) return report(LJS_LIMIT);
    data[length] = 0;
    if (argc == 3) {
      // Run a module twice with one binary import supplied on stdin.
      ljs_module module = {"main.js", argv[1], 0};
      ljs_module input = {argv[2], data, length};
      if (ljs_compile_module(&script, &module, NULL, load_input, &input, NULL)) return 1;
      int result = ljs_run(script, NULL) || ljs_run(script, NULL);
      ljs_free(script);
      return result;
    }
    source = data;
  }
#ifdef LJS_VM_COMPILE_ONLY
  size_t offset = 0;
  int status = ljs_compile(&script, source, &offset);
  if (status == -7) {
    printf("%zu\n", offset);
    return 1;
  }
  if (status) return report(status);
  ljs_free(script);
  return 0;
#endif
  if (report(ljs_compile(&script, source, NULL))) return 1;
  if (argc != 4) {
    int status = ljs_run(script, NULL);
#ifdef LJS_PERF
    if (perf_log && !profile_stop()) return 1;
#endif
    ljs_free(script);
    return report(status);
  }
  int warmup = atoi(argv[2]), samples = atoi(argv[3]);
  for (int i = -warmup; i < samples; i++) {
    struct timespec start, end;
    const char *result;
    clock_gettime(CLOCK_MONOTONIC_RAW, &start);
    if (ljs_run(script, &result)) return 1;
    clock_gettime(CLOCK_MONOTONIC_RAW, &end);
    if (i >= 0)
      printf("%s %.6f\n", result, (end.tv_sec - start.tv_sec) * 1e3 +
        (end.tv_nsec - start.tv_nsec) * 1e-6);
  }
  ljs_free(script);
}
#endif
