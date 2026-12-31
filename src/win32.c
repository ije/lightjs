// Memory, time zones and the C calls of the engine on Windows.
#define _CRT_RAND_S
#define _WIN32_WINNT 0x0a00
#include "embed.h"
#include "win32.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The engine reserves large areas and expects pages on first use. Windows only
// commits them on request, so a handler does it for each fault in these regions.
struct region {
  uintptr_t base, end;
  size_t live;  // bytes that are not unmapped
};

#define COMMIT_STEP 0x40000

static SRWLOCK lock = SRWLOCK_INIT;
static struct region *regions;  // by address
static size_t region_count, region_capacity;
static DWORD stopper;  // thread that holds the lock while it stops another

// The first region that ends above ADDRESS
static size_t region_at(uintptr_t address) {
  size_t low = 0, high = region_count;
  while (low < high) {
    size_t middle = (low + high) / 2;
    if (regions[middle].end <= address) low = middle + 1;
    else high = middle;
  }
  return low;
}

// Commit up to the end of the step. Never touch committed pages, which can be
// code or a guard.
static int commit_at(uintptr_t address, uintptr_t limit) {
  MEMORY_BASIC_INFORMATION info;
  if (!VirtualQuery((void *)address, &info, sizeof info)) return 0;
  // Another thread can be first.
  if (info.State == MEM_COMMIT) return info.Protect == PAGE_READWRITE;
  uintptr_t base = (uintptr_t)info.BaseAddress, end = base + info.RegionSize;
  if (end > limit) end = limit;
  return VirtualAlloc((void *)base, end - base, MEM_COMMIT, PAGE_READWRITE) != NULL;
}

static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e) {
  const EXCEPTION_RECORD *r = e->ExceptionRecord;
  if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->ExceptionInformation[0] > 1) return EXCEPTION_CONTINUE_SEARCH;
  uintptr_t address = r->ExceptionInformation[1];
  int held = __atomic_load_n(&stopper, __ATOMIC_RELAXED) == GetCurrentThreadId();
  if (!held) AcquireSRWLockShared(&lock);
  size_t i = region_at(address);
  int done = i < region_count && regions[i].base <= address &&
    commit_at(address, (address & ~(uintptr_t)(COMMIT_STEP - 1)) + COMMIT_STEP);
  if (!held) ReleaseSRWLockShared(&lock);
  return done ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}

static BOOL CALLBACK add_handler(INIT_ONCE *once, void *data, void **context) {
  (void)once, (void)data, (void)context;
  return AddVectoredExceptionHandler(1, on_fault) != NULL;
}

void *js_map(void *hint, size_t size) {
  static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
  if (!InitOnceExecuteOnce(&once, add_handler, NULL, NULL)) return MAP_FAILED;
  size = (size + 0xffff) & ~(size_t)0xffff;
  void *p = hint ? VirtualAlloc(hint, size, MEM_RESERVE, PAGE_READWRITE) : NULL;
  if (!p && !(p = VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_READWRITE))) return MAP_FAILED;
  AcquireSRWLockExclusive(&lock);
  if (region_count == region_capacity) {
    size_t capacity = region_capacity ? region_capacity * 2 : 64;
    struct region *list = realloc(regions, capacity * sizeof *list);
    if (!list) {
      ReleaseSRWLockExclusive(&lock);
      VirtualFree(p, 0, MEM_RELEASE);
      return MAP_FAILED;
    }
    regions = list;
    region_capacity = capacity;
  }
  size_t i = region_at((uintptr_t)p);
  memmove(regions + i + 1, regions + i, (region_count++ - i) * sizeof *regions);
  regions[i] = (struct region){(uintptr_t)p, (uintptr_t)p + size, size};
  ReleaseSRWLockExclusive(&lock);
  return p;
}

// Windows releases whole reservations only, so the address space of a part
// stays reserved until the last part goes.
int js_unmap(void *p, size_t size) {
  AcquireSRWLockExclusive(&lock);
  size_t i = region_at((uintptr_t)p);
  struct region *r = regions + i;
  // Sizes round up to the end of the region.
  if (((uintptr_t)p + size + 0xffff & ~(uintptr_t)0xffff) >= r->end) size = r->end - (uintptr_t)p;
  int whole = !(r->live -= size);
  void *base = (void *)r->base;
  if (whole) memmove(r, r + 1, (--region_count - i) * sizeof *r);
  ReleaseSRWLockExclusive(&lock);
  return (whole ? VirtualFree(base, 0, MEM_RELEASE) : VirtualFree(p, size, MEM_DECOMMIT)) ? 0 : -1;
}

