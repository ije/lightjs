// The pages of the pool. Assembly allocates, marks and finds cells (gc_allocate.inc,
// gc_mark.inc). It calls this file only for whole pages: to get one with free cells, to
// close the pages in use before a mark and to sweep the bitmaps after it.
//
// A page has cells of one size, and of one kind if they are small. While a page is open,
// all its cells count as live and its free runs are linked: the first word of a run has the
// address of the next one, and the words of the run in the top 16 bits.
#include "pages.h"
#include <stdlib.h>
#include <string.h>

#ifdef __x86_64__
#define PAGE_CALL ENGINE_ABI __attribute__((visibility("hidden"), force_align_arg_pointer))
#else
#define PAGE_CALL ENGINE_ABI __attribute__((visibility("hidden")))
#endif

ENGINE_ABI void js_release_pages(ljs_script *s, char *from, char *to);
extern const uint16_t js_page_words[WIDE_CLASSES] __attribute__((visibility("hidden")));

struct bin {
  uintptr_t cursor, end, next;
  uint32_t pages, open : 24, shared : 8;  // SHARED: KB from pages of other bins
};

_Static_assert(sizeof(struct bin) == BIN_BYTES && offsetof(struct bin, end) == BIN_END &&
  offsetof(struct bin, next) == BIN_NEXT && offsetof(struct bin, pages) == BIN_PAGES && BIN_COUNT < 256, "bin layout");

// Pages to clear at once.
#define CLEAR_PAGES 4
// A bin opens a page of its own once it used as much from shared ones since the last mark. It
// gets SHARE_BYTES of a page for all kinds. Larger cells come one by one from pages with wider ones.
#define SHARE_BYTES 1024
#define SHARE_MOST (PAGE_BYTES / 1024)

#define BASE(s) POOL_WORD(s, POOL_START)
#define FRESH(s) POOL_WORD(s, POOL_FRESH)
#define USED(s) POOL_WORD(s, POOL_USED)
#define EMPTY(s) POOL_WORD(s, POOL_EMPTY)

static struct bin *bins(ljs_script *s) {
  return (struct bin *)((char *)s + BINS);
}

static size_t page_count(ljs_script *s) {
  return (FRESH(s) - BASE(s)) >> PAGE_BITS;
}

static uint64_t bits_below(size_t n) {
  return n < 64 ? ((uint64_t)1 << n) - 1 : ~(uint64_t)0;
}

#ifdef LJS_CHECK_HEAP
#define CHECKED 1
// Collect often, and break the dead cells so that their users fail.
#define FULL(s) (USED(s) >= 0x40000)
static void check_page(ljs_script *s, struct row *rows, size_t i) {
  struct page *p = page_at(rows, i);
  if (p->state & STATE_TAIL) return;
  for (size_t cell = 0, cells = page_cells(p); cell < 8 * 64; cell++) {
    uint64_t live = rows[i].words[cell / 64].live >> (cell & 63) & 1, mark = rows[i].words[cell / 64].mark >> (cell & 63) & 1;
    if (cell >= cells) {
      if (p->state & STATE_MIXED ? cell < 128 && (live | mark) : live | mark) abort();
      continue;
    }
    if (mark > live || (live && cell_kind(rows, i, cell) % 16 >= KINDS)) abort();
    if (live && !mark) memset((char *)BASE(s) + (i << PAGE_BITS) + cell * p->words * 8, 0xdb, cell_words(p) * 8);
  }
}

