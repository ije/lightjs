#ifndef LIGHTJS_PAGES_H
#define LIGHTJS_PAGES_H
#include "engine.h"
#include "embed.h"
#include <stddef.h>
#include <stdint.h>

#define POOL_WORD(s, field) *(uintptr_t *)((char *)(s) + (field))

// The memory of a free page. Without any it is clear, too.
enum { MEMORY_NONE, MEMORY_OLD, MEMORY_CLEAR };

// The record of a pool page. Free pages have only zeros in the first word.
struct page {
  uint32_t recip;  // 2^32 / size, rounded up. 0 for a page with one cell
  uint16_t words;  // of a cell. 0 if it is large
  uint8_t kind;
  uint8_t state;   // STATE_*
  uint32_t link;   // PAGE_LINK
  uint8_t bin;
  uint8_t memory;  // MEMORY_*
  uint16_t unused;
};

struct row {
  struct { uint64_t live, mark; } words[PAGE_WORDS / 4 / 64];
};

_Static_assert(sizeof(struct page) == 16 && POOL_PAGES * 16 <= POOL_ROWS && offsetof(struct page, link) == PAGE_LINK &&
  offsetof(struct page, words) * 8 == PAGE_CELL_WORDS && offsetof(struct page, kind) * 8 == PAGE_KIND &&
  offsetof(struct page, state) * 8 == PAGE_STATE && COLLECTION_WEAK_ENTRY == 56 && sizeof(struct row) == 1 << ROW_SHIFT, "page layout");

static inline struct row *pool_rows(const void *s) {
  return (struct row *)(POOL_WORD(s, POOL_MARK) + POOL_ROWS);
}

// The record of page I, from the row of page 0.
static inline struct page *page_at(struct row *rows, size_t i) {
  return (struct page *)rows - 1 - i;
}

static inline size_t page_cells(const struct page *p) {
  return p->words ? PAGE_WORDS / p->words : 1;
}

static inline size_t cell_words(const struct page *p) {
  return p->words ? p->words : p->link;
}

static inline int cell_kind(struct row *rows, size_t page, size_t cell) {
  struct page *p = page_at(rows, page);
  return p->state & STATE_MIXED ? ((uint8_t *)&rows[page])[ROW_KINDS + cell] : p->kind;
}

// Find the live cell with the word at OFFSET of the pool. Return its first word, or -1.
static inline ptrdiff_t cell_at(struct row *rows, size_t offset, struct page **found) {
  size_t i = offset >> PAGE_BITS;
  struct page *p = page_at(rows, i);
  if (p->state & STATE_TAIL) p = page_at(rows, i = p->link);
  size_t cell = (offset & (PAGE_BYTES - 1)) * (uint64_t)p->recip >> 32;
  *found = p;
  return rows[i].words[cell / 64].live >> (cell & 63) & 1 ? (ptrdiff_t)(i * PAGE_WORDS + cell * p->words) : -1;
}

static inline int cell_marked(struct row *rows, size_t offset) {
  struct page *p;
  ptrdiff_t at = cell_at(rows, offset, &p);
  if (at < 0) return 0;
  size_t cell = p->words ? at % PAGE_WORDS / p->words : 0;
  return rows[at / PAGE_WORDS].words[cell / 64].mark >> (cell & 63) & 1;
}

// Finds runs of cells in the pages from PAGE to END, without those of a leaf kind unless
// LEAVES is set. With SEEN only cells with a mark that are not in it, which adds them.
struct cells {
  char *from, *to;
  struct row *rows;
  char *start;
  size_t page, end, word;
  uint64_t bits;
  uint64_t (*seen)[PAGE_WORDS / 4 / 64];
  int leaves;
};

static inline int next_cells(struct cells *c) {
  while (!c->bits) {
    if (c->page >= c->end) return 0;
    struct page *p = page_at(c->rows, c->page);
    if (c->word * 64 >= page_cells(p) || (p->kind & 1 << KIND_LEAF_BIT && !c->leaves)) {
      c->page++;
      c->word = 0;
      continue;
    }
    struct row *row = c->rows + c->page;
    c->bits = row->words[c->word].live;
    if (c->seen) {
      c->bits = row->words[c->word].mark & ~c->seen[c->page][c->word];
      c->seen[c->page][c->word] |= c->bits;
    }
    if (p->state & STATE_MIXED && !c->leaves)
      for (uint64_t rest = c->bits; rest; rest &= rest - 1) {
        size_t bit = __builtin_ctzll(rest);
        if (((uint8_t *)row)[ROW_KINDS + c->word * 64 + bit] & 1 << KIND_LEAF_BIT) c->bits &= ~((uint64_t)1 << bit);
      }
    c->word++;
  }
  struct page *p = page_at(c->rows, c->page);
  size_t bit = __builtin_ctzll(c->bits);
  uint64_t rest = ~(c->bits >> bit);
  size_t count = rest ? __builtin_ctzll(rest) : 64;
  c->bits = bit + count < 64 ? c->bits >> (bit + count) << (bit + count) : 0;
  c->from = c->start + (c->page << PAGE_BITS) + ((c->word - 1) * 64 + bit) * p->words * 8;
  c->to = c->from + count * cell_words(p) * 8;
  return 1;
}

// The cells of the pool of S, whose memory is DELTA behind the addresses in it.
static inline struct cells pool_cells(const void *s, uintptr_t delta) {
  uintptr_t start = POOL_WORD(s, POOL_START);
  return (struct cells){.rows = (void *)((char *)pool_rows(s) + delta), .start = (char *)start + delta,
    .end = (POOL_WORD(s, POOL_FRESH) - start) >> PAGE_BITS};
}

ENGINE_ABI size_t js_page_open(ljs_script *s, size_t bytes, size_t kind);
ENGINE_ABI size_t js_page_resize(ljs_script *s, uintptr_t cell, size_t bytes);
ENGINE_ABI void js_page_close(ljs_script *s);
ENGINE_ABI size_t js_page_sweep(ljs_script *s);
ENGINE_ABI size_t js_page_unmark(ljs_script *s);
ENGINE_ABI void js_page_reset(ljs_script *s);
ENGINE_ABI void js_page_trim(ljs_script *s, size_t keep);
#endif