int js_protect(void *p, size_t size, int prot) {
  DWORD old, flags = prot & PROT_EXEC ? PAGE_EXECUTE_READ : prot ? PAGE_READWRITE : PAGE_NOACCESS;
  // Only committed pages have a protection.
  return VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE) && VirtualProtect(p, size, flags, &old) ? 0 : -1;
}

int js_discard(void *p, size_t size) {
  return VirtualFree(p, size, MEM_DECOMMIT) ? 0 : -1;
}

// System calls fail on pages that are not committed, so do it before the host
// gets the address of engine memory.
int js_commit(const void *p, size_t size) {
  uintptr_t at = (uintptr_t)p, end = at + size;
  int done = 1;
  AcquireSRWLockShared(&lock);
  size_t i = region_at(at);
  if (i < region_count && regions[i].base <= at && end <= regions[i].end) {
    MEMORY_BASIC_INFORMATION info;
    while (done && at < end && (done = VirtualQuery((void *)at, &info, sizeof info) != 0)) {
      if (info.State == MEM_RESERVE) done = commit_at(at, (end + 0xfff) & ~(uintptr_t)0xfff);
      at = (uintptr_t)info.BaseAddress + info.RegionSize;
    }
  }
  ReleaseSRWLockShared(&lock);
  return done;
}

size_t js_page_size(void) {
  return 0x1000;
}

// A nested callback can run out of host stack before the script reaches its limit.
int js_stack_low(void) {
  ULONG_PTR low, high;
  GetCurrentThreadStackLimits(&low, &high);
  return (uintptr_t)&low - low < 64 * 1024;
}

// ARM64 systems emulate x64. To suspend such a thread, they overwrite memory below
// its sp, where the engine keeps live data.
int js_thread_stops(void) {
#ifdef __aarch64__
  return 1;
#else
  USHORT process, machine;
  return IsWow64Process2(GetCurrentProcess(), &process, &machine) && machine == IMAGE_FILE_MACHINE_AMD64;
#endif
}

// Stop the script thread and read S and K. It must not hold the lock, which a
// fault of this thread needs.
int js_thread_stop(void *thread, uintptr_t *registers) {
  CONTEXT c = {.ContextFlags = CONTEXT_INTEGER};
  AcquireSRWLockExclusive(&lock);
  __atomic_store_n(&stopper, GetCurrentThreadId(), __ATOMIC_RELAXED);
  // The thread only stops for sure when its registers are read.
  if (SuspendThread(thread) == (DWORD)-1 || !GetThreadContext(thread, &c)) {
    js_thread_resume(thread);
    return 0;
  }
#ifdef __aarch64__
  registers[0] = c.X[22], registers[1] = c.X[20];
#else
  registers[0] = c.R15, registers[1] = c.R13;
#endif
  return 1;
}

void js_thread_resume(void *thread) {
  ResumeThread(thread);
  __atomic_store_n(&stopper, 0, __ATOMIC_RELAXED);
  ReleaseSRWLockExclusive(&lock);
}

// Other waits last up to 16 ms longer, the period of the system timer.
void *js_timer_new(void) {
  return CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
}

void js_timer_wait(void *timer, uint32_t microseconds) {
  LARGE_INTEGER due = {.QuadPart = -(int64_t)microseconds * 10};
  if (!timer || !SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) Sleep(microseconds / 1000 + 1);
  else WaitForSingleObject(timer, INFINITE);
}

void js_timer_free(void *timer) {
  if (timer) CloseHandle(timer);
}

// Windows has the time zones of IANA in its copy of ICU.
#define ICU(x) \
  x(int32_t, ucal_getDefaultTimeZone, (WCHAR *, int32_t, int *)) \
  x(int32_t, ucal_getCanonicalTimeZoneID, (const WCHAR *, int32_t, WCHAR *, int32_t, int8_t *, int *)) \
  x(void *, ucal_open, (const WCHAR *, int32_t, const char *, int, int *)) \
  x(void, ucal_close, (void *)) \
  x(void, ucal_setMillis, (void *, double, int *)) \
  x(int32_t, ucal_get, (const void *, int, int *)) \
  x(int8_t, ucal_getTimeZoneTransitionDate, (const void *, int, double *, int *))