// While pages are open their mark bits tell which cells are free. Each run must be whole
// cells of its page that are free and in no other run.
static void check_runs(ljs_script *s) {
  struct row *rows = pool_rows(s);
  for (int again = 0; again < 2; again++) {
    for (struct bin *b = bins(s), *last = b + BIN_COUNT; b < last; b++) {
      if (!b->open) continue;
      size_t i = b->open - 1, cell = page_at(rows, i)->words * 8;
      uintptr_t from = b->cursor, end = b->end, next = b->next, start = BASE(s) + (i << PAGE_BITS);
      for (;;) {
        if (from != end && (from < start || from > end || end > start + PAGE_BYTES || (from - start) % cell || (end - from) % cell)) abort();
        for (size_t c = (from - start) / cell; from != end && c < (end - start) / cell; c++) {
          if ((rows[i].words[c / 64].mark >> (c & 63) & 1) == again) abort();
          rows[i].words[c / 64].mark ^= (uint64_t)1 << (c & 63);
        }
        if (!next) break;
        uint64_t head = *(uint64_t *)next;
        from = next;
        end = from + (head >> 48) * 8;
        next = head & 0xffffffffffff;
      }
    }
    // The script got the other cells since the last check.
    for (size_t i = 0; !again && i < page_count(s); i++)
      for (size_t w = 0; page_at(rows, i)->words && w * 64 < page_cells(page_at(rows, i)); w++) rows[i].words[w].mark = 0;
  }
}

// Lreserve gives this cell to the script.
PAGE_CALL void js_page_give(ljs_script *s, uintptr_t at, size_t bytes) {
  size_t offset = at - BASE(s), i = offset >> PAGE_BITS;
  if (offset >= POOL_BYTES || page_at(pool_rows(s), i)->state & STATE_LARGE) return;
  size_t size = page_at(pool_rows(s), i)->words * 8, cell = (offset & (PAGE_BYTES - 1)) / size;
  uint64_t bit = (uint64_t)1 << (cell & 63), *free = &pool_rows(s)[i].words[cell / 64].mark;
  if ((offset & (PAGE_BYTES - 1)) % size || bytes > size || !(*free & bit)) abort();
  *free &= ~bit;
}
#else
#define CHECKED 0
#define check_runs(s) (void)0
#define FULL(s) (USED(s) >= POOL_WORD(s, POOL_BUDGET))
#endif

// Find COUNT free pages at the lowest address. Return POOL_PAGES if there is no room.
static size_t find_pages(ljs_script *s, size_t count) {
  struct row *rows = pool_rows(s);
  size_t used = page_count(s), i = POOL_WORD(s, POOL_HOLE), run = 0;
  uint32_t *span = &((uint32_t *)((char *)s + POOL_SPAN))[0];
  if (count > 1 && count >= span[0] && span[1] > i) i = span[1];
  for (; i < used && run < count; i++) {
    struct page *p = page_at(rows, i);
    if (*(uint64_t *)p) run = 0;
    else run++;
    if (p->state & STATE_LARGE) i += (p->link - 1) / PAGE_WORDS;
  }
  // The rest can come from behind the used pages. Only a full pool opens the reserve.
  size_t limit = POOL_PAGES - (POOL_WORD(s, POOL_STATE) > POOL_TIGHT ? 0 : GC_RECLAIM >> PAGE_BITS);
  size_t first = i - run;
  if (run < count && first + count > limit) return POOL_PAGES;
  return first;
}

// New cells without references can hold old data. In others it would keep garbage alive.
static void clear(void *start, size_t bytes, int kind) {
  int dirty = kind >> KIND_LEAF_BIT & 1;
#ifdef LJS_CHECK_HEAP
  memset(start, dirty ? 0xdb : 0, bytes);
#else
  if (!dirty) memset(start, 0, bytes);
#endif
}

// Clear page I and the free pages after it. This is much faster for a long piece.
static void clear_pages(ljs_script *s, size_t i) {
  struct row *rows = pool_rows(s);
  size_t end = i, last = page_count(s) - i < CLEAR_PAGES ? page_count(s) : i + CLEAR_PAGES;
  for (; end < last && !*(uint64_t *)page_at(rows, end) && page_at(rows, end)->memory == MEMORY_OLD; end++)
    page_at(rows, end)->memory = MEMORY_CLEAR;
  memset((char *)BASE(s) + (i << PAGE_BITS), 0, (end - i) << PAGE_BITS);
}

