#include "threads.h"
#include "engine.h"
#include "pages.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct waiter {
  struct node order, same; // The waiting or woken ring, and the address bucket.
  ljs_script *script;
  double until;
  uint64_t target;
  int status;
};

struct response {
  size_t size;
  char text[];
};

struct request {
  struct node link;
  uint64_t target;
  struct response *response;
  int status;
};

static void ring_add(struct node **head, struct node *n) {
  struct node *h = *head;
  if (!h) {
    *head = n->next = n->prev = n;
    return;
  }
  n->next = h;
  n->prev = h->prev;
  h->prev->next = n;
  h->prev = n;
}

static void ring_remove(struct node **head, struct node *n) {
  if (n->next == n) {
    *head = NULL;
    return;
  }
  n->prev->next = n->next;
  n->next->prev = n->prev;
  if (*head == n) *head = n->next;
}

static struct node **slot(struct table *t, uintptr_t key) {
  return t->slots + (key * 0x9e3779b97f4a7c15u >> (64 - t->bits));
}

static int table_add(struct table *t, struct node *n) {
  if (t->count >= (size_t)1 << t->bits >> 1) {
    struct table next = { calloc((size_t)2 << t->bits, sizeof(void *)), t->count, t->bits + 1 };
    if (!next.slots) return 0;
    for (size_t i = 0; t->slots && i < (size_t)1 << t->bits; i++) {
      while (t->slots[i]) {
        struct node *m = t->slots[i];
        ring_remove(t->slots + i, m);
        ring_add(slot(&next, m->key), m);
      }
    }
    free(t->slots);
    *t = next;
  }
  t->count++;
  ring_add(slot(t, n->key), n);
  return 1;
}

static void table_remove(struct table *t, struct node *n) {
  t->count--;
  ring_remove(slot(t, n->key), n);
}

// Free a ring of waiters, or of requests with their responses.
static void drain(struct node **ring, int requests) {
  while (*ring) {
    struct node *p = *ring;
    ring_remove(ring, p);
    if (requests) free(((struct request *)p)->response);
    free(p);
  }
}

static void unwait(struct threads *g, struct waiter *w) {
  table_remove(&g->waiters, &w->same);
  ring_remove(&g->order, &w->order);
}

// Scripts can share memory, so a notify looks for waiters in all groups.
static pthread_mutex_t groups_lock = PTHREAD_MUTEX_INITIALIZER;
static struct threads *groups;

struct threads *js_threads(ljs_script *s, int create) {
  ljs_script *root = *(ljs_script **)((char *)s + REALM_ROOT);
  struct threads **slot = (void *)((char *)root + THREAD_GROUP);
  if (!*slot && create) {
    struct threads *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    pthread_mutex_init(&g->lock, NULL);
#if defined(__APPLE__) || defined(_WIN32)
    pthread_cond_init(&g->signal, NULL);
#else
    // Deadlines must not move when the wall clock is set.
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&g->signal, &attr);
    pthread_condattr_destroy(&attr);
#endif
    g->main = root;
    pthread_mutex_lock(&groups_lock);
    g->next = groups;
    groups = g;
    pthread_mutex_unlock(&groups_lock);
    *slot = g;
  }
  return *slot;
}

// The collector can call these from any stack depth.
#ifdef __x86_64__
#define ANY_STACK ENGINE_ABI __attribute__((force_align_arg_pointer))
#else
#define ANY_STACK ENGINE_ABI
#endif

ANY_STACK void js_shared_lock(ljs_script *s) {
  struct threads *g = js_threads(s, 0);
  if (g) pthread_mutex_lock(&g->lock);
}

ANY_STACK void js_shared_unlock(ljs_script *s) {
  struct threads *g = js_threads(s, 0);
  if (g) pthread_mutex_unlock(&g->lock);
}

ENGINE_ABI double js_monotonic_now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000.0 + t.tv_nsec * 1e-6;
}

static int interrupted(ljs_script *s) {
  return __atomic_load_n((uint32_t *)((char *)s + INTERRUPT), __ATOMIC_RELAXED);
}

// End the waits of an interrupted script.
void js_threads_wake(ljs_script *s) {
  struct threads *g = js_threads(s, 0);
  pthread_mutex_lock(&g->lock);
  pthread_cond_broadcast(&g->signal);
  pthread_mutex_unlock(&g->lock);
}