#define DECLARE(type, name, args) static type (*name) args;
ICU(DECLARE)

static BOOL CALLBACK load_icu(INIT_ONCE *once, void *data, void **context) {
  (void)once, (void)data, (void)context;
  HMODULE icu = LoadLibraryExW(L"icu.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
#define LOAD(type, name, args) if (!icu || !(name = (void *)GetProcAddress(icu, #name))) return FALSE;
  ICU(LOAD)
  return TRUE;
}

static int icu_ready(void) {
  static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
  return InitOnceExecuteOnce(&once, load_icu, NULL, NULL);
}

int js_zone_default(char *out, size_t size) {
  WCHAR name[64];
  int error = 0;
  if (!icu_ready()) return 0;
  int32_t length = ucal_getDefaultTimeZone(name, 64, &error);
  if (error > 0 || length <= 0 || (size_t)length >= size) return 0;
  for (int32_t i = 0; i <= length; i++) out[i] = i < length ? (char)name[i] : 0;
  return 1;
}

static int64_t offset_at(void *calendar, double ms) {
  enum { UCAL_ZONE_OFFSET = 15, UCAL_DST_OFFSET = 16 };
  int error = 0;
  ucal_setMillis(calendar, ms, &error);
  return (int64_t)ucal_get(calendar, UCAL_ZONE_OFFSET, &error) + ucal_get(calendar, UCAL_DST_OFFSET, &error);
}

// Find the change after MS.
static int next_change(void *calendar, double *ms) {
  int error = 0;
  ucal_setMillis(calendar, *ms, &error);
  return ucal_getTimeZoneTransitionDate(calendar, 0, ms, &error) && error <= 0;
}

#define DAY 86400000
#define RULE_YEARS 28  // all combinations of leap years and weekdays

// Write the rule of the change that comes in each of RULE_YEARS years, like a
// POSIX TZ string: a month, a week, a weekday and a time, which can be past 24:00.
static int zone_rule(const int64_t *times, int64_t before, int64_t after, int64_t *rule) {
  for (int shift = 0; shift < 7; shift++) {
    int month = 0, weekday = 0, same = 0, last = 1;
    int64_t time = 0;
    for (int i = 0; i < RULE_YEARS; i++) {
      int64_t wall = times[i] + before - (int64_t)shift * DAY, day = wall / DAY;
      // Days to a date in the Gregorian calendar, with years from March
      int64_t z = day + 719468, era = z / 146097, doe = z - era * 146097;
      int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
      int m = (int)((5 * doy + 2) / 153), date = (int)(doy - (153 * m + 2) / 5 + 1);
      int year = (int)(yoe + era * 400 + (m >= 10));
      m = m < 10 ? m + 3 : m - 9;
      int days = m == 2 ? 28 + (year % 4 == 0 && (year % 100 || year % 400 == 0)) : 30 + ((m + (m >> 3)) & 1);
      int week = (date + 6) / 7;
      if (!i) month = m, weekday = (int)((day + 4) % 7), same = week, time = wall % DAY + (int64_t)shift * DAY;
      else if (m != month || (day + 4) % 7 != weekday || wall % DAY + (int64_t)shift * DAY != time) return 0;
      if (week != same) same = 0;
      if (date + 7 <= days) last = 0;
    }
    if (!same && !last) continue;
    rule[0] = month + !same;
    rule[1] = same ? 1 + 7 * (same - 1) : -6;
    rule[2] = weekday;
    rule[3] = time - before;
    rule[4] = after;
    return 1;
  }
  return 0;
}

// Write the pairs of a time and the offset from then on. RULES gets the two rules
// for later years in the order of their months, or stays zero.
size_t js_zone_changes(const char *name, int64_t *first, int64_t *changes, size_t limit, int64_t *rules) {
  const double end = 2145916800000, start = -1e13;  // 2038
  WCHAR id[64], canonical[128];
  int32_t length = 0;
  int error = 0;
  int8_t system;
  if (!icu_ready()) return SIZE_MAX;
  for (; name[length] && length < 63; length++) id[length] = name[length];
  ucal_getCanonicalTimeZoneID(id, length, canonical, 128, &system, &error);
  if (error > 0 || !system) return SIZE_MAX;
  void *calendar = ucal_open(id, length, "en", 1, &error);
  if (error > 0) return SIZE_MAX;
  size_t count = 0;
  double ms = start;
  memset(rules, 0, 10 * sizeof *rules);
  int64_t offset = *first = offset_at(calendar, start);
  int more = next_change(calendar, &ms);
  // Without rules the changes can go on after 2038, as in Morocco.
  double later = 7258118400000;  // 2200
  int recurring = next_change(calendar, &later);
  for (; more && count < limit && (!recurring || ms < end); more = next_change(calendar, &ms)) {
    int64_t next = offset_at(calendar, ms);
    if (next == offset) continue;
    changes[2 * count] = (int64_t)ms;
    changes[2 * count++ + 1] = offset = next;
  }
  if (recurring && more) {
    int64_t times[2][RULE_YEARS], offsets[2] = {0};
    int i = 0;
    for (; i < 2 * RULE_YEARS && more; i++, more = next_change(calendar, &ms)) {
      times[i & 1][i / 2] = (int64_t)ms;
      if (i < 2) offsets[i] = offset_at(calendar, ms);
    }
    if (i < 2 * RULE_YEARS || !zone_rule(times[0], offsets[1], offsets[0], rules) ||
        !zone_rule(times[1], offsets[0], offsets[1], rules + 5)) memset(rules, 0, 10 * sizeof *rules);
  }
  ucal_close(calendar);
  return count;
}

int getentropy(void *out, size_t size) {
  for (size_t i = 0; i < size; i += 4) {
    unsigned value;
    if (rand_s(&value)) return -1;
    memcpy((char *)out + i, &value, size - i < 4 ? size - i : 4);
  }
  return 0;
}

#ifdef __x86_64__
// The engine calls these with the registers of the System V ABI, see asm_x64.inc.
#define SYSV(type, name, params, args) \
  ENGINE_ABI __attribute__((force_align_arg_pointer)) type sysv_##name params { return name args; }
#define SYSV_MATH(name) SYSV(double, name, (double x), (x))
SYSV_MATH(acos)
SYSV_MATH(acosh)
SYSV_MATH(asin)
SYSV_MATH(asinh)
SYSV_MATH(atan)
SYSV_MATH(atanh)
SYSV_MATH(cbrt)
SYSV_MATH(cos)
SYSV_MATH(cosh)
SYSV_MATH(exp)
SYSV_MATH(expm1)
SYSV_MATH(log)
SYSV_MATH(log10)
SYSV_MATH(log1p)
SYSV_MATH(log2)
SYSV_MATH(sin)
SYSV_MATH(sinh)
SYSV_MATH(tan)
SYSV_MATH(tanh)
SYSV_MATH(trunc)
SYSV(double, atan2, (double y, double x), (y, x))
SYSV(void *, calloc, (size_t n, size_t size), (n, size))
SYSV(double, fma, (double x, double y, double z), (x, y, z))
SYSV(double, fmod, (double x, double y), (x, y))
SYSV(void, free, (void *p), (p))
SYSV(int, getentropy, (void *p, size_t n), (p, n))
SYSV(double, hypot, (double x, double y), (x, y))
SYSV(int, memcmp, (const void *a, const void *b, size_t n), (a, b, n))
SYSV(void *, memcpy, (void *a, const void *b, size_t n), (a, b, n))
SYSV(void *, memmove, (void *a, const void *b, size_t n), (a, b, n))
SYSV(void *, memset, (void *a, int b, size_t n), (a, b, n))
SYSV(double, pow, (double x, double y), (x, y))
SYSV(int, snprintf, (char *out, size_t n, const char *format, double x), (out, n, format, x))
SYSV(int, strcasecmp, (const char *a, const char *b), (a, b))
SYSV(char *, strchr, (const char *a, int b), (a, b))
SYSV(int, strcmp, (const char *a, const char *b), (a, b))
SYSV(size_t, strlen, (const char *a), (a))
SYSV(size_t, strnlen, (const char *a, size_t n), (a, n))
#endif