// Take these pages for cells of KIND.
static char *take_pages(ljs_script *s, size_t first, size_t count, int kind) {
  struct row *rows = pool_rows(s);
  char *start = (char *)BASE(s) + (first << PAGE_BITS);
  for (size_t i = 0; i < count; i++) {
    struct page *p = page_at(rows, first + i);
    if (CHECKED) clear(start + (i << PAGE_BITS), PAGE_BYTES, kind);
    if (p->memory) EMPTY(s) -= PAGE_BYTES;
    if (!CHECKED && p->memory == MEMORY_OLD && !(kind & 1 << KIND_LEAF_BIT)) clear_pages(s, first + i);
    *p = (struct page){0};
    // The kinds of a mixed page can still be there.
    rows[first + i] = (struct row){0};
  }
  if (first + count > page_count(s)) FRESH(s) = BASE(s) + ((first + count) << PAGE_BITS);
  return start;
}

// Link the free cells of page I and clear them if the page is OLD.
static void open_page(ljs_script *s, struct bin *b, size_t i, int old) {
  struct row *rows = pool_rows(s);
  size_t words = page_at(rows, i)->words, cells = PAGE_WORDS / words;
  uint64_t *start = (uint64_t *)(BASE(s) + (i << PAGE_BITS)), *last = NULL;
  size_t run = 0, length = 0;
  b->next = 0;
  for (size_t w = 0; w * 64 < cells; w++) {
    size_t count = cells - w * 64 < 64 ? cells - w * 64 : 64;
    uint64_t all = bits_below(count), holes = all & ~rows[i].words[w].live;
    rows[i].words[w].live = all;
    if (CHECKED) rows[i].words[w].mark = holes;
    while (holes) {
      size_t bit = __builtin_ctzll(holes);
      uint64_t rest = ~(holes >> bit);
      size_t n = rest ? __builtin_ctzll(rest) : 64;
      holes = n + bit < 64 ? holes & ~bits_below(n + bit) : 0;
      size_t cell = w * 64 + bit;
      // A run can go on in the next word.
      if (length && run + length == cell) length += n;
      else run = cell, length = n;
      uint64_t *p = start + run * words;
      if (old) clear(start + cell * words, n * words * 8, page_at(rows, i)->kind);
      if (run == cell) {
        if (last) *last |= (uintptr_t)p;
        else b->next = (uintptr_t)p;
        last = p;
      }
      *p = (uint64_t)(length * words) << 48;
      USED(s) += n * words * 8;
    }
  }
  b->cursor = b->end = 0;
  b->open = i + 1;
}

// Open a page for the cells of a bin.
// Out: 1, 0 if the pool needs a mark first, or 2 if it is full
static size_t open_bin(ljs_script *s, struct bin *b, size_t words, size_t kind) {
  struct row *rows = pool_rows(s);
  size_t i = b->pages;
  if (FULL(s)) return 0;
  if (i--) {
    b->pages = page_at(rows, i)->link;
    open_page(s, b, i, 1);
    return 1;
  }
  i = find_pages(s, 1);
  if (i == POOL_PAGES) return 2;
  take_pages(s, i, 1, words * 8 > SMALL_MAX ? 0 : kind);
  POOL_WORD(s, POOL_HOLE) = i + 1;
  struct page *p = page_at(rows, i);
  p->recip = ((uint64_t)1 << 32) / (words * 8) + 1;
  p->words = words;
  if (words * 8 > SMALL_MAX) p->state = STATE_MIXED;
  else p->kind = kind;
  p->bin = b - bins(s);
  open_page(s, b, i, 0);
  return 1;
}

// Make the next free run of a bin the current one if that is empty. Out: 0 if there is none
static int next_run(struct bin *b) {
  if (b->cursor != b->end) return 1;
  if (!b->next) return 0;
  uint64_t *run = (uint64_t *)b->next, head = *run;
  *run = 0;
  b->next = head & 0xffffffffffff;
  b->cursor = (uintptr_t)run;
  b->end = b->cursor + (head >> 48) * 8;
  return 1;
}