void ljs_set_wake(ljs_script *s, void (*wake)(void *), void *context) {
  struct threads *g = s ? js_threads(s, 1) : NULL;
  if (!g) return;
  pthread_mutex_lock(&g->lock);
  g->wake = wake;
  g->context = context;
  pthread_mutex_unlock(&g->lock);
}

// Return when the next event of the main script is due. Zero is now.
double js_threads_due(ljs_script *s) {
  struct threads *g = js_threads(s, 0);
  if (!g) return INFINITY;
  pthread_mutex_lock(&g->lock);
  double due = g->ready ? 0 : INFINITY;
  struct node *rings[] = {g->woken, g->order};
  for (int i = 0; i < 2 && due; i++) {
    struct node *p = rings[i];
    do {
      if (!p) break;
      struct waiter *w = (struct waiter *)p;
      if (w->target && w->script == s) due = i ? fmin(due, w->until) : 0;
      p = p->next;
    } while (p != rings[i]);
  }
  pthread_mutex_unlock(&g->lock);
  return due;
}

static void suspend(struct threads *g, double until) {
  double ms = until - js_monotonic_now();
  if (ms <= 0) return;
  if (ms > 86400000) ms = 86400000;
  struct timespec delta = {(time_t)(ms / 1000), (long)fmod(ms * 1e6, 1e9)};
  if (!g) {
    nanosleep(&delta, NULL);
    return;
  }
#if defined(__APPLE__) || defined(_WIN32)
  pthread_cond_timedwait_relative_np(&g->signal, &g->lock, &delta);
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  t.tv_nsec += delta.tv_nsec;
  t.tv_sec += delta.tv_sec + t.tv_nsec / 1000000000;
  t.tv_nsec %= 1000000000;
  pthread_cond_timedwait(&g->signal, &g->lock, &t);
#endif
}

// Compare and enqueue under the same lock used by notify. A null address
// means sleep. A null target blocks the caller.
ENGINE_ABI int js_thread_wait(ljs_script *s, void *address, size_t width, uint64_t expected,
                   uint64_t target, double timeout) {
  struct threads *g = js_threads(s, 1);
  if (!g) return 0;
  pthread_mutex_lock(&g->lock);
  int status = 3;
  if (address) {
    if (width == 4) {
      if (__atomic_load_n((uint32_t *)address, __ATOMIC_SEQ_CST) != (uint32_t)expected) goto done;
    } else if (__atomic_load_n((uint64_t *)address, __ATOMIC_SEQ_CST) != expected) goto done;
    status = 2;
    if (timeout <= 0) goto done;
  }
  struct waiter local;
  struct waiter *w = target ? malloc(sizeof *w) : &local;
  status = 0;
  if (!w) goto done;
  ljs_script *root = *(ljs_script **)((char *)s + REALM_ROOT);
  *w = (struct waiter){ .same.key = (uintptr_t)address, .script = root,
                        .until = js_monotonic_now() + timeout, .target = target };
  if (!table_add(&g->waiters, &w->same)) {
    if (target) free(w);
    goto done;
  }
  ring_add(&g->order, &w->order);
  if (target) {
    if (w->until < g->earliest) g->earliest = w->until;
    status = 4;
    goto done;
  }
  while (!g->stop && !interrupted(s) && !w->status && w->until > js_monotonic_now()) suspend(g, w->until);
  status = w->status ? w->status : 2;
  if (!w->status) unwait(g, w);
done:
  pthread_mutex_unlock(&g->lock);
  return status;
}

static size_t notify(struct threads *g, void *address, size_t count) {
  pthread_mutex_lock(&g->lock);
  double now = js_monotonic_now();
  size_t n = 0, targets = 0;
  struct node **head = g->waiters.slots ? slot(&g->waiters, (uintptr_t)address) : NULL;
  struct node *p = head ? *head : NULL, *last = p ? p->prev : NULL;
  while (p && n < count) {
    struct node *next = p == last ? NULL : p->next;
    struct waiter *w = (void *)((char *)p - offsetof(struct waiter, same));
    if (p->key == (uintptr_t)address && w->until > now) {
      unwait(g, w);
      w->status = 1;
      if (w->target) {
        ring_add(&g->woken, &w->order);
        targets++;
      }
      n++;
    }
    p = next;
  }
  if (n) pthread_cond_broadcast(&g->signal);
  if (targets && g->wake) g->wake(g->context);
  pthread_mutex_unlock(&g->lock);
  return n;
}

