#ifndef LIGHTJS_THREADS_H
#define LIGHTJS_THREADS_H

#include "embed.h"
#include <pthread.h>

// Hash tables of rings. Each bucket keeps insertion order.
struct node {
  struct node *next, *prev;
  uintptr_t key;
};

struct table {
  struct node **slots;
  size_t count;
  unsigned bits;
};

struct threads {
  struct threads *next; // of all scripts, under the lock of the list
  pthread_mutex_t lock;
  pthread_cond_t signal;
  struct table waiters, requests;
  // Rings of waiting, settled and completed entries in arrival order.
  struct node *order, *woken, *ready;
  struct response *delivery;
  double earliest; // No unsettled async waiter times out before this.
  uint64_t next_id;
  ljs_script *main;
  void (*join)(ljs_script *);
  unsigned workers; // Workers that can still notify the main thread.
  int stop;
  void (*wake)(void *);
  void *context;
};

struct threads *js_threads(ljs_script *s, int create);
uint64_t js_text_copy(char *out, const char *data, size_t length, int *invalid);
void js_threads_close(ljs_script *s, int destroy);
void js_threads_wake(ljs_script *s);
double js_threads_due(ljs_script *s);
double js_idle_due(ljs_script *s);
ENGINE_ABI double js_monotonic_now(void);
ENGINE_ABI void js_shared_lock(ljs_script *s);
ENGINE_ABI void js_shared_unlock(ljs_script *s);

#endif