// Get room for a cell of BYTES. Out: the cell if it has pages of its own, 1 if its bin has a
// free run now, 0 if the pool needs a mark first, and 2 if it is full.
PAGE_CALL size_t js_page_open(ljs_script *s, size_t bytes, size_t kind) {
  size_t words = (bytes + 7) / 8, result;
  if (words * 8 <= SMALL_MAX) {
    struct bin *all = bins(s) + words - SMALL_MIN / 8, *b = all + (kind & 15) * SMALL_SIZES;
    // Marks have to find records and weak containers by the kind of their page.
    if (b != all && !b->pages && b->shared < SHARE_MOST && kind != KIND_RECORD && kind != KIND_WEAK) {
      result = 1;
      while (result == 1 && !next_run(all)) result = open_bin(s, all, words, KIND_UNKNOWN);
      if (result == 1) {
        size_t size = words * 8, part = SHARE_BYTES - SHARE_BYTES % size;
        if (part > all->end - all->cursor) part = all->end - all->cursor;
        *b = (struct bin){all->cursor, all->cursor + part, 0, 0, all->open, b->shared + 1};
        all->cursor += part;
      }
    } else result = open_bin(s, b, words, kind);
  } else if (words * 8 <= WIDE_MAX) {
    size_t class = 0;
    while (js_page_words[class] < words) class++;
    struct bin *b = bins(s) + KINDS * SMALL_SIZES + class;
    words = js_page_words[class];
    // A rest must be too short for another cell.
    if (!b->pages && b->shared < SHARE_MOST)
      for (size_t k = class + 1; k < WIDE_CLASSES && js_page_words[k] < 2 * words; k++)
        if (next_run(b - class + k)) {
          // The whole cell, so that no bin has the rest of it.
          struct bin *from = b - class + k;
          size_t cell = from->cursor, size = js_page_words[k] * 8, i = (cell - BASE(s)) >> PAGE_BITS;
          from->cursor += size;
          b->shared += (size + 1023) / 1024;
          ((uint8_t *)&pool_rows(s)[i])[ROW_KINDS + (cell & (PAGE_BYTES - 1)) / size] = kind;
          return cell;
        }
    result = open_bin(s, b, words, kind);
  } else {
    struct row *rows = pool_rows(s);
    size_t count = (words + PAGE_WORDS - 1) / PAGE_WORDS, first = find_pages(s, count);
    if (first == POOL_PAGES) return 2;
    if (FULL(s)) return 0;
    result = (size_t)take_pages(s, first, count, kind);
    if (count == 1) POOL_WORD(s, POOL_HOLE) = first + 1;
    struct page *p = page_at(rows, first);
    p->kind = kind;
    p->state = STATE_LARGE;
    p->link = words;
    rows[first].words[0].live = 1;
    for (size_t i = 1; i < count; i++) *page_at(rows, first + i) = (struct page){.state = STATE_TAIL, .link = first};
    USED(s) += count << PAGE_BITS;
    if (count > 1) {
      uint32_t *span = (uint32_t *)((char *)s + POOL_SPAN);
      if (count <= span[0] || first + count > span[1]) span[0] = count, span[1] = first + count;
    }
  }
  check_runs(s);
  if (result && result != 2 && POOL_WORD(s, POOL_STATE) == POOL_RETRIED) POOL_WORD(s, POOL_STATE) = POOL_TIGHT;
  return result;
}