// Waiters of this script come first.
ENGINE_ABI size_t js_thread_notify(ljs_script *s, void *address, size_t count) {
  struct threads *own = js_threads(s, 0);
  size_t n = own && count ? notify(own, address, count) : 0;
  pthread_mutex_lock(&groups_lock);
  for (struct threads *g = groups; g && n < count; g = g->next)
    if (g != own) n += notify(g, address, count - n);
  pthread_mutex_unlock(&groups_lock);
  return n;
}

// Wasm uses signed nanoseconds and different wait result codes from Atomics.
__attribute__((visibility("hidden")))
ENGINE_ABI int js_wasm_wait(ljs_script *s, void *address, size_t width, uint64_t expected, int64_t ns) {
  int status = js_thread_wait(s, address, width, expected, 0, ns < 0 ? INFINITY : ns / 1e6);
  return status == 1 ? 0 : status == 3 ? 1 : 2;
}

ENGINE_ABI int js_async_request(ljs_script *s, const char *operation, const char *argument, uint64_t target) {
  ljs_async_op callback = *(ljs_async_op *)((char *)s + ASYNC_HANDLER);
  if (!callback || strstr(operation, "\xc0\x80") || strstr(argument, "\xc0\x80")) return 2;
  struct threads *g = js_threads(s, 1);
  if (!g) return 0;
  struct request *r = malloc(sizeof *r);
  if (!r) return 0;
  pthread_mutex_lock(&g->lock);
  uint64_t id = ++g->next_id;
  *r = (struct request){ .link.key = id, .target = target };
  int added = table_add(&g->requests, &r->link);
  pthread_mutex_unlock(&g->lock);
  if (!added) {
    free(r);
    return 0;
  }
  callback(s, id, operation, argument, *(void **)((char *)s + ASYNC_CONTEXT));
  return 1;
}

// Measure host text in the internal form: U+0000 takes two bytes and each
// invalid sequence becomes U+FFFD and sets INVALID if that is not NULL. With OUT,
// also write it. Return its counts, see STR_COUNTS.
__attribute__((visibility("hidden")))
uint64_t js_text_copy(char *out, const char *data, size_t length, int *invalid) {
  typedef signed char block __attribute__((vector_size(16)));
  const unsigned char *p = (const void *)data, *end = p + length;
  size_t size = 0, units = 0;
  while (p < end) {
    const unsigned char *start = p;
    for (block b[4]; end - p >= 64; p += 64) {
      memcpy(b, p, 64);
      uint64_t ascii[2];
      block all = (block)(b[0] > 0) & (block)(b[1] > 0) & (block)(b[2] > 0) & (block)(b[3] > 0);
      memcpy(ascii, &all, 16);
      if ((ascii[0] & ascii[1]) != UINT64_MAX) break;
    }
    for (uint64_t w; end - p >= 8; p += 8) {
      memcpy(&w, p, 8);
      if ((w | (w - 0x0101010101010101)) & 0x8080808080808080) break;
    }
    while (p < end && *p && *p < 0x80) p++;
    size_t n = p - start;
    if (n) {
      if (out) memcpy(out + size, start, n);
      size += n;
      units += n;
    }
    // Text in other scripts has long runs of characters of several bytes.
    while (p < end && (!*p || *p >= 0x80)) {
      const void *from = p;
      unsigned c = *p++, tail = c < 0xc2 || c > 0xf4 ? 0 : 1 + (c > 0xdf) + (c > 0xef);
      unsigned low = c == 0xe0 ? 0xa0 : c == 0xf0 ? 0x90 : 0x80, high = c == 0xed ? 0x9f : c == 0xf4 ? 0x8f : 0xbf;
      n = tail + 1;
      for (; tail && p < end && *p >= low && *p <= high; tail--, p++) low = 0x80, high = 0xbf;
      if (!c) from = "\xc0\x80", n = 2;
      else if (tail || n == 1) {
        from = "\xef\xbf\xbd", n = 3;
        if (invalid) *invalid = 1;
      }
      if (out) memcpy(out + size, from, n);
      size += n;
      units += 1 + (n == 4);
    }
  }
  return (uint64_t)units << 32 | size;
}

