// The parts of POSIX that mingw-w64 lacks, see win32.c.
#ifndef LIGHTJS_WIN32_H
#define LIGHTJS_WIN32_H

#include <stddef.h>
#include <stdint.h>

#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_PRIVATE 0
#define MAP_ANON 0
#define MAP_NORESERVE 0
#define MAP_FAILED ((void *)-1)
#define MADV_DONTNEED 0
#define _SC_PAGESIZE 0

#define mmap(hint, size, prot, flags, fd, offset) ((void)(prot), (void)(flags), js_map(hint, size))
#define munmap js_unmap
#define mprotect js_protect
#define madvise(p, size, advice) js_discard(p, size)
#define sysconf(name) js_page_size()

void *js_map(void *hint, size_t size);
int js_unmap(void *p, size_t size);
int js_protect(void *p, size_t size, int prot);
int js_discard(void *p, size_t size);
int js_commit(const void *p, size_t size);
size_t js_page_size(void);
int js_stack_low(void);
int getentropy(void *out, size_t size);
int js_thread_stops(void);
int js_thread_stop(void *thread, uintptr_t *registers);
void js_thread_resume(void *thread);
void *js_timer_new(void);
void js_timer_wait(void *timer, uint32_t microseconds);
void js_timer_free(void *timer);
int js_zone_default(char *out, size_t size);
size_t js_zone_changes(const char *name, int64_t *first, int64_t *changes, size_t limit, int64_t *rules);

#endif