// Let a cell with pages of its own grow or shrink in place to BYTES. Return 0 if it is
// another cell or if the pages behind it are in use.
PAGE_CALL size_t js_page_resize(ljs_script *s, uintptr_t cell, size_t bytes) {
  size_t offset = cell - BASE(s), i = offset >> PAGE_BITS;
  if (offset >= POOL_BYTES || offset & (PAGE_BYTES - 1) || bytes > POOL_LIMIT) return 0;
  struct row *rows = pool_rows(s);
  struct page *p = page_at(rows, i);
  if (!(p->state & STATE_LARGE)) return 0;
  size_t words = (bytes + 7) / 8, used = page_count(s);
  size_t from = i + (p->link + PAGE_WORDS - 1) / PAGE_WORDS, to = i + (words + PAGE_WORDS - 1) / PAGE_WORDS;
  if (to > from) {
    if (to > POOL_PAGES - (GC_RECLAIM >> PAGE_BITS) || FULL(s)) return 0;
    for (size_t k = from; k < to && k < used; k++)
      if (*(uint64_t *)page_at(rows, k)) return 0;
    take_pages(s, from, to - from, p->kind);
    for (size_t k = from; k < to; k++) *page_at(rows, k) = (struct page){.state = STATE_TAIL, .link = i};
  }
  for (size_t k = to; k < from; k++) *page_at(rows, k) = (struct page){.memory = MEMORY_OLD};
  if (to < from) {
    EMPTY(s) += (from - to) << PAGE_BITS;
    if (POOL_WORD(s, POOL_HOLE) > to) POOL_WORD(s, POOL_HOLE) = to;
    POOL_WORD(s, POOL_SPAN) = 0;
  }
  USED(s) += (to - from) << PAGE_BITS;
  p->link = words;
  return 1;
}

static int page_full(struct row *row, struct page *p) {
  size_t cells = PAGE_WORDS / p->words;
  for (size_t w = 0; w * 64 < cells; w++)
    if (row->words[w].live != bits_below(cells - w * 64)) return 0;
  return 1;
}

static void free_run(struct row *row, size_t from, size_t count) {
  for (size_t n; count; from += n, count -= n) {
    size_t bit = from & 63;
    n = 64 - bit < count ? 64 - bit : count;
    row->words[from / 64].live &= ~(bits_below(n) << bit);
  }
}

// Take the free runs back from the bins. Their pages come first when they open again.
PAGE_CALL void js_page_close(ljs_script *s) {
  struct row *rows = pool_rows(s);
  check_runs(s);
  for (struct bin *b = bins(s), *last = b + BIN_COUNT; b < last; b++) {
    b->shared = 0;
    if (!b->open) continue;
    size_t i = b->open - 1;
    struct page *p = page_at(rows, i);
    uintptr_t from = b->cursor, end = b->end, next = b->next, start = BASE(s) + (i << PAGE_BITS);
    // A page with free cells is in the list of its bin. Another bin can have a part of it.
    int listed = !page_full(rows + i, p), left = 0;
    for (;;) {
      size_t cells = (end - from) / 8 / p->words;
      if (cells) {
        free_run(rows + i, (from - start) / 8 / p->words, cells);
        for (size_t c = (from - start) / 8 / p->words, n = c + cells; CHECKED && c < n; c++) rows[i].words[c / 64].mark &= ~((uint64_t)1 << (c & 63));
        USED(s) -= cells * p->words * 8;
        left = 1;
      }
      if (!next) break;
      uint64_t head = *(uint64_t *)next;
      from = next;
      end = from + (head >> 48) * 8;
      next = head & 0xffffffffffff;
    }
    if (left && !listed) {
      p->link = bins(s)[p->bin].pages;
      bins(s)[p->bin].pages = i + 1;
    }
    b->cursor = b->end = b->next = b->open = 0;
  }
}