static int complete(ljs_script *s, uint64_t id, const char *data, size_t length, int status) {
  if (!s || !id || (!data && length)) return LJS_INVALID;
  struct threads *g = *(struct threads **)((char *)s + THREAD_GROUP);
  if (!g) return LJS_INVALID;
  size_t size = length >= SCRIPT_BYTES - POOL_SPACE ? length : (uint32_t)js_text_copy(NULL, data, length, NULL);
  if (size >= SCRIPT_BYTES - POOL_SPACE) return LJS_LIMIT;
  struct response *value = malloc(sizeof *value + size + 1);
  if (!value) return LJS_LIMIT;
  js_text_copy(value->text, data, length, NULL);
  value->text[size] = 0;
  value->size = size + 1;

  pthread_mutex_lock(&g->lock);
  struct node *n = g->requests.slots ? *slot(&g->requests, id) : NULL, *first = n;
  while (n && n->key != id) n = n->next == first ? NULL : n->next;
  if (!n) {
    pthread_mutex_unlock(&g->lock);
    free(value);
    return LJS_INVALID;
  }
  table_remove(&g->requests, n);
  struct request *r = (struct request *)n;
  r->response = value;
  r->status = status;
  ring_add(&g->ready, n);
  pthread_cond_broadcast(&g->signal);
  if (g->wake) g->wake(g->context);
  pthread_mutex_unlock(&g->lock);
  return LJS_OK;
}

int ljs_resolve(ljs_script *s, uint64_t id, const char *data, size_t length) {
  return complete(s, id, data, length, EVENT_RESOLVE);
}

int ljs_reject(ljs_script *s, uint64_t id, const char *error) {
  return error ? complete(s, id, error, strlen(error), EVENT_REJECT) : LJS_INVALID;
}

#define FIELD(r, field) *(size_t *)((char *)(r) + (field))

// Whether the idle collection has to mark R. A realm that opened little since its last mark
// only gives its free pages back.
ENGINE_ABI int js_idle_marks(ljs_script *r) {
  if (FIELD(r, POOL_USED) >= GC_IDLE_BYTES || FIELD(r, HEAP_COPY)) return 1;
  js_page_trim(r, 0);
  return 0;
}

// Return when to collect if the script stays this quiet, or INFINITY.
static double idle_time(ljs_script *s, double now) {
  size_t used = 0, gain = 0, live = 0, *seen = &FIELD(s, IDLE_USED);
  double *since = (void *)((char *)s + IDLE_SINCE);
  for (ljs_script *r = (void *)FIELD(s, REALM_ROOT); r; r = (void *)FIELD(r, REALM_NEXT)) {
    if (!FIELD(r, POOL_START)) continue;
    size_t opened = FIELD(r, POOL_USED) + (FIELD(r, HEAP_COPY) ? FIELD(r, GC_OPENED) : 0);
    used += opened;
    // What js_idle_marks leaves is no reason to come again.
    gain += FIELD(r, POOL_EMPTY) + (opened >= GC_IDLE_BYTES ? opened : 0);
    live += FIELD(r, POOL_LIVE);
  }
  if (used < *seen || used - *seen > GC_IDLE_BYTES || !*since) {
    *seen = used;
    *since = now;
  }
  return gain < GC_IDLE_LEAST || gain < live / 8 ? INFINITY : *since + GC_IDLE_MS;
}

// When the loop of a host has to call ljs_poll for that collection, or INFINITY.
double js_idle_due(ljs_script *s) {
  return idle_time(s, js_monotonic_now());
}