// Free the cells without a mark and clear the marks. All bins are closed.
// Out: bytes of the other cells
PAGE_CALL size_t js_page_sweep(ljs_script *s) {
  struct row *rows = pool_rows(s);
  uint64_t (*waits)[(1 << WAIT_SHIFT) / 8] = (void *)(POOL_WORD(s, POOL_MARK) + POOL_WAITS);
  struct bin *list = bins(s);
  uint32_t *tails[BIN_COUNT];
  size_t live = 0, count = page_count(s), hole = count;
  for (size_t i = 0; i < BIN_COUNT; i++) tails[i] = &list[i].pages;
  for (size_t i = 0; i < count; i++) {
    struct page *p = page_at(rows, i);
    struct row *row = rows + i;
    size_t cells = 0, pages = 1;
    if (!*(uint64_t *)p) {
      if (hole == count) hole = i;
      continue;
    }
#ifdef LJS_CHECK_HEAP
    check_page(s, rows, i);
#endif
    if (p->state & STATE_WAITING) {
      memset(waits[i], 0, sizeof *waits);
      p->state &= ~STATE_WAITING;
    }
    if (p->state & STATE_LARGE) {
      pages = (p->link + PAGE_WORDS - 1) / PAGE_WORDS;
      if (row->words[0].mark) {
        row->words[0].mark = 0;
        live += pages << PAGE_BITS;
        i += pages - 1;
        continue;
      }
      row->words[0].live = 0;
    } else {
      size_t all = PAGE_WORDS / p->words;
      for (size_t w = 0; w * 64 < all; w++) {
        uint64_t marks = row->words[w].mark;
        row->words[w].mark = 0;
        row->words[w].live = marks;
        cells += __builtin_popcountll(marks);
      }
      if (cells) {
        live += cells * p->words * 8;
        if (cells < all) {
          *tails[p->bin] = i + 1;
          tails[p->bin] = &p->link;
        }
        continue;
      }
    }
    if (hole == count) hole = i;
    for (size_t k = 0; k < pages; k++) *page_at(rows, i + k) = (struct page){.memory = MEMORY_OLD};
    EMPTY(s) += pages << PAGE_BITS;
    i += pages - 1;
  }
  for (size_t i = 0; i < BIN_COUNT; i++) *tails[i] = 0;
  POOL_WORD(s, POOL_HOLE) = hole;
  POOL_WORD(s, POOL_SPAN) = 0;
  return live;
}

// Forget the pool of an earlier run.
PAGE_CALL void js_page_reset(ljs_script *s) {
  memset(bins(s), 0, BIN_COUNT * sizeof(struct bin));
  char *start = (char *)BASE(s), *rows = (char *)pool_rows(s);
  size_t count = page_count(s);
  if (!start || !count) return;
  js_release_pages(s, start, start + (count << PAGE_BITS));
  js_release_pages(s, rows - count * sizeof(struct page), rows + count * sizeof(struct row));
}

// Give free pages back to the system, except for the first KEEP bytes of them.
PAGE_CALL void js_page_trim(ljs_script *s, size_t keep) {
  struct row *rows = pool_rows(s);
  char *start = (char *)BASE(s);
  size_t count = page_count(s), last = 0;
  for (size_t i = 0, end; i < count; i = end) {
    end = i + 1;
    struct page *p = page_at(rows, i);
    if (*(uint64_t *)p) {
      if (p->state & STATE_LARGE) end = i + (p->link + PAGE_WORDS - 1) / PAGE_WORDS;
      last = end;
      continue;
    }
    if (!p->memory) continue;
    if (keep >= PAGE_BYTES) {
      keep -= PAGE_BYTES;
      last = end;
      continue;
    }
    for (; end < count && !*(uint64_t *)page_at(rows, end) && page_at(rows, end)->memory; end++) page_at(rows, end)->memory = 0;
    p->memory = 0;
    EMPTY(s) -= (end - i) << PAGE_BITS;
    js_release_pages(s, start + (i << PAGE_BITS), start + (end << PAGE_BITS));
  }
  FRESH(s) = (uintptr_t)start + (last << PAGE_BITS);
  // The mark stacks.
  char *stack = (char *)POOL_WORD(s, POOL_MARK) + POOL_STACK;
  js_release_pages(s, stack, (char *)POOL_WORD(s, POOL_MARK) + POOL_AREAS);
}