// Wait for a host completion, async notification or the next JS timer. A poll also collects
// for a script that waits for nothing.
ENGINE_ABI int js_thread_event(ljs_script *s, uint64_t *target, double deadline) {
  size_t *slot = (void *)((char *)s + RUN_MODE);
  size_t mode = *slot;
  // After one event, only check whether another poll is needed.
  if (mode == RUN_POLL) *slot = RUN_YIELD;
  if (mode == RUN_YIELD && isfinite(deadline)) return EVENT_PENDING;
  struct threads *g = js_threads(s, 0);
  if (!g) {
    if (!isfinite(deadline) && mode != RUN_POLL) return 0;
    for (double now; deadline > (now = js_monotonic_now()); ) {
      double idle = idle_time(s, now);
      if (idle <= now) return EVENT_IDLE;
      if (!isfinite(deadline)) return 0;
      if (mode >= RUN_POLL) return EVENT_PENDING;
      suspend(NULL, fmin(deadline, idle));
    }
    return EVENT_TIMER;
  }
  pthread_mutex_lock(&g->lock);
  int status = 0;
  if (s == g->main) {
    free(g->delivery);
    g->delivery = NULL;
  }
  while (!g->stop && !interrupted(s)) {
    if (s == g->main && g->ready) {
      if (mode == RUN_YIELD) {
        status = EVENT_PENDING;
        break;
      }
      struct request *r = (struct request *)g->ready;
      ring_remove(&g->ready, g->ready);
      target[0] = r->target;
      g->delivery = r->response;
      target[1] = (uintptr_t)g->delivery;
      status = r->status;
      free(r);
      break;
    }
    struct node *p = g->woken;
    while (p && ((struct waiter *)p)->script != s) p = p->next == g->woken ? NULL : p->next;
    if (p) {
      if (mode == RUN_YIELD) {
        status = EVENT_PENDING;
        break;
      }
      struct waiter *w = (struct waiter *)p;
      ring_remove(&g->woken, p);
      *target = w->target;
      status = w->status;
      free(w);
      break;
    }
    double now = js_monotonic_now(), until = deadline;
    int pending = isfinite(deadline);
    if (pending && now < g->earliest) {
      if (g->earliest < until) until = g->earliest;
    } else {
      // Settle timed out waiters of every script and find this script's next timeout.
      int moved = 0;
      g->earliest = INFINITY;
      p = g->order;
      for (struct node *last = p ? p->prev : NULL; p; ) {
        struct node *next = p == last ? NULL : p->next;
        struct waiter *w = (struct waiter *)p;
        if (w->target && w->until <= now) {
          unwait(g, w);
          w->status = 2;
          ring_add(&g->woken, p);
          moved = 1;
        } else if (w->target) {
          if (w->until < g->earliest) g->earliest = w->until;
          if (w->script == s) {
            pending = 1;
            if (w->until < until) until = w->until;
          }
        }
        p = next;
      }
      if (moved) {
        pthread_cond_broadcast(&g->signal);
        continue;
      }
    }
    if (deadline <= now) {
      status = EVENT_TIMER;
      break;
    }
    double idle = idle_time(s, now);
    if ((idle > now || mode != RUN_POLL) && (s != g->main || !g->requests.count)) {
      if (!pending) break;
      if (!isfinite(until) && s == g->main && !g->workers) break;
    }
    if (idle <= now) {
      status = EVENT_IDLE;
      break;
    }
    if (mode >= RUN_POLL) {
      status = EVENT_PENDING;
      break;
    }
    suspend(g, fmin(until, idle));
  }
  pthread_mutex_unlock(&g->lock);
  return status;
}

void js_threads_close(ljs_script *s, int destroy) {
  struct threads **slot = (void *)((char *)s + THREAD_GROUP);
  struct threads *g = *slot;
  if (g->main != s) return;
  if (g->join) {
    pthread_mutex_lock(&g->lock);
    g->stop = 1;
    pthread_cond_broadcast(&g->signal);
    pthread_mutex_unlock(&g->lock);
    g->join(s);
    g->join = NULL;
    g->stop = 0;
  }
  // Keep the lock and ID sequence alive for late replies after a run.
  pthread_mutex_lock(&g->lock);
  drain(&g->order, 0);
  drain(&g->woken, 0);
  for (size_t i = 0; g->requests.slots && i < (size_t)1 << g->requests.bits; i++) drain(g->requests.slots + i, 1);
  drain(&g->ready, 1);
  free(g->waiters.slots);
  free(g->requests.slots);
  g->waiters = g->requests = (struct table){0};
  free(g->delivery);
  g->delivery = NULL;
  pthread_mutex_unlock(&g->lock);
  if (!destroy) return;
  pthread_mutex_lock(&groups_lock);
  struct threads **link = &groups;
  while (*link != g) link = &(*link)->next;
  *link = g->next;
  pthread_mutex_unlock(&groups_lock);
  pthread_cond_destroy(&g->signal);
  pthread_mutex_destroy(&g->lock);
  free(g);
  *slot = NULL;
}
