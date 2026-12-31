// Tests of the host API for long-lived scripts.
#include "lightjs.h"
#ifdef __APPLE__
#include <malloc/malloc.h>
#undef TRUE
#endif
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/mman.h>
#endif
#include <time.h>
#include <unistd.h>

#define CHECK(x) do { \
  if (!(x)) { \
    fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #x); \
    exit(1); \
  } \
} while (0)

#define STRING(s) ((ljs_value){.type = LJS_STRING, .data = (s), .length = strlen(s)})
#define NUMBER(n) ((ljs_value){.type = LJS_NUMBER, .number = (n)})
#define TEXT(s) ((ljs_value){.type = LJS_STRING, .data = (s), .length = sizeof(s) - 1})

static int is_text(ljs_value v, const char *text) {
  int same = v.type == LJS_STRING && v.length == strlen(text) && !memcmp(v.data, text, v.length);
  if (!same) fprintf(stderr, "type %u number %g: %s\n", v.type, v.number, v.type == LJS_STRING ? v.data : "");
  return same;
}

static int is_number(ljs_value v, double n) {
  int same = v.type == LJS_NUMBER && v.number == n;
  if (!same) fprintf(stderr, "type %u number %g: %s\n", v.type, v.number, v.type == LJS_STRING ? v.data : "");
  return same;
}

static ljs_script *start(const char *source) {
  ljs_script *s;
  ljs_value out;
  CHECK(!ljs_compile(&s, source, NULL));
  ljs_set_host(s, "host");
  int status = ljs_start(s, &out);
  if (status) fprintf(stderr, "start %d %s\n", status, out.data);
  CHECK(!status);
  return s;
}

static int eval(ljs_script *s, const char *source, ljs_value *out) {
  return ljs_eval(s, "test", source, strlen(source), out);
}

// The bytes in use of malloc, or zero if the system does not tell.
static size_t allocated(void) {
#ifdef __APPLE__
  malloc_statistics_t all;
  malloc_zone_statistics(NULL, &all);
  return all.size_in_use;
#else
  return 0;
#endif
}

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void persistence(void) {
  ljs_value out;
  ljs_script *s;
  CHECK(!ljs_compile(&s, "1", NULL));
  CHECK(ljs_call(s, "f", NULL, 0, &out) == LJS_INVALID);
  ljs_free(s);
  s = start("var total = 0; let lexical = 7; function add(n) { total += n; return total }\n"
            "var api = {base: 40, get(n) { return this.base + n }}; class C { static m() { return new C } } api.C = C; 'main'");
  CHECK(ljs_start(s, &out) == LJS_INVALID);
  double sum = 0;
  for (int i = 0; i < 20000; i++) {
    ljs_value n = NUMBER(i);
    CHECK(!ljs_call(s, "add", &n, 1, &out));
    CHECK(is_number(out, sum += i));
  }
  ljs_value two = NUMBER(2);
  CHECK(!ljs_call(s, "api.get", &two, 1, &out) && is_number(out, 42));
  CHECK(!ljs_call(s, "api.C.m", NULL, 0, &out) && out.type == LJS_OBJECT);
  // The host may reuse the path and the arguments while a getter on the path waits.
  char path[] = "lazy.item.join";
  ljs_value comma = STRING("+");
  CHECK(!eval(s, "var lazy = {get item() { return host() }}", NULL));
  CHECK(ljs_call(s, path, &comma, 1, &out) == LJS_HOST);
  memset(path, 'x', sizeof path);
  comma = (ljs_value){0};
  ljs_gc(s);
  ljs_value pair[] = {NUMBER(1), NUMBER(2)}, list = {.type = LJS_ARRAY, .data = (const char *)pair, .length = 2};
  CHECK(!ljs_resume(s, &list, &out) && is_text(out, "1+2"));
  CHECK(!eval(s, "const later = lexical + total; function twice(n) { return n * 2 } later", &out) && is_number(out, sum + 7));
  CHECK(!ljs_call(s, "twice", &two, 1, &out) && is_number(out, 4));
  CHECK(!eval(s, "later === lexical + total", &out) && out.type == LJS_BOOLEAN && out.number == 1);
  CHECK(!eval(s, "globalThis.x = [1, 'a', [null, undefined, true]]; x", &out) && out.type == LJS_ARRAY && out.length == 3);
  const ljs_value *items = (const void *)out.data;
  CHECK(is_number(items[0], 1) && is_text(items[1], "a") && items[2].type == LJS_ARRAY);
  items = (const void *)items[2].data;
  CHECK(items[0].type == LJS_NULL && items[1].type == LJS_UNDEFINED && items[2].type == LJS_BOOLEAN);
  ljs_free(s);
}

static void arguments(void) {
  ljs_value out;
  const ljs_value *v;
  ljs_script *s = start("function call(...a) { return host(...a) } var bytes = new Uint8Array([1, 2, 3, 4]);");
  CHECK(!ljs_host_args(s, &v) && !v && !ljs_host_realm(s));
  CHECK(ljs_resume(s, NULL, &out) == LJS_INVALID);
  CHECK(eval(s, "let rope = 'x'.repeat(300); rope += 'y'.repeat(300);"
    "host(undefined, null, true, false, -0.5, 'h\\u00e9\\0\\ud800', rope, bytes, bytes.buffer, new DataView(bytes.buffer, 1, 2),"
    "  new Float64Array(3), new SharedArrayBuffer(5), [1, 2.5, 'z', [bytes]], [1, , 2], {}, () => 1, Symbol(), 10n, NaN,"
    "  new Uint16Array(bytes.buffer, 2), Math.sin, new Date, new String('s'), [1, 2, 3], [], '')", &out) == LJS_HOST);
  CHECK(ljs_host_args(s, &v) == 26 && ljs_host_realm(s) == s);
  CHECK(v[0].type == LJS_UNDEFINED && v[1].type == LJS_NULL && v[2].type == LJS_BOOLEAN && v[2].number == 1);
  CHECK(v[3].type == LJS_BOOLEAN && v[3].number == 0 && is_number(v[4], -0.5));
  CHECK(is_text(v[5], "h\xc3\xa9\xc0\x80\xed\xa0\x80"));
  CHECK(v[6].type == LJS_STRING && v[6].length == 600 && v[6].data[299] == 'x' && v[6].data[300] == 'y');
  CHECK(v[7].type == LJS_BYTES && v[7].length == 4 && !memcmp(v[7].data, "\1\2\3\4", 4));
  CHECK(v[8].type == LJS_BYTES && v[8].length == 4 && v[8].data == v[7].data);
  CHECK(v[9].type == LJS_BYTES && v[9].length == 2 && v[9].data == v[7].data + 1);
  CHECK(v[10].type == LJS_BYTES && v[10].length == 24 && v[11].type == LJS_BYTES && v[11].length == 5);
  CHECK(v[12].type == LJS_ARRAY && v[12].length == 4);
  const ljs_value *items = (const void *)v[12].data;
  CHECK(is_number(items[0], 1) && is_number(items[1], 2.5) && is_text(items[2], "z") && items[3].type == LJS_ARRAY);
  CHECK(((const ljs_value *)items[3].data)->data == v[7].data);
  for (int i = 13; i < 18; i++) CHECK(v[i].type == LJS_OBJECT);
  CHECK(v[18].type == LJS_NUMBER && isnan(v[18].number) && v[19].type == LJS_BYTES && v[19].length == 2);
  for (int i = 20; i < 23; i++) CHECK(v[i].type == LJS_OBJECT);
  CHECK(v[23].type == LJS_ARRAY && is_number(((const ljs_value *)v[23].data)[2], 3));
  CHECK(v[24].type == LJS_ARRAY && !v[24].length && is_text(v[25], ""));
  memcpy((char *)v[7].data, "\11\10\7\6", 4);
  CHECK(!ljs_resume(s, NULL, &out) && out.type == LJS_UNDEFINED);
  CHECK(!eval(s, "bytes.join()", &out) && is_text(out, "9,8,7,6"));
  CHECK(eval(s, "var cycle = []; cycle.push(cycle, cycle); host(cycle)", &out) == LJS_HOST);
  CHECK(!ljs_resume(s, NULL, NULL));
  ljs_free(s);
}

// Pass VALUE as the result of host() and evaluate TEST with it as r.
static ljs_value result(ljs_script *s, ljs_value value, const char *test) {
  ljs_value out;
  char source[512];
  snprintf(source, sizeof source, "{ let r = host(); %s }", test);
  CHECK(eval(s, source, &out) == LJS_HOST);
  int status = ljs_resume(s, &value, &out);
  if (status) fprintf(stderr, "%s: %d %s\n", test, status, out.data);
  CHECK(!status);
  return out;
}

static void results(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(is_text(result(s, (ljs_value){0}, "typeof r"), "undefined"));
  CHECK(is_text(result(s, (ljs_value){.type = LJS_NULL}, "String(r)"), "null"));
  CHECK(is_text(result(s, (ljs_value){.type = LJS_BOOLEAN, .number = 1}, "String(r)"), "true"));
  CHECK(is_text(result(s, (ljs_value){.type = LJS_BOOLEAN}, "String(r)"), "false"));
  CHECK(is_number(result(s, NUMBER(1.5), "r * 2"), 3));
  CHECK(is_text(result(s, NUMBER(-NAN), "typeof r + r"), "numberNaN"));
  CHECK(is_text(result(s, STRING("caf\xc3\xa9 \xff \xf0\x9f\x98\x80"), "r + r.length"), "caf\xc3\xa9 \xef\xbf\xbd \xf0\x9f\x98\x80" "9"));
  CHECK(is_number(result(s, (ljs_value){.type = LJS_STRING, .data = "a\0b", .length = 3}, "r.charCodeAt(1) + r.length"), 3));
  CHECK(is_text(result(s, (ljs_value){.type = LJS_BYTES, .data = "\1\0\377", .length = 3},
    "r.constructor.name + r.join()"), "Uint8Array1,0,255"));
  CHECK(is_number(result(s, (ljs_value){.type = LJS_BYTES}, "r.length"), 0));
  CHECK(is_text(result(s, (ljs_value){.type = LJS_JSON, .data = "{\"a\":[1,{\"b\":null}],\"c\":\"\\u0041\"}", .length = 33},
    "JSON.stringify(r)"), "{\"a\":[1,{\"b\":null}],\"c\":\"A\"}"));
  ljs_value inner[] = {NUMBER(3), {.type = LJS_NULL}}, items[] = {NUMBER(1), STRING("two"),
    {.type = LJS_ARRAY, .data = (const char *)inner, .length = 2}, {.type = LJS_JSON, .data = "[4]", .length = 3}};
  CHECK(is_text(result(s, (ljs_value){.type = LJS_ARRAY, .data = (const char *)items, .length = 4},
    "Array.isArray(r) + JSON.stringify(r)"), "true[1,\"two\",[3,null],[4]]"));

  // An error can be caught, or leaves the realm usable.
  CHECK(eval(s, "try { host() } catch (e) { (e instanceof Error) + e.message }", &out) == LJS_HOST);
  ljs_value error = {.type = LJS_ERROR, .data = "no file", .length = 7};
  CHECK(!ljs_resume(s, &error, &out) && is_text(out, "trueno file"));
  CHECK(eval(s, "function f() { host() } f()", &out) == LJS_HOST);
  CHECK(ljs_resume(s, &error, &out) == LJS_THROWN && is_text(out, "Error: no file\n    at f (test:1:16)\n    at test:1:25"));
  CHECK(eval(s, "try { host() } catch (e) { e.name }", &out) == LJS_HOST);
  CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_JSON, .data = "{x", .length = 2}, &out) && is_text(out, "SyntaxError"));

  // A wrong value leaves the call waiting.
  CHECK(eval(s, "host()", &out) == LJS_HOST);
  CHECK(ljs_resume(s, &(ljs_value){.type = LJS_OBJECT}, &out) == LJS_INVALID);
  CHECK(ljs_resume(s, &(ljs_value){.type = 99}, &out) == LJS_INVALID);
  CHECK(ljs_poll(s, NULL) == LJS_INVALID);
  CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_NUMBER, .number = 5}, &out) && is_number(out, 5));

  // External memory, below and above the size of an inline buffer.
  for (size_t size = 64; size <= 4 << 20; size *= 65536) {
    unsigned char *memory = calloc(1, size);
    memory[3] = 7;
    CHECK(is_number(result(s, (ljs_value){.type = LJS_EXTERNAL, .data = (char *)memory, .length = size},
      "globalThis.view = new Uint8Array(r); view[4] = 9; r.byteLength + view[3]"), size + 7.0));
    CHECK(memory[4] == 9);
    memory[5] = 11;
    ljs_gc(s);
    CHECK(!eval(s, "view[5]", &out) && is_number(out, 11));
    CHECK(!eval(s, "var moved = view.buffer.transfer(); new Uint8Array(moved)[5] + view.length", &out) && is_number(out, 11));
    CHECK(!eval(s, "view = moved = undefined", NULL));
    ljs_gc(s);
    CHECK(memory[5] == 11);
    free(memory);
  }
  ljs_free(s);
}

static void references(void) {
  ljs_value out;
  const ljs_value *v;
  ljs_script *s = start("var ran = 0; function f(n) { return {n, get: k => n + k} }\n"
    "function strict() { 'use strict'; return String(this) }\n"
    "function register() { let id = {}; host(x => { ran += x; return host(x) }, id, [id]); return host(id) }");
  // The host keeps a callback that no script can reach.
  CHECK(ljs_call(s, "register", NULL, 0, &out) == LJS_HOST && ljs_host_args(s, &v) == 3 && v[0].type == LJS_OBJECT);
  ljs_ref callback = ljs_hold(s, v), id = ljs_hold(s, v + 1), same = ljs_hold(s, (const ljs_value *)v[2].data);
  CHECK(callback && id && same && callback != id && id != same);
  CHECK(!ljs_hold(s, v + 2) && !ljs_hold(s, &NUMBER(1)) && !ljs_hold(s, NULL));
  CHECK(ljs_host_args(s, &v) == 3 && v[2].type == LJS_ARRAY);
  CHECK(ljs_resume(s, NULL, &out) == LJS_HOST && !ljs_resume(s, &(ljs_value){.type = LJS_REF, .length = id}, &out));
  CHECK(out.type == LJS_OBJECT);
  CHECK(!eval(s, "for (let i = 0, a; i < 3e5; i++) a = {i, a: [i]}; var is = (a, b, c) => a === b && a !== c", NULL));
  ljs_gc(s);
  for (int i = 0; i < 1000; i++) {
    CHECK(ljs_call_ref(s, callback, &NUMBER(2), 1, &out) == LJS_HOST);
    CHECK(!ljs_resume(s, &NUMBER(i), &out) && is_number(out, i));
  }
  CHECK(!eval(s, "ran", &out) && is_number(out, 2000));
  ljs_value ids[] = {{.type = LJS_REF, .length = id}, {.type = LJS_REF, .length = same}, {.type = LJS_REF, .length = callback}};
  CHECK(!ljs_call(s, "is", ids, 3, &out) && out.type == LJS_BOOLEAN && out.number == 1);
  // An error in the callback, a value that is no function, and an old reference.
  CHECK(ljs_call_ref(s, id, NULL, 0, &out) == LJS_THROWN && !strncmp(out.data, "TypeError: not a function", 25));
  ljs_drop(s, same);
  ljs_drop(s, same);
  ljs_drop(s, 0);
  CHECK(ljs_call_ref(s, same, NULL, 0, &out) == LJS_INVALID && ljs_call(s, "is", ids, 3, &out) == LJS_INVALID);
  CHECK(!eval(s, "Math.max", &out) && out.type == LJS_OBJECT);
  ljs_ref max = ljs_hold(s, &out);
  CHECK((uint32_t)max == (uint32_t)same && max != same);
  ljs_value two[] = {NUMBER(3), NUMBER(8)};
  CHECK(!ljs_call_ref(s, max, two, 2, &out) && is_number(out, 8));
  CHECK(!eval(s, "strict", &out) && (max = ljs_hold(s, &out)) && !ljs_call_ref(s, max, NULL, 0, &out) && is_text(out, "undefined"));

  // Many references, dropped in another order, with objects made by hot code.
  enum { COUNT = 3000 };
  static ljs_ref refs[COUNT];
  for (int round = 0; round < 6; round++) {
    for (int i = round & 1; i < COUNT; i += 1 + (round > 0)) {
      ljs_drop(s, refs[i]);
      CHECK(!ljs_call(s, "f", &NUMBER(i), 1, &out) && (refs[i] = ljs_hold(s, &out)));
    }
    CHECK(!eval(s, "{ let a; for (let i = 0; i < 2e5; i++) a = f(i); }", NULL));
    if (round & 1) ljs_gc(s);
    CHECK(!eval(s, "var read = o => o.get(1)", NULL));
    for (int i = 0; i < COUNT; i++)
      CHECK(!ljs_call(s, "read", &(ljs_value){.type = LJS_REF, .length = refs[i]}, 1, &out) && is_number(out, i + 1));
  }
  // A dropped value can be collected.
  CHECK(!eval(s, "var weak; (() => { let o = {}; weak = new WeakRef(o); return o })()", &out));
  ljs_ref object = ljs_hold(s, &out);
  CHECK(object && !eval(s, "0", NULL));
  ljs_gc(s);
  CHECK(!eval(s, "typeof weak.deref()", &out) && is_text(out, "object") && !eval(s, "0", NULL));
  ljs_drop(s, object);
  CHECK(!eval(s, "0", NULL));
  ljs_gc(s);
  CHECK(!eval(s, "typeof weak.deref()", &out) && is_text(out, "undefined"));

  // A realm owns its references.
  ljs_script *page = ljs_new_realm(s, "");
  CHECK(!eval(page, "(() => { throw new TypeError('page') })", &out));
  ljs_ref thrower = ljs_hold(page, &out);
  CHECK(ljs_call_ref(page, thrower, NULL, 0, &out) == LJS_THROWN && !strncmp(out.data, "TypeError: page", 15));
  ljs_free(page);
  ljs_gc(s);
  ljs_free(s);
}

static void external(void) {
  static char memory[8][4096];
  ljs_value out;
  int seen[8] = {0};
  ljs_script *s = start("var views = []; function keep() { views.push(new Uint8Array(host())); return views.length }");
  for (int i = 0; i < 8; i++) {
    memory[i][7] = (char)i;
    CHECK(ljs_call(s, "keep", NULL, 0, &out) == LJS_HOST);
    CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_EXTERNAL, .data = memory[i], .length = 4096}, &out) && is_number(out, i + 1));
  }
  ljs_gc(s);
  CHECK(!ljs_released(s) && !eval(s, "views.map(v => v[7]).join('')", &out) && is_text(out, "01234567"));
  // Unreachable, detached, still in use through another view, and moved to another buffer.
  CHECK(!eval(s, "views[1] = 0; var copy = views[2].buffer.transfer(2048); var part = views[3].subarray(7); views[3] = 0; var moved = views[4].buffer.transfer(); views[4].length", &out) && is_number(out, 0));
  memory[4][8] = 9;
  CHECK(!eval(s, "new Uint8Array(moved)[8] + moved.byteLength", &out) && is_number(out, 4105));
  ljs_gc(s);
  for (char *p; (p = ljs_released(s));) seen[(p - memory[0]) / 4096]++;
  for (int i = 0; i < 8; i++) CHECK(seen[i] == (i == 1 || i == 2));
  CHECK(!eval(s, "part[0] + new Uint8Array(copy)[7]", &out) && is_number(out, 5));
  CHECK(!eval(s, "views = part = copy = moved = 0", NULL) && !eval(s, "0", NULL));
  ljs_gc(s);
  for (char *p; (p = ljs_released(s));) seen[(p - memory[0]) / 4096]++;
  for (int i = 0; i < 8; i++) CHECK(seen[i] == 1);

  // A realm gives its memory back when it is collected.
  ljs_script *page = ljs_new_realm(s, "");
  ljs_set_host(page, "host");
  CHECK(eval(page, "var view = new Uint8Array(host()); 0", &out) == LJS_HOST);
  CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_EXTERNAL, .data = memory[0], .length = 4096}, &out));
  ljs_free(page);
  ljs_gc(s);
  CHECK(ljs_released(s) == memory[0] && !ljs_released(s));
  // The engine collects on its own.
  size_t size = 16 << 20;
  int live = 0, most = 0;
  for (int i = 0; i < 40; i++) {
    CHECK(eval(s, "new Uint8Array(host())[0]", &out) == LJS_HOST);
    CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_EXTERNAL, .data = calloc(1, size), .length = size}, &out));
    if (++live > most) most = live;
    for (void *p; (p = ljs_released(s)); live--) free(p);
  }
  CHECK(most < 20);
  ljs_gc(s);
  for (void *p; (p = ljs_released(s)); live--) free(p);
  CHECK(live <= 1);
  ljs_free(s);
}

// The host can pass what an entry gave it to the next one, also in place.
// Arrays iterate with the prototypes of their own realm.
static void iteration(void) {
  ljs_value out;
  ljs_script *s;
  CHECK(!ljs_compile(&s, "var page = createRealm(), a = page.eval('var closed = 0; [1, 2]');"
    "function use(a) { let s = [...a].join(); for (const x of a) { s += ':' + x; break } const [y] = a; return s + ':' + y }", NULL));
  ljs_set_realm_host(s, "globalThis");
  CHECK(!ljs_start(s, NULL) && !eval(s, "use(a)", &out) && is_text(out, "1,2:1:1"));
  CHECK(!eval(s, "page.eval('Object.getPrototypeOf([][Symbol.iterator]()).return = () => { closed++; return {} }'); use(a)", &out));
  CHECK(is_text(out, "1,2:1:1") && !eval(s, "page.closed", &out) && is_number(out, 2));
  CHECK(!eval(s, "page.eval('Array.prototype[Symbol.iterator] = function* () { yield 7 }'); use(a)", &out));
  CHECK(is_text(out, "7:7:7") && !eval(s, "use([3, 4])", &out) && is_text(out, "3,4:3:3"));
  ljs_free(s);
}

// Threads mark large blocks too.
static void marks(void) {
  static const char source[] =
    "(function () {\n"
    "  let seed = 7\n"
    "  const rnd = n => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) % n\n"
    "  const sizes = [10, 120, 127, 128, 130, 500, 1015, 1016, 1017, 4000, 20000, 130000, 300000]\n"
    "  const make = (d, id) => {\n"
    "    const n = d ? sizes[rnd(d > 2 ? 6 : 9)] : 3\n"
    "    const a = new Array(n)\n"
    "    for (let i = 0; i < n; i++) a[i] = d && i % ((n >> 3) + 1) === 0 ? make(d - 1, id + i) : {id: id + i, s: 'v' + (id + i)}\n"
    "    return {id, n, a}\n"
    "  }\n"
    "  const sum = o => {\n"
    "    let count = 0\n"
    "    const stack = [o]\n"
    "    while (stack.length) {\n"
    "      const x = stack.pop()\n"
    "      if (x.a.length !== x.n) throw 'len'\n"
    "      for (let i = 0; i < x.n; i++) {\n"
    "        const y = x.a[i]\n"
    "        if (y.a) stack.push(y)\n"
    "        else {\n"
    "          if (y.id !== x.id + i || y.s !== 'v' + y.id) throw 'bad ' + x.id + ' ' + i\n"
    "          count++\n"
    "        }\n"
    "      }\n"
    "    }\n"
    "    return count\n"
    "  }\n"
    "  const roots = new Map(), weak = new WeakMap(), keys = [], counts = []\n"
    "  for (let r = 0; r < 60; r++) {\n"
    "    const o = make(3, r * 1000), k = {r}\n"
    "    keys[r % 12] = k\n"
    "    counts[r % 12] = sum(o)\n"
    "    weak.set(k, {big: o, m: new Map([[k, o]]), s: new Set(Array.from({length: 3000}, (_, i) => ({i})))})\n"
    "    if (r % 7 === 0) roots.set(r % 3, new Array(sizes[9 + rnd(4)]).fill(0).map((_, i) => ({i})))\n"
    "    for (let i = 0; i < 4e5; i++) ({i, q: [i]})\n"
    "    for (let j = 0; j < keys.length; j++) {\n"
    "      const v = weak.get(keys[j])\n"
    "      if (!v) throw 'lost'\n"
    "      if (j === r % 12 || r % 10 === 0) {\n"
    "        if (sum(v.big) !== counts[j]) throw 'count'\n"
    "        let i = 0\n"
    "        for (const e of v.s) if (e.i !== i++) throw 'set'\n"
    "      }\n"
    "    }\n"
    "    for (const b of roots.values()) for (let i = 0; i < b.length; i += 17) if (b[i].i !== i) throw 'root'\n"
    "  }\n"
    "  return 'ok'\n"
    "})()\n";
  ljs_value out;
  ljs_script *s = start("");
  ljs_script *page = ljs_new_realm(s, NULL);
  CHECK(page && !eval(page, source, &out) && is_text(out, "ok"));
  ljs_free(s);
}

// The caches of a realm and its machine code notice changes by any realm.
static void changes(void) {
  static const char source[] =
    "let failures = ''\n"
    // [name, script with hot() and the object o, change of o, result before, result after]
    "const tests = [\n"
    "  ['proto value', 'class A{m(){return 1}} class B extends A{} var b=new B; var hot=()=>b.m(); var o=A.prototype', o => { o.m = () => 2 }, 1, 2],\n"
    "  ['shadow', 'class A{m(){return 1}} class B extends A{} class C extends B{} var b=new C; var hot=()=>b.m(); var o=B.prototype', o => { o.m = () => 2 }, 1, 2],\n"
    "  ['shadow define', 'class A{get x(){return 1}} class B extends A{} class C extends B{} var b=new C; var hot=()=>b.x; var o=B.prototype', o => { Object.defineProperty(o, 'x', { get: () => 2 }) }, 1, 2],\n"
    "  ['absent then present', 'var p={q:1}; var b=Object.create(p); var hot=()=>b.zz; var o=p', o => { o.zz = 2 }, undefined, 2],\n"
    "  ['absent on Object.prototype', 'var b={a:1}; var hot=()=>b.zy; var o=Object.prototype', o => { o.zy = 2 }, undefined, 2],\n"
    "  ['delete', 'function F(){} F.prototype.k=1; F.prototype.l=3; var b=new F; var hot=()=>b.k; var o=F.prototype', o => { delete o.k }, 1, undefined],\n"
    "  ['global', 'var hot=()=>gname; globalThis.gname=1; var o=globalThis', o => { o.gname = 2 }, 1, 2],\n"
    "  ['global accessor', 'globalThis.gacc=1; var hot=()=>gacc; var o=globalThis', o => { Object.defineProperty(o, 'gacc', { get: () => 2 }) }, 1, 2],\n"
    "  ['builtin global', 'var hot=()=>Math.abs(-1); var o=globalThis', o => { o.Math = { abs: () => 2 } }, 1, 2],\n"
    "  ['builtin method', 'var hot=()=>\"abc\".indexOf(\"b\"); var o=String.prototype', o => { o.indexOf = () => 2 }, 1, 2],\n"
    "  ['builtin array method', 'var arr=[1,2]; var hot=()=>arr.indexOf(2); var o=Array.prototype', o => { o.indexOf = () => 2 }, 1, 2],\n"
    "  ['number proto', 'var n=5; var hot=()=>n.nn; var o=Number.prototype', o => { o.nn = 2 }, undefined, 2],\n"
    "  ['number proto from Object', 'var n=5; var hot=()=>n.nm; var o=Object.prototype', o => { o.nm = 2 }, undefined, 2],\n"
    "  ['constructor prototype', 'function G(){this.a=1} G.prototype.v=1; var hot=()=>new G().v; var o=G', o => { o.prototype = { v: 2 } }, 1, 2],\n"
    "  ['setter added', 'class A{} class B extends A{constructor(){super();this.w=1}} var hot=()=>new B().w; var o=B.prototype', o => { Object.defineProperty(o, 'w', { get: () => 2, set() {} }) }, 1, 2],\n"
    "  ['assigned setter', 'class A{} class B extends A{constructor(){super();}} var hot=()=>{var t=new B();t.w=1;return t.w}; var o=A.prototype', o => { Object.defineProperty(o, 'w', { get: () => 2, set() {} }) }, 1, 2],\n"
    "  ['setPrototypeOf', 'class A{m(){return 1}} class B extends A{} var b=new B; var hot=()=>b.m(); var o=B.prototype', o => { Object.setPrototypeOf(o, { m: () => 2 }) }, 1, 2],\n"
    "  ['iterator', 'var arr=[1]; var hot=()=>{for(const x of arr)return x}; var o=Array.prototype', o => { o[Symbol.iterator] = function* () { yield 2 } }, 1, 2],\n"
    "  ['spread', 'var arr=[1]; var hot=()=>[...arr][0]; var o=Array.prototype', o => { o[Symbol.iterator] = function* () { yield 2 } }, 1, 2],\n"
    "  ['iterator next', 'var arr=[1]; var hot=()=>{var [x]=arr;return x}; var o=Object.getPrototypeOf([][Symbol.iterator]())', o => { o.next = () => ({ value: 2, done: false }) }, 1, 2],\n"
    "  ['species', 'var arr=[1]; var hot=()=>arr.map(x=>x).length; var o=Array', o => { Object.defineProperty(o, Symbol.species, { value: function () { return { length: 2 } } }) }, 1, 2],\n"
    "  ['array constructor', 'var arr=[1]; var hot=()=>arr.slice().length; var o=Array.prototype', o => { o.constructor = { [Symbol.species]: function () { this.q = 1 } } }, 1, 1],\n"
    "  ['hole', 'var arr=[,1]; var hot=()=>arr[0]; var o=Array.prototype', o => { o[0] = 2 }, undefined, 2],\n"
    "  ['hole on Object', 'var arr=[,1]; var hot=()=>arr[0]; var o=Object.prototype', o => { o[0] = 2 }, undefined, 2],\n"
    "  ['past the end', 'var arr=[1]; var hot=()=>arr[3]; var o=Array.prototype', o => { o[3] = 2 }, undefined, 2],\n"
    "  ['string index', 'var s=\"a\"; var hot=()=>s[3]; var o=String.prototype', o => { o[3] = 2 }, undefined, 2],\n"
    "  ['string index on Object', 'var s=\"a\"; var hot=()=>s[4]; var o=Object.prototype', o => { o[4] = 2 }, undefined, 2],\n"
    "  ['arguments', 'function f(){return arguments[2]} var hot=()=>f(1); var o=Object.prototype', o => { o[2] = 2 }, undefined, 2],\n"
    "  ['store setter on index', 'var got=0; var hot=()=>{var a=[];a.length=1;a[0]=1;return a[0]}; var o=Array.prototype', o => { Object.defineProperty(o, 0, { get: () => 2, set() {} }) }, 1, 2],\n"
    "  ['push setter', 'var hot=()=>{var a=[];a.push(1);return a[0]}; var o=Array.prototype', o => { Object.defineProperty(o, 0, { get: () => 2, set() {} }) }, 1, 2],\n"
    "  ['proto of Array.prototype', 'var arr=[,1]; var hot=()=>arr[0]; var o=Array.prototype', o => { Object.setPrototypeOf(o, { 0: 2 }) }, undefined, 2],\n"
    "  ['regexp exec', 'var hot=()=>\"abc\".replace(/b/,\"1\")[1]; var o=RegExp.prototype', o => { o.exec = () => null }, '1', 'b'],\n"
    "  ['regexp flags', 'var hot=()=>\"abcb\".replace(/b/g,\"1\"); var o=RegExp.prototype', o => { Object.defineProperty(o, 'flags', { get: () => '' }) }, 'a1c1', 'a1cb'],\n"
    "  ['regexp exec deleted', 'RegExp.prototype.exec=RegExp.prototype.exec; var hot=()=>{try{return \"abc\".search(/b/)}catch(e){return 2}}; var o=RegExp.prototype', o => { delete o.exec }, 1, 1],\n"
    "  ['instanceof', 'class A{} var b=new A; var hot=()=>b instanceof A; var o=A', o => { Object.defineProperty(o, Symbol.hasInstance, { value: () => false }) }, true, false],\n"
    "  ['in', 'var b=Object.create({}); var hot=()=>\"yy\" in b; var o=Object.getPrototypeOf(b)', o => { o.yy = 1 }, false, true],\n"
    "  ['toString', 'class A{toString(){return \"1\"}} var b=new A; var hot=()=>`${b}`; var o=A.prototype', o => { o.toString = () => '2' }, '1', '2'],\n"
    "  ['valueOf', 'class A{valueOf(){return 1}} var b=new A; var hot=()=>b+0; var o=A.prototype', o => { o.valueOf = () => 2 }, 1, 2],\n"
    "  ['default text', 'var b={}; var hot=()=>\"\"+b; var o=Object.prototype', o => { o.toString = () => '2' }, '[object Object]', '2'],\n"
    "  ['toPrimitive', 'var b={}; var hot=()=>\"\"+b; var o=Object.prototype', o => { o[Symbol.toPrimitive] = () => '2' }, '[object Object]', '2'],\n"
    "  ['super', 'class A{m(){return 1}} class B extends A{m(){return super.m()}} var b=new B; var hot=()=>b.m(); var o=A.prototype', o => { o.m = () => 2 }, 1, 2],\n"
    "  ['super setter', 'var z=0; class A{set v(x){z=1}} class B extends A{s(){super.v=1;return z}} var b=new B; var hot=()=>{z=0;return b.s()}; var o=A.prototype', o => { Object.defineProperty(o, 'v', { set(x) { } }) }, 1, 0],\n"
    "  ['freeze', 'var b={a:0}; var hot=()=>{b.a=0;b.a=1;return b.a}; var o=b', o => { o.a = 0; Object.freeze(o) }, 1, 0],\n"
    "  ['numeric keys', 'var b={}; for(let i=0;i<9;i++)b[i]=1; var hot=()=>b[3]; var o=b', o => { delete o[3] }, 1, undefined],\n"
    "  ['array trim', 'var a=[]; a[4294967000]=1; a.x=1; var hot=()=>a[4294967000]; var o=a', o => { o.length = 0 }, 1, undefined],\n"
    "  ['collection method', 'var m=new Map([[1,1]]); var hot=()=>m.get(1); var o=Map.prototype', o => { o.get = () => 2 }, 1, 2],\n"
    "  ['private', 'class A{#p=1;g(){return this.#p}} var b=new A; var hot=()=>b.g(); var o=A.prototype', o => { o.g = () => 2 }, 1, 2],\n"
    "  ['field initializer', 'class A{p=1} var hot=()=>new A().p; var o=Object.prototype', o => { Object.defineProperty(o, 'p', { get: () => 2, set() {}, configurable: true }) }, 1, 1],\n"
    "]\n"
    "for (const [name, source, change, before, after] of tests) {\n"
    "  for (const from of ['self', 'main', 'sibling', 'child']) {\n"
    // The main realm keeps its own prototypes.
    "    if (from === 'child' && /var o=(Array|String|Object|Number|RegExp|Map|globalThis)/.test(source)) continue\n"
    "    const child = createRealm()\n"
    "    const owner = from === 'child' ? eval : code => child.eval(code)\n"
    "    const other = { self: owner, main: eval, sibling: code => createRealm().eval(code), child: code => child.eval(code) }[from]\n"
    "    const { hot, o } = owner(`(function () { ${source}; return { hot, o } })()`)\n"
    "    const repeat = owner('(function (hot, n) { let r; for (let i = 0; i < n; i++) r = hot(); return r })')\n"
    "    const check = (when, n, want) => {\n"
    "      const got = repeat(hot, n)\n"
    "      if (!Object.is(got, want)) failures += `${name}, changed by ${from}, ${when}: ${String(got)}\\n`\n"
    "    }\n"
    "    check('before', 20000, before)\n"
    "    other(`(${change})`)(o)\n"
    "    check('first', 1, after)\n"
    "    check('after', 20000, after)\n"
    "  }\n"
    "}\n"
    "failures\n";
  ljs_value out;
  ljs_script *s;
  CHECK(!ljs_compile(&s, "0", NULL));
  ljs_set_realm_host(s, "globalThis");
  CHECK(!ljs_start(s, NULL) && !eval(s, source, &out) && is_text(out, ""));
  ljs_free(s);
}

// Functions of a page with a large heap are compiled by their first call.
static void lazy(void) {
  ljs_value out;
  ljs_script *s = start("");
  ljs_script *page = ljs_new_realm(s, NULL);
  static const char fill[] = "globalThis.keep = Array.from({length: 300}, () => new Array(65536).fill(1.5)); 0";
  static const char source[] =
    "function derived() { class A {} class B extends A { constructor() { super(); this.f = () => this } }"
    "  const b = new B; return b.f() === b }"
    "function first(a) { 'use strict'; arguments[0] = 7; var b; return (() => b)() }"
    "String([derived(), first('b')])";
  CHECK(page && !ljs_eval(page, "fill", fill, sizeof fill - 1, &out));
  CHECK(!ljs_eval(page, "lazy", source, sizeof source - 1, &out) && is_text(out, "true,"));
  ljs_free(s);
}

// Copied initializers and parents read the context of the class, not the one of the constructor.
static void fused_contexts(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ class A {} class B extends A { #p = #q in this; constructor() { super(); #q in this; () => this } set #q(v) {} }"
    " for (let i = 0; i < 400; i++) new B }"
    "(k => { let bad = 0, n = 0; class A { constructor() { this.a = k; n++ } }"
    " class B extends A { p = k; q = () => k; constructor(a) { super(); this.f = () => a + k + n } }"
    " for (let i = 0; i < 400; i++) { const o = new B(i); if (o.a !== 3 || o.p !== 3 || o.q() !== 3 || o.f() !== 2 * i + 4) bad++ }"
    " return bad })(3)", &out) && is_number(out, 0));
  ljs_free(s);
}

// A script variable that the global object has as an accessor.
static void accessors(void) {
  ljs_script *s = start("let log = []; function define(name, own) { Object.defineProperty(globalThis, name, { get: () => 1,\n"
                        "  set: v => own ? Object.defineProperty(globalThis, name, { value: v, writable: true }) : log.push(v), configurable: true }) }\n"
                        "define('kept'); define('own', true); define('idle'); define('late')");
  ljs_value out;
  CHECK(!eval(s, "var kept = 2, own = 3, idle, late; function late() {} var read = () => [kept, own, idle, typeof late, log].join(); read()", &out) &&
        is_text(out, "1,3,1,function,2"));
  CHECK(!eval(s, "[kept, globalThis.kept, own, globalThis.own, read()].join()", &out) && is_text(out, "1,1,3,3,1,3,1,function,2"));
  ljs_free(s);
}

// Scripts with a skeleton run in place, from memory that nothing can write.
static void skeletons(void) {
  static const char source[] =
    "const k = 2; let list = ''\n"
    "class A { #p = 3; static make = () => new this; get p() { return this.#p }\n"
    "  constructor() { this.f = () => () => this.p + k } }\n"
    "class B extends A { constructor(...a) { super(...a); this.n = (() => new.target.name)() }\n"
    "  m() { return (() => super.p)() } }\n"
    "function outer(a, b = () => a, {c} = {c: 4}) {\n"
    "  function self(n) { return n ? self(n - 1) : /[)}]/.test('}') }\n"
    "  function* gen() { yield* [a, b(), c, arguments.length] }\n"
    "  list += [...gen(1)].join(); return self(3) }\n"
    "function bad() { return missing }\n"
    "function strings() { return 'a\\n' + `<${[1].map(v => `${v}`)}>` }\n"
    "function counter() { let n = 0; return { next: () => ++n, get n() { return n } } }\n"
    "const c = counter(); c.next(); c.next()\n"
    "let place; try { bad() } catch (e) { place = e.stack.split('\\n')[1].trim() }\n"
    "var all = [outer(1), list, A.make().f()(), new B().n, new B().m(), c.n, strings(), place, String(bad), outer.length]\n"
    "all.join('|')\n//# sourceURL=app.js";
  static const char result[] = "true|1,1,4,1|5|B|3|2|a\n<1>|at bad (app:10:25)|function bad() { return missing }|1";
  size_t length = 0, page = (size_t)getpagesize();
  CHECK(!ljs_skeleton("function f( {", 13, &length));
  CHECK(!ljs_skeleton("'\0'", 3, &length) && !ljs_skeleton("'\xff'", 3, &length));
  void *skeleton = ljs_skeleton(source, sizeof source - 1, &length);
  CHECK(skeleton && length < sizeof source && sizeof source < page && length < page);
#ifdef _WIN32
  char *map = malloc(2 * page);
  CHECK(map);
#else
  char *map = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  CHECK(map != MAP_FAILED);
#endif
  memcpy(map, source, sizeof source);
  memcpy(map + page, skeleton, length);
  free(skeleton);
#ifndef _WIN32
  CHECK(!mprotect(map, 2 * page, PROT_READ));
#endif
  ljs_code code = {"app", map, sizeof source - 1, map + page, length};
  ljs_script *s = start("function run() { return host() }");
  ljs_value out;
  for (int i = 0; i < 2; i++) {
    ljs_script *realm = ljs_new_realm(s, NULL);
    CHECK(realm && !ljs_eval_code(realm, &code, &out) && is_text(out, result));
    ljs_gc(s);
    CHECK(!eval(realm, "[outer(5), list, new B().m(), String(strings).length].join('|')", &out) &&
          is_text(out, "true|1,1,4,15,5,4,1|3|65"));
  }
  CHECK(ljs_eval_code(s, &(ljs_code){NULL, "", 0, NULL, 0}, &out) == LJS_OK);
  CHECK(ljs_eval_code(s, NULL, &out) == LJS_INVALID);
  // The skeleton of another text has no effect.
  static const char other[] = "function f() { return 1 } f()";
  code.source = other;
  code.length = sizeof other - 1;
  CHECK(!ljs_eval_code(s, &code, &out) && is_number(out, 1));
  code.source = map;
  code.length = sizeof source - 1;
  CHECK(ljs_call(s, "run", NULL, 0, &out) == LJS_HOST);
  CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_CODE, .data = (char *)&code}, &out) && is_text(out, result));
  ljs_free(s);
  // If this fails, the parser gives other skeletons: raise SKELETON_VERSION and update the sum.
  uint32_t sum = 0;
  for (size_t i = 24; i < length; i++) sum = sum * 31 + (unsigned char)map[page + i];
#ifdef __aarch64__
  uint32_t expected = 3580644887;
#else
  uint32_t expected = 1198411031;
#endif
  if (sum != expected) fprintf(stderr, "sum %u\n", sum);
  CHECK(sum == expected);
}

// The mark of one realm searches the large pool of another one in threads.
static void far_marks(void) {
  ljs_script *s;
  ljs_value out;
  CHECK(!ljs_compile(&s, "var page = createRealm(), take = page.eval(`var fill = Array.from({length: 2e6}, (_, i) => ({i})), far;"
    "(list => { far = list.map((v, i) => i % 2 ? {v} : new Map([[i, [v]]])) })`);"
    "take(Array.from({length: 5000}, (_, i) => ({i, s: ['x' + i]})));"
    "var check = page.eval(`() => far.filter((o, i) => { let v = i % 2 ? o.v : o.get(i)[0]; return v.i === i && v.s[0] === 'x' + i }).length + fill.length`);", NULL));
  ljs_set_realm_host(s, "globalThis");
  CHECK(!ljs_start(s, NULL));
  for (int i = 0; i < 3; i++) {
    ljs_gc(s);
    CHECK(!eval(s, "var other = Array.from({length: 2e5}, (_, i) => ({i: -i, s: [i]})); check()", &out) && is_number(out, 2005000));
  }
  ljs_free(s);
}

// Small and large cells share a pool, and both keep their contents.
static void long_runs(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ let keep = [], big = [], bad = 0; for (let i = 0; i < 6e5; i++) { keep[i % 2e5] = {i, s: [i]};"
    "if (i % 2000 === 0) { let b = new Array(1e5 + i % 7 * 3e4).fill(i); b.i = i; big[i / 2000 % 9] = b }"
    "if (i % 50000 === 0) for (let b of big) if (b && (b[0] !== b.i || b[b.length - 1] !== b.i)) bad++ }"
    "for (let o of keep) if (o.s[0] !== o.i) bad++; bad }", &out) && is_number(out, 0));
  ljs_free(s);
}

// Short texts do not push a long decoded one out of its list.
static void long_texts(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ let part = 'diff \\u00e9 ' + 'line \\u20ac of text\\n'.repeat(200), rest = part.repeat(60), bad = 0, n = 0;"
    "for (let at; (at = rest.indexOf('diff', 1)) > 0; n++) { let file = rest.slice(0, at); rest = rest.slice(at); if (file !== part || rest.charCodeAt(5) !== 233) bad++;"
    "for (let i = 0; i < 12; i++) { let t = file.slice(i * 200, i * 200 + 290) + i; if (t.length !== 290 + ('' + i).length || t[289] !== part[i * 200 + 289]) bad++ } } [n, bad].join() }", &out) && is_text(out, "59,0"));
  ljs_free(s);
}

static void collect(const char *text, int last, void *context) {
  strcat(strcat(context, text), last ? "\n" : " ");
}

// A cached method of a typed array sees new own properties and prototypes.
// Names that are numbers never reach the prototype.
static void typed_methods(void) {
  static char text[256];
  ljs_script *s;
  text[0] = 0;
  CHECK(!ljs_compile(&s, "let P = Uint8Array.prototype, u = new Uint8Array([1, 2, 3, 4]); P.NaN = P['1.5'] = P['-0'] = P.Name = 'p';"
    "let read = x => [x.NaN, x['1.5'], x['-0'], x.Name, x.at === P.at, x.length].join();"
    "let show = x => { let r; for (let i = 0; i < 500; i++) r = read(x); print(r) };"
    "show(u); u.Name = 'own'; show(u); show(new Uint8Array(2)); P.at = 1; show(new Uint8Array(1)); Object.setPrototypeOf(u, {}); show(u);"
    "let v = new Uint16Array([1, 2, 3, 4]), sum = 0; for (let i = 0; i < 500; i++) { let w = v.subarray(1, 4).subarray(-2); sum += w[1] + w.byteOffset + w.length } print(sum);"
    "let b = new ArrayBuffer(8, { maxByteLength: 8 }); try { new Uint8Array(b).subarray(1, { valueOf() { b.resize(2); return 8 } }) } catch (e) { print(e.name) }", NULL));
  ljs_set_print(s, collect, text);
  CHECK(!ljs_run(s, NULL));
  CHECK(!strcmp(text, ",,,p,true,4\n,,,own,true,4\n,,,p,true,2\n,,,p,true,1\n,,,own,false,\n5000\nRangeError\n"));
  ljs_free(s);
}

// Slices of long texts count units in blocks of bytes. Compare them with an array of the units.
static void unit_blocks(void) {
  static char text[256];
  ljs_script *s;
  text[0] = 0;
  CHECK(!ljs_compile(&s, "let seed = 7, bad = 0, rnd = n => (seed = Math.imul(seed, 1103515245) + 12345 & 0x7fffffff, (seed >> 8) % n);"
    "let pool = ['a', '\\n', '\\0', '\\xe9', '\\xff', '\\u07ff', '\\u0800', '\\uffff', '\\u{1f600}', '\\u{10ffff}', '\\ud800', '\\udc00'];"
    "for (let round = 0; round < 40; round++) { let ascii = [1, 2, 9, 40, 300][round % 5], length = [20, 90, 700, 5000][round % 4], parts = [], units = [];"
    "  while (units.length < length) { let c = rnd(ascii) ? 'q' : pool[rnd(pool.length - round % 2 * 2)]; parts.push(c); for (let i = 0; i < c.length; i++) units.push(c.charCodeAt(i)) }"
    "  let s = parts.join(''), n = s.length, check = (t, from, to) => { let ok = t.length == to - from; for (let i = from; ok && i < to; i++) ok = t.charCodeAt(i - from) == units[i]; if (!ok) bad++ };"
    "  for (let i = 0; i < 99; i++) { let from = i % 2 ? rnd(n) : i * n / 99 | 0, to = Math.min(n, from + rnd(i % 3 ? 60 : n)), t = s.slice(from, to); check(t, from, to);"
    "    if (t.length > 20) { let a = rnd(t.length), b = a + rnd(t.length - a); check(t.slice(a, b), from + a, from + b); check(t.substring(b), from + b, to) }"
    "    if (t.length > 4 && s.indexOf(t.slice(0, 5), from) != from) bad++ } } print(bad, seed)", NULL));
  ljs_set_print(s, collect, text);
  CHECK(!ljs_run(s, NULL));
  CHECK(!strncmp(text, "0 ", 2));
  ljs_free(s);
}

// Cut texts at each unit, also inside a pair, and compare the parts with an array of the units.
static void unit_cuts(void) {
  static char text[256];
  ljs_script *s;
  text[0] = 0;
  CHECK(!ljs_compile(&s, "let bad = [], of = String.fromCharCode, same = (name, i, a, b) => { if (a !== b && bad.length < 9) bad.push(name + i + ' ' + a.length) };"
    "let units = s => { let u = []; for (let i = 0; i < s.length; i++) u.push(s.charCodeAt(i)); return u };"
    "function test(s, u) { let n = u.length, part = (a, b) => of(...u.slice(a, b)); if (s.length !== n) bad.push('length');"
    "  for (let i = 0; i <= n; i++) { let head = part(0, i), tail = part(i, n);"
    "    same('slice', i, s.slice(0, i), head); same('slice-', i, s.slice(i), tail); same('substring', i, s.substring(i, 0), head); same('substr', i, s.substr(i), tail);"
    "    same('join', i, s.slice(0, i) + s.slice(i), s); same('concat', i, head.concat(tail), s); same('flat', i, [s.slice(0, i), s.slice(i)].join(''), s);"
    "    same('padStart', i, 'x'.padStart(i + 1, s), head + 'x'); same('padEnd', i, 'x'.padEnd(i + 1, s), 'x' + head); same('trim', i, (' ' + s.slice(i) + '\\n').trim(), tail.trim());"
    "    same('match', i, s.match(RegExp('^[^]{' + i + '}'))[0], head); same('capture', i, s.match(RegExp('^[^]{' + i + '}([^]*)$'))[1], tail); same('replace', i, s.replace(RegExp('^[^]{' + i + '}'), ''), tail);"
    "    if (i < n) { let c = of(u[i]); same('at', i, s.at(i), c); same('charAt', i, s.charAt(i), c); same('[]', i, s[i], c); same('split', i, s.split('')[i], c);"
    "      same('found', i, s.split(c).join(c), s); same('from', i, s.slice(s.indexOf(c, i)), tail); same('last', i, s.slice(0, s.lastIndexOf(c, i)), head); same('all', i, s.replaceAll(c, () => c), s) }"
    "    for (let j = i; j < Math.min(n, i + 40); j += 1 + (i & 3)) { let p = s.slice(i, j); same('part', i, p, part(i, j)); same('parts', i, p.slice(1), part(i + 1, Math.max(j, i + 1))) } }"
    "  same('iterator', 0, [...s].join(''), s); same('points', 0, String.fromCodePoint(...Array.from(s, c => c.codePointAt())), s) }"
    "let make = (...parts) => { let s = parts.join(''); test(s, units(s)) };"
    "for (let n = 0; n < 36; n++) { let a = 'abcdefghijklmnopqrstuvwxyz0123456789'.slice(0, n); make(a, '\\u{1f600} and some more text'); make(a, '\\u{1f600}\\u{1f601}', a) }"
    "for (let n = 0; n < 20; n++) { let a = '\\xe9'.repeat(n); make(a, '\\u{1f600}', a, '\\ud800', a, '\\udc00', a); make('\\u20ac', a, '\\udc00\\u{1f600}\\ud800') }"
    "make('\\u{1f600}'.repeat(80)); make('\\u{1f600}\\0a'.repeat(50)); print(bad.join() || 'ok')", NULL));
  ljs_set_print(s, collect, text);
  CHECK(!ljs_run(s, NULL));
  CHECK(!strcmp(text, "ok\n"));
  ljs_free(s);
}

// Objects that differ only in their symbols share the cache of an inherited
// getter, until one of them gets a string with that name.
static void shared_getters(void) {
  static char text[256];
  ljs_script *s;
  text[0] = 0;
  CHECK(!ljs_compile(&s, "let S = Symbol(), base = {}, proto = Object.create(base); Object.defineProperty(proto, 'near', { get() { return this[S] } });"
    "Object.defineProperty(base, 'far', { get() { return this[S] * 2 }, configurable: true });"
    "let list = Array.from({ length: 64 }, (_, i) => Object.defineProperty(Object.create(proto), S, { value: i }));"
    "let sum = () => { let a, b; for (let n = 0; n < 50; n++) { a = b = 0; for (let i = 0; i < 64; i++) { let o = list[i]; a += o.near; b += o.far } } print(a, b) }; sum();"
    "Object.defineProperty(list[1], 'near', { value: 1001 }); sum(); Object.defineProperty(list[2], 'far', { get() { return 2004 } }); sum();"
    "for (let i = 0; i < 9; i++) list[3][Symbol()] = i; Object.defineProperty(list[3], 'near', { value: 3003 }); sum();"
    "Object.defineProperty(proto, 'far', { value: 0 }); sum(); Object.setPrototypeOf(list[4], { near: 4004, far: 1 }); sum()", NULL));
  ljs_set_print(s, collect, text);
  CHECK(!ljs_run(s, NULL));
  CHECK(!strcmp(text, "2016 4032\n3016 4032\n3016 6032\n6016 6032\n6016 2004\n10016 2005\n"));
  ljs_free(s);
}

// The second arm of a conditional does not leave to a state of the first arm.
static void arm_exits(void) {
  static char text[256];
  ljs_script *s;
  text[0] = 0;
  CHECK(!ljs_compile(&s, "var g = 5; function f(p) { return g == 9 ? p + typeof 1 : (p + 1) + typeof g }"
    "function run(f, x, y) { let step = a => { try { return f(a) } catch {} }; for (let i = 0; i < 200; i++) step(x);"
    "print(step(y)); for (let i = 0; i < 300; i++) step(x) } run(() => f(false), 0); run(a => f(a), undefined, 1);", NULL));
  ljs_set_print(s, collect, text);
  CHECK(!ljs_run(s, NULL));
  CHECK(!strcmp(text, "1number\n2number\n"));
  ljs_free(s);
}

// Deep calls replace their frame only at a site in tail position, not inside a try.
static void tail_sites(void) {
  ljs_value out;
  ljs_script *s = start("'use strict'; function thrower() { throw new Error('x') } function tail(n) { return n ? tail(n - 1) : 0 }"
    "function f(n, g) { if (n < 0) return tail(3); try { return g() } catch (e) { return 'caught' } }"
    "function deep(n) { if (n === 0) return f(1, thrower); const r = deep(n - 1); return r }"
    "function all() { return [1, 5000, 9000, 9500].map(n => { try { return deep(n) } catch (e) { return e.name } }).join() }");
  CHECK(!eval(s, "all()", &out) && is_text(out, "caught,caught,caught,caught"));
  CHECK(!eval(s, "for (let i = 0; i < 3000; i++) f(1, thrower); all() + tail(1000000)", &out) && is_text(out, "caught,caught,caught,caught0"));
  ljs_free(s);
}

// A new parent of a class takes effect at once, also during a construction.
static void new_parents(void) {
  static const char *const places[] = {"A", "M", "L", "O"};
  static char source[2048];
  ljs_value out;
  for (int i = 0; i < 16; i++) {
    const char *place = places[i & 3];
#define AT(name) (strcmp(place, name) ? "" : "step(i);")
    snprintf(source, sizeof source, "let bump = 1; const at = 29997, kept = [];"
      "class A { constructor(i) { this.a = i; %s this.a2 = bump + i; this.a3 = 5 } }"
      "class B { constructor(i) { this.b = i; this.bb = 'BB'; this.bbb = 'BBB'; this.b4 = 4 } }"
      "class Mid extends A { constructor(%s) { super(%s); const i = %s; this.m = i; %s this.m2 = bump + i } }"
      "class Leaf extends Mid { constructor(i) { super(i); this.leaf = i; %s this.leaf2 = bump + i } }"
      "function step(i) { if (i === at) { Object.setPrototypeOf(%s, B); bump = 'x' } }"
      "(function() { for (let i = 0; i < 30000; i++) { %s const o = new Leaf(i); if (i > 29995) kept.push(o) } })();"
      "kept.map(o => Object.entries(o).join(':')).join(' ')",
      AT("A"), i & 8 ? "...a" : "j", i & 8 ? "...a" : "j", i & 8 ? "a[0]" : "j", AT("M"), AT("L"), i & 4 ? "Leaf" : "Mid", AT("O"));
#undef AT
    ljs_script *s = start("0");
    CHECK(!eval(s, source, &out));
    // The construction during the change has the old parents, unless it comes before super().
    int before = (i & 3) == 3, leaf = i & 4;
    char expected[1024], *p = expected;
    for (int n = 29996; n < 30000; n++) {
      int old = n < 29997 || (n == 29997 && !before), changed = n >= 29997;
      const char *bump = changed ? "x" : "";
      int at_a = n == 29997 && (i & 3) > 0 && !before, at_m = n == 29997 && (i & 3) > 1 && !before;
      if (p != expected) *p++ = ' ';
#define SUM(name, early) (changed && !(early) ? sprintf(p, ":" name ",%s%d", bump, n) : sprintf(p, ":" name ",%d", n + 1))
      if (old) {
        p += sprintf(p, "a,%d", n), p += SUM("a2", at_a), p += sprintf(p, ":a3,5");
      } else p += sprintf(p, "b,%d:bb,BB:bbb,BBB:b4,4", n);
      if (old || !leaf) p += sprintf(p, ":m,%d", n), p += SUM("m2", at_m);
      p += sprintf(p, ":leaf,%d", n), p += SUM("leaf2", 0);
#undef SUM
    }
    if (!is_text(out, expected)) printf("%d\n%s\n%s\n", i, (char *)out.data, expected);
    CHECK(is_text(out, expected));
    ljs_free(s);
  }
  // Nothing else changes for the optimized loop.
  ljs_script *s = start("class A { constructor(i) { this.a = i } } class B { constructor(i) { this.b = i } }"
    "class Mid extends A { constructor(...a) { super(...a); this.m = 1 } } class Leaf extends Mid { constructor(i) { super(i); this.leaf = i } }"
    "function step(i) { if (i === 29997) Object.setPrototypeOf(Mid, B) } const kept = [];"
    "for (let i = 0; i < 30000; i++) { step(i); const o = new Leaf(i); if (i > 29995) kept.push(o) }");
  CHECK(!eval(s, "kept.map(o => Object.keys(o).join('')).join()", &out) && is_text(out, "amleaf,bmleaf,bmleaf,bmleaf"));
  ljs_free(s);
}

// A callback that throws does not lose the other dead cells of its registry.
static void finalizers(void) {
  ljs_value out;
  ljs_script *s = start("var ran = 0, registry = new FinalizationRegistry(v => { ran++; throw v });"
    "(function() { for (let i = 0; i < 20; i++) registry.register({i}, i) })(); function burn(n) { return n ? burn(n - 1) + 1 : 0 } burn(500)");
  ljs_gc(s);
  CHECK(ljs_poll(s, NULL) == LJS_THROWN);
  for (int i = 0; i < 40 && ljs_poll(s, NULL); i++);
  CHECK(!eval(s, "ran", &out) && out.number >= 19);
  ljs_free(s);
}

// Each RangeError of a full pool leaves memory for its handler once the old data is dead.
#ifndef LJS_CHECK_HEAP  // This build collects too often for it.
static void full_pools(void) {
  ljs_value out;
  ljs_script *s = start("let keep = [], seen = [];"
    "function arrays() { const all = []; for (;;) all.push(new Array(1000).fill(1.5)) } function list() { let l = null; for (;;) l = {l, a: 1, b: 2} }"
    "for (const f of [arrays, list, list, arrays]) try { f() } catch (e) { for (let i = 0; i < 2000; i++) keep.push({i, e, a: [i, i, i]}); seen.push(e.name) }");
  CHECK(!eval(s, "seen + ' ' + keep.length", &out) && is_text(out, "RangeError,RangeError,RangeError,RangeError 8000"));
  ljs_free(s);
}

// Machine code that has no room for a cell enters the right handler with the right locals.
static void refills(void) {
  static const char source[] =
    "(function () {\n"
    "  let ballast = []\n"
    "  const fill = () => { try { for (;;) ballast.push(new Array(100000).fill(0)) } catch {} }\n"
    // Keep the call out of line so it saves its pc inside the try.
    "  const nothing = () => { try { return 0 } catch {} }\n"
    "  function Pair(last, n) { this.last = last; this.n = n }\n"
    "  const kinds = {\n"
    "    object(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; last = {last, n}; n++ } }\n"
    "      catch (e) { const x = last.n; last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last.n] },\n"
    "    array(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; last = [last, n]; n++ } }\n"
    "      catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last[1]] },\n"
    "    clone(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; const a = last; last = [1, 2, 3]; last[0] = a; last[1] = n; n++ } }\n"
    "      catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last[1]] },\n"
    "    closure(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; const p = last, q = n; last = k => k ? p : q; n++ } }\n"
    "      catch (e) { const x = last(0); last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last(0)] },\n"
    "    context(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; { let p = last, q = n, r = m; last = {f() { return p }, g: () => q + r - r} } n++ } }\n"
    "      catch (e) { const x = last.g(); last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last.g()] },\n"
    "    text(limit) { let n = 0, m = 0, last = null, t = 'a text that is long enough for a rope';\n"
    "      try { while (n < limit) { m = n * 3; last = {last, n, s: t + (n & 1 ? 'x' : 'y')}; n++ } }\n"
    "      catch (e) { const x = last.n; last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last.n] },\n"
    "    made(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; last = new Pair(last, n); last.a = new Array(); n++ } }\n"
    "      catch (e) { const x = last.n; if (last.last) last.last.last = null; last.last = last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last.n] },\n"
    // The last saved pc is inside the try, but the allocation is outside.
    "    behind(limit) {\n"
    "      const f = limit => {\n"
    "        let n = 0, last = null\n"
    "        while (n < limit) {\n"
    "          try { nothing() } catch { return ['wrong handler'] }\n"
    "          last = {last, n, s: 'a text that is long enough for a rope' + (n & 1 ? 'x' : 'y'), a: [n]}\n"
    "          const g = () => last; last.g = g; n++\n"
    "        }\n"
    "        return [0, n, (n - 1) * 3, last.n]\n"
    "      }\n"
    "      let r = 0\n"
    "      try { r = f(limit) } catch (e) { return [e.name, 1, 0, 0] }\n"
    "      return r\n"
    "    },\n"
    // The inner handler ends before the allocation.
    "    nested(limit) {\n"
    "      let n = 0, m = 0, last = null\n"
    "      try { while (n < limit) { try { nothing() } catch { return ['wrong handler'] } m = n * 3; last = [last, n]; n++ } }\n"
    "      catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] } finally { m = -1 }\n"
    "      return [0, n, (n - 1) * 3, last[1]]\n"
    "    },\n"
    "    pattern(limit) { let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; const r = /a/; r.last = last; r.n = n; last = r; n++ } }\n"
    "      catch (e) { const x = last.n; last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last.n] },\n"
    "    round(limit) { let n = 0, m = 0, last = null;\n"
    "      try { for (let i = 0; i < limit; i++) { m = i * 3; const p = last; last = k => k ? p : i; n = i + 1 } }\n"
    "      catch (e) { const x = last(0); last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last(0)] },\n"
    "    passed(limit) { function f() { return arguments } let n = 0, m = 0, last = null;\n"
    "      try { while (n < limit) { m = n * 3; last = f(last, n); n++ } }\n"
    "      catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] }\n"
    "      return [0, n, m, last[1]] }\n"
    "  }\n"
    // The array of the last pair can be the allocation that fails.
    "  const right = ([, n, m, last], name) => (last === n - 1 || name === 'made' && last === n) && (m === n * 3 || m === (n - 1) * 3)\n"
    "  for (const name in kinds) {\n"
    "    const run = kinds[name]\n"
    "    for (let i = 0; i < 60; i++) { const r = run(500); if (r[0] || !right(r, name)) return `${name}: ${r}` }\n"
    "    for (let i = 0; i < 2; i++) {\n"
    "      fill()\n"
    "      let r = run(1e9)\n"
    "      ballast = []\n"
    "      if (r[0] !== 'RangeError' || !(name === 'behind' || right(r, name))) return `${name}: ${r}`\n"
    "    }\n"
    "  }\n"
    "  return 'ok'\n"
    "})()\n";
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, source, &out) && is_text(out, "ok"));
  ljs_free(s);
}
#endif

static void large_numbers(void) {
  static const char *const cases[] = {
    "Number(1n << (1n << 26n)) === Infinity", "Number(-(1n << (1n << 25n))) === -Infinity", "+String(Number(1n << 1023n)) === 2 ** 1023",
    "Number((1n << 1024n) - (1n << 970n)) === Infinity", "Number((1n << 1024n) - (1n << 970n) - 1n) === Number.MAX_VALUE",
    "Number(2n ** 53n + 1n) === 2 ** 53", "Number(2n ** 53n + 3n) === 2 ** 53 + 4", "Number((2n ** 53n + 1n) * 2n ** 64n + 1n) === (2 ** 53 + 2) * 2 ** 64",
    "(1n << (1n << 26n)).toString(16).length === 2 ** 24 + 1", "(-(1n << (1n << 25n))).toString(32).length === (2 ** 25 / 5 | 0) + 2",
  };
  ljs_value out;
  ljs_script *s = start("0");
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
    if (eval(s, cases[i], &out) || !out.number) printf("%s\n", cases[i]);
    CHECK(out.type != LJS_STRING && out.number == 1);
  }
  ljs_free(s);
}

// Arms that meet in a loop of a handler write their values before the join.
static void handler_loops(void) {
  static char text[256];
  ljs_script *s;
  text[0] = 0;
  CHECK(!ljs_compile(&s, "let list = [1, 2, 1];"
    "function lexical() { let sum = 0; try { throw 1 } catch { for (const x of list) switch (0) { case 0: let b = x; case 1: b = b + 1; sum += b } } return sum }"
    "function arms() { let sum = 0; try { throw 1 } catch { for (const x of list) { let v; if (x === 1) v = 20; else v = 10; sum += v } } return sum }"
    "for (let f of [lexical, arms]) { let sum = 0; for (let i = 0; i < 5000; i++) sum += f(); print(sum) }", NULL));
  ljs_set_print(s, collect, text);
  CHECK(!ljs_run(s, NULL));
  CHECK(!strcmp(text, "35000\n250000\n"));
  ljs_free(s);
}

// Searches in text with some characters of several bytes give UTF-16 positions.
static void text_positions(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ let bad = 0; for (let size = 0; size < 40; size++) {"
    "let part = 'x'.repeat(size) + ['', '\\u00e9', '\\u20ac', '\\u{1f600}'][size & 3] + 'y'.repeat(size * 7 % 23) + '\\n', text = part.repeat(50), length = part.length;"
    "for (let i = 0, at = -1; i < 50; i++) if ((at = text.indexOf('\\n', at + 1)) !== length * (i + 1) - 1) bad++;"
    "for (let i = 50, at = text.length; i > 0; i--) if ((at = text.lastIndexOf('\\n', at - 1)) !== length * i - 1) bad++ } bad }", &out) && out.type == LJS_NUMBER && out.number == 0);
  ljs_free(s);
}

// Collections drop the dead views of a buffer. Detaching and resizing it reach all others.
static void many_views(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ let keep = [], all = [], ab = new ArrayBuffer(4096), root = new Uint8Array(ab), bad = 0;"
    "for (let i = 0; i < 1500000; i++) { let v = root.subarray(i & 1023, 2048); if (i % 1000 === 0) keep.push(v); if (i % 400000 === 0) keep.length >>= 1 }"
    "root[1500] = 77; for (let v of keep) if (v[1500 - v.byteOffset] !== 77) bad++;"
    "ab.transfer(); for (let v of keep) if (v.length) bad++; if (root.length) bad++;"
    "let r = new ArrayBuffer(100, { maxByteLength: 1000 });"
    "for (let i = 0; i < 500000; i++) { let v = new Uint8Array(r); if (i % 100 === 0) all.push(v) } r.resize(500);"
    "for (let v of all) if (v.length !== 500) bad++; [keep.length > 500, all.length, bad].join() }", &out) && is_text(out, "true,5000,0"));
  ljs_free(s);
}

// A view of a view takes the built-in constructor only while nothing selects another one.
static void view_species(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ let sp = Symbol.species, own = { configurable: true, get: () => Big }, T = Object.getPrototypeOf(Uint8Array), P = Uint8Array.prototype, r = [];"
    "class Big extends Uint8Array {} let u = new Uint8Array([1, 2, 3, 4]), now = () => u.subarray(1, 3).constructor.name + (u.subarray(1, 3) instanceof Big);"
    "let test = (on, off) => { r.push(now()); on(); r.push(now()); off(); r.push(now()) }, getter = Object.getOwnPropertyDescriptor(T, sp);"
    "test(() => Object.defineProperty(Uint8Array, sp, own), () => delete Uint8Array[sp]);"
    "test(() => Object.defineProperty(T, sp, own), () => Object.defineProperty(T, sp, getter));"
    "test(() => P.constructor = Big, () => P.constructor = Uint8Array);"
    "test(() => Object.defineProperty(u, 'constructor', { value: Big, configurable: true }), () => delete u.constructor);"
    "test(() => Object.setPrototypeOf(u, Big.prototype), () => Object.setPrototypeOf(u, P));"
    "test(() => Object.setPrototypeOf(Uint8Array, { get [sp]() { return Big } }), () => Object.setPrototypeOf(Uint8Array, T));"
    "r.push([...u.subarray(1, 3)].join('')); r.join() }", &out));
  char want[1024] = "";
  for (int i = 0; i < 6; i++) strcat(want, "Uint8Arrayfalse,Bigtrue,Uint8Arrayfalse,");
  strcat(want, "23");
  if (!is_text(out, want)) printf("%.*s\n", (int)out.length, (const char *)out.data);
  CHECK(is_text(out, want));
  ljs_free(s);
}

// Objects of many literals in runtime code can add fields.
static void literals(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "{ let n = 4000, code = '['; for (let i = 0; i < n; i++) code += `() => ({'data-${i % 700}': ${i}, b: {}, 'c': '${i}'}),`;"
    "let bad = 0; for (let round = 0; round < 3; round++) (0, eval)(code + ']').forEach((make, i) => { let o = make(), p = make(); o.b.x = i; o.more = round; o['late' + i % 9] = 1;"
    "let {b, ...rest} = {...o, 'aria-x': i}; if (o['data-' + i % 700] !== i || o.c !== '' + i || b.x !== i || p.b.x !== undefined || 'more' in p || rest.more !== round"
    "|| Object.keys(rest).join() !== `data-${i % 700},c,more,late${i % 9},aria-x`) bad++ }); bad }", &out) && is_number(out, 0));
  // A descriptor keeps its fields.
  CHECK(!eval(s, "{ let d = {value: 3, enumerable: true}, o = {}; for (let i = 0; i < 3; i++) Object.defineProperty(o, 'k' + i, d); d.get = undefined; let name;"
    "try { Object.defineProperty(o, 'x', d) } catch (e) { name = e.name } JSON.stringify([o, d.value, name]) }", &out) && is_text(out, "[{\"k0\":3,\"k1\":3,\"k2\":3},3,\"TypeError\"]"));
  ljs_free(s);
}

static void arrays(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "[[30], [1, 2, 3], [1.5], [1,, 2], ['a'], [], [NaN], [1, NaN]].map(a => +a.includes(NaN)).join('')", &out));
  CHECK(is_text(out, "00000011"));
  // The length of an array that was sparse before.
  CHECK(!eval(s, "var a = [], b = []; a[5000] = 1; a.length = 2; a[1] = 7; a.length = 1;"
    "b[9000] = 1; b.length = 3; b[2] = 5; b.pop(); a.length + '/' + b.length", &out) && is_text(out, "1/2"));
  ljs_free(s);
}

// The descriptor of revoke functions once lay over the state of the module loader.
static void revokers(void) {
  ljs_value out;
  ljs_script *s = start("var r = Proxy.revocable({a: 1}, {}), log = [r.proxy.a, typeof r.revoke, r.revoke.name + r.revoke.length];");
  CHECK(!eval(s, "try { JSON.parse('x') } catch (e) { log.push(e.name) } r.revoke(); try { r.proxy.a } catch (e) { log.push(e.name) } log.join()", &out));
  CHECK(is_text(out, "1,function,0,SyntaxError,TypeError"));
  ljs_free(s);
}

// Objects that convert to ropes.
static void ropes(void) {
  ljs_value out;
  ljs_script *s = start("var x = '1'.repeat(3000), long = {toString() { return x + x }}, bad = {toString() { return x + ',' + x }};");
  CHECK(!eval(s, "BigInt(long) === BigInt(x + x) && 1n < long && BigInt.asUintN(8, long) === BigInt.asUintN(8, x + x)", &out));
  CHECK(out.type == LJS_BOOLEAN && out.number == 1);
  CHECK(!eval(s, "try { BigInt(bad) } catch (e) { e.name }", &out) && is_text(out, "SyntaxError"));
  // The number 0 is not the open string, which has zero bits when there is none.
  CHECK(!eval(s, "function zero(n) { let s, t = 'T', u = ''; for (let i = 0; i < n; i++) { s = i % 5 - 2; s += i + 0.5 + `x${t.slice(i % 9, i % 9 + 4)}` + i;"
    "t += 'c' + i; u += String.fromCharCode(97 + i % 26); if (typeof u != 'string') u += '' } return u.length } [zero(3), zero(150), zero(150)].join()", &out)
    && is_text(out, "3,150,150"));
  ljs_free(s);
}

// Built-in functions as ordinary objects.
static void natives(void) {
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!eval(s, "[Math.imul, Math.pow, Math.atan2].every(f => {"
    "  try { f(1n, {valueOf() { throw new RangeError() }}) } catch (e) { return e instanceof TypeError }"
    "})", &out) && out.type == LJS_BOOLEAN && out.number);
  CHECK(!eval(s, "[Object.freeze(Math.max) === Math.max, Object.seal(parseInt) === parseInt, Object.isFrozen(Math.max),"
    "typeof Iterator.from(isNaN) === 'object', [].sort.call(Math.min) === Math.min, [].indexOf.call(Math.min, undefined) === -1,"
    "!(0 in [].slice.call(Math.min))].every(Boolean)", &out) && out.type == LJS_BOOLEAN && out.number == 1);
  CHECK(!eval(s, "Math.min.toString = () => 'key', ({key: 5})[Math.min] + Object.keys({[Math.min]: 1})[0]", &out) && is_text(out, "5key"));
  ljs_free(s);
}

// Array methods with a callback that no path returns from in optimized code.
static void callbacks(void) {
  ljs_value out;
  ljs_script *s = start(
    "function map(a) { return a.map(k => { var e = k.q.w; return String(k) + (e ? 'v' in e ? 1 : 2 : 3) }) }\n"
    "function each(a) { var n = 0; a.forEach(k => { if (typeof k == 'number') throw new RangeError(k); n++ }); return n }\n"
    "function filter(a) { return a.filter(k => { throw k }) }\n"
    "function reduce(a) { return a.reduce((p, k) => { return p + k.z.y }, 0) }");
  CHECK(!eval(s, "var n = 0, lists = [[{q: {w: null}}, {q: {w: {v: 1}}}], [1, 2], [], ['a']];"
    "for (var i = 0; i < 20000; i++) for (var f of [map, each, filter, reduce]) for (var a of lists)"
    "  try { n += String(f(a)).length } catch (e) { n += e.name ? e.name.length : 1 } n", &out));
  CHECK(is_number(out, 1900000));
  ljs_free(s);
}

// Exits of optimized loops after a store in an inlined method, and reads after an arm that did not run.
static void inlining(void) {
  ljs_value out;
  ljs_script *s = start(
    "class A { constructor() { this.x = 1; this.y = 30 }"
    "  get g() { return -5 < (0x7fffffff ^ this.y) ? -5 : (0x7fffffff ^ this.y) }"
    "  store(a) { this.y = {valueOf() { return 380 }}; let t = {p: 1, q: this.x + a}; this.x = (t.p + t.q) | 0; return 1 }"
    "  read() { let t = this.g; return (0.5 - this.y | 0) << 1 } }\n"
    "function stores(n) { const o = new A; let s = 0, z = 0; for (let i = 0; i < n; i++) { s = s + o.store(1); z = (z * 31 + 1) | 0; s = i } return o.x + ' ' + z }\n"
    "function reads(n) { const o = new A; let bad = 0; for (let i = 0; i < n; i++) if (o.read() !== -58) bad++; return bad }");
  CHECK(!eval(s, "stores(20000)", &out) && is_text(out, "40001 1543053824"));
  CHECK(!eval(s, "reads(20000)", &out) && is_number(out, 0));
  // Each constructor runs the one of its parent in place, after an effect in the arguments.
  CHECK(!eval(s, "function chain(argument) { return (0, eval)(`let q = {v: 0}, h = x => { q.v = x; return x };"
    "  class A { constructor(a) { this.a = a } } class B extends A { constructor(a, b) { super(${argument}); this.b = b } }"
    "  class C extends B { constructor(a, b) { super(${argument}, b); this.c = 1 } } class D extends C { constructor(a, b) { super(${argument}, b); this.d = 2 } }"
    "  function run(n) { let sum = 0; for (let i = 0; i < n; i++) { q.v = 0; const o = new D(i, 1); sum += o.a + o.b + o.c + o.d + q.v } return sum }"
    "  let all = []; for (let i = 0; i < 30; i++) all.push(run(3000)); [...new Set(all)].join()`) }"
    "[chain('q.v = a'), chain('h(a)'), chain('q.v += a'), chain('a')].join()", &out) && is_text(out, "9009000,9009000,36000000,4510500"));
  ljs_free(s);
}

// A call that needs more stack than is left throws in its caller.
static void overflows(void) {
  ljs_value out;
  ljs_script *s = start(
    "let caught = f => { try { f() } catch (e) { return e.name } return 'none' }, count = (...a) => a.length, first = function (a) { return a };\n"
    "let names = Array.from({length: 3000}, (_, i) => 'v' + i), big = new Array(240000).fill(1);\n"
    "let deep = Function('n', 'let ' + names.map((v, i) => v + ' = n + ' + i).join() + '; return n ? deep(n - 1) + v2999 - v2999 : ' + names.join('+')); globalThis.deep = deep;\n"
    "class A { constructor() { this.n = arguments.length } } class B extends A {}");
  for (int i = 0; i < 3; i++) {
    CHECK(!eval(s, "[caught(() => deep(1e6)), caught(() => first(...big, ...big, ...big)), caught(() => new B(...big, ...big, ...big)), caught(() => first.apply(null, big.concat(big, big)))].join()", &out));
    CHECK(is_text(out, "RangeError,RangeError,RangeError,RangeError"));
    // What fits depends on the CPU, but it either runs or throws.
    CHECK(!eval(s, "{ let bad = 0; for (let n = 1000; n < 500000; n += 9973) { let a = new Array(n).fill(n), r = 'none', e = caught(() => { r = first(...a) }); if (e === 'none' ? r !== n : e !== 'RangeError') bad++ } bad }", &out) && is_number(out, 0));
  }
  ljs_free(s);
}

// A helper returns early in one arm of a condition while another arm is open.
static void conditions(void) {
  ljs_value out;
  ljs_script *s = start(
    "const count = (() => {\n"
    "  const object = v => (typeof v === 'object' && v !== null) || typeof v === 'function';\n"
    "  const small = v => (v === 1 && v !== null) || v === 2, test = v => object(v) && small ? 1 : 0, other = v => small(v) ? 1 : 0;\n"
    "  return n => { let a = 0, b = 0; for (let i = 0; i < n; i++) { a += test({}) + test(test) - test(1); b += other(1) + other(2) - other(3) } return a + ' ' + b }\n"
    "})()");
  CHECK(!eval(s, "count(20000)", &out) && is_text(out, "40000 40000"));
  ljs_free(s);
}

static void echoes(void) {
  ljs_value out, *more;
  const ljs_value *args;
  ljs_script *s = start(
    "function many() { return host('a' + total(), 2, 3, 4, 5, 6, 7, 8, 9, 10) }\n"
    "function list() { return host(['a' + total(), ['b'], 3]).join('|') }\n"
    "function total() { return [1, 2, 3].reduce((a, b) => a + b) } function make() { return ['x' + total(), [1, 2]] }\n"
    "function join(a) { return a.join('|') } function rope(n) { return 'r'.repeat(n) + total() } function size(t) { return t.length }");
  CHECK(ljs_call(s, "many", NULL, 0, &out) == LJS_HOST && ljs_host_args(s, &args) == 10);
  CHECK(!ljs_resume(s, args, &out) && is_text(out, "a6"));
  CHECK(ljs_call(s, "list", NULL, 0, &out) == LJS_HOST && ljs_host_args(s, &args) == 1);
  CHECK(!ljs_resume(s, args, &out) && is_text(out, "a6|b|3"));
  CHECK(!ljs_call(s, "make", NULL, 0, &out) && !ljs_call(s, "join", &out, 1, &out) && is_text(out, "x6|1,2"));
  for (int i = 0; i < 200; i++) {
    CHECK(!ljs_call(s, "rope", &NUMBER(300000), 1, &out) && !ljs_call(s, "size", &out, 1, &out) && is_number(out, 300001));
  }
  // The later external values come back if one before them fails.
  static char memory[3][64];
  ljs_value inner[] = {{.type = LJS_EXTERNAL, .data = memory[1], .length = 64}, {.type = LJS_JSON, .data = "{", .length = 1}};
  ljs_value values[] = {
    {.type = LJS_EXTERNAL, .data = memory[0], .length = 64}, {.type = LJS_ARRAY, .data = (char *)inner, .length = 2},
    {.type = LJS_EXTERNAL, .data = memory[2], .length = 64}};
  CHECK(ljs_call(s, "size", values, 3, &out) == LJS_THROWN);
  CHECK(ljs_released(s) == memory[2] && !ljs_released(s));
  ljs_gc(s);
  int seen = 0;
  for (char *m; (m = ljs_released(s)); ) seen |= 1 << (m - memory[0]) / 64;
  CHECK(seen == 3);
  CHECK(ljs_call(s, "many", NULL, 0, &out) == LJS_HOST);
  more = &(ljs_value){.type = LJS_ARRAY, .data = (char *)values, .length = 3};
  CHECK(ljs_resume(s, more, &out) == LJS_THROWN && ljs_released(s) == memory[2]);
  ljs_free(s);
}

static void nesting(void) {
  ljs_value out;
  const ljs_value *v, *w;
  ljs_script *s = start(
    "var log = []; function outer(a) { let r = host('outer', a); log.push('outer ' + r); return a + r }\n"
    "function inner(a) { let r = host('inner', a); log.push('inner ' + r); Promise.resolve().then(() => log.push('job')); return a * r }\n"
    "function fail() { host('fail'); throw new TypeError('bad') }\n"
    "function deep(n) { return n ? host(n) + 1 : 0 }");
  ljs_value a = NUMBER(5);
  CHECK(ljs_call(s, "outer", &a, 1, &out) == LJS_HOST);
  CHECK(ljs_host_args(s, &v) == 2 && is_text(v[0], "outer"));
  CHECK(ljs_call(s, "inner", &a, 1, &out) == LJS_HOST);
  CHECK(ljs_host_args(s, &w) == 2 && is_text(w[0], "inner"));
  CHECK(ljs_call(s, "fail", NULL, 0, &out) == LJS_HOST);
  CHECK(ljs_resume(s, NULL, &out) == LJS_THROWN && is_text(out, "TypeError: bad\n    at fail (<anonymous>:3:39)\n"
    "    at inner (<anonymous>:2:29)\n    at outer (<anonymous>:1:43)"));
  CHECK(ljs_host_args(s, &w) == 2 && is_text(w[0], "inner"));
  CHECK(eval(s, "nothing()", &out) == LJS_THROWN);
  CHECK(!ljs_resume(s, &NUMBER(3), &out) && is_number(out, 15));
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "inner 3"));
  CHECK(ljs_host_args(s, &w) == 2 && w == v && is_text(w[0], "outer"));
  CHECK(!ljs_resume(s, &NUMBER(2), &out) && is_number(out, 7));
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "inner 3,outer 2,job"));

  // Each level suspends, up to the limit of the stack.
  int depth = 0, status;
  ljs_value n = NUMBER(1);
  while ((status = ljs_call(s, "deep", &n, 1, &out)) == LJS_HOST) depth++;
  CHECK(depth > 1000 && (status == LJS_THROWN || status == LJS_LIMIT));
  for (int i = 0; i < depth; i++) CHECK(!ljs_resume(s, &NUMBER(i), &out) && is_number(out, i + 1));
  CHECK(ljs_resume(s, NULL, &out) == LJS_INVALID);
  CHECK(!eval(s, "1 + 1", &out) && is_number(out, 2));
  // A checkpoint inside a host call: its microtasks can make host calls and throw.
  CHECK(eval(s, "log = []; Promise.resolve(4).then(x => log.push(host('job', x))).then(() => log.push('last'));"
    "queueMicrotask(() => { throw new Error('job') }); host('drain'); log.push('after'); log.join()", &out) == LJS_HOST);
  CHECK(ljs_drain(s, &out) == LJS_HOST && ljs_host_args(s, &w) == 2 && is_text(w[0], "job"));
  CHECK(ljs_resume(s, &NUMBER(6), &out) == LJS_THROWN && !strncmp(out.data, "Error: job", 10));
  CHECK(ljs_host_args(s, &w) == 1 && is_text(w[0], "drain"));
  CHECK(!ljs_resume(s, NULL, &out) && is_text(out, "6,last,after") && !ljs_drain(s, &out));
  // Free a script while calls wait, with arrays and many arguments.
  CHECK(ljs_call(s, "outer", &a, 1, &out) == LJS_HOST && eval(s, "host([1, [2, 'three']], [4])", &out) == LJS_HOST);
  CHECK(eval(s, "host(...Array(20).fill([5]))", &out) == LJS_HOST && ljs_host_args(s, &w) == 20);
  ljs_free(s);
}

// What a callback saw, and what it does for the first argument of each call.
struct answers {
  ljs_script *root;
  int calls, nested, status;
  ljs_value last;
  char text[64];
};

static int answer_call(ljs_script *s, const ljs_value *args, size_t count, ljs_value *result, void *context) {
  struct answers *a = context;
  const ljs_value *same;
  a->calls++;
  CHECK(ljs_host_args(a->root, &same) == count && same == args && ljs_host_realm(a->root) == s);
  CHECK(ljs_resume(a->root, NULL, NULL) == LJS_INVALID && ljs_continue(a->root, 0, NULL) == LJS_INVALID);
  if (!count) return LJS_OK;
  if (args[0].type != LJS_STRING) {
    *result = args[0];
    return LJS_OK;
  }
  int kind = args[0].data[0];
  if (kind == 'e') {  // enter
    CHECK(!ljs_call(s, "twice", args + 1, 1, result));
    ljs_gc(a->root);
    CHECK(!ljs_call(s, "twice", result, 1, &a->last) && ljs_host_args(a->root, &same) == count && same == args);
    a->nested++;
  } else if (kind == 'd') {  // deep
    a->status = ljs_call(s, "deep", args + 1, 1, result);
    if (a->status) *result = NUMBER(0);
  } else if (kind == 't') *result = (ljs_value){.type = LJS_ERROR, .data = "no", .length = 2};
  else if (kind == 'b') *result = (ljs_value){.type = LJS_OBJECT};  // bad
  else if (kind == 'l') return LJS_HOST;  // later
  else if (kind == 's') *result = (ljs_value){.type = LJS_SCRIPT, .data = "host(6) * 7", .length = 11};
  else if (kind == 'i') ljs_interrupt(a->root);
  else if (kind == 'f') {  // free the realm that calls
    ljs_free(s);
    for (int i = 0; i < 3; i++) ljs_gc(a->root);
    *result = NUMBER(4);
  }
  else if (kind == 'w') {  // a nested entry waits
    CHECK(eval(s, "host('later') + 1", result) == LJS_HOST && ljs_host_args(a->root, &same) == 1 && is_text(same[0], "later"));
    CHECK(!ljs_resume(a->root, &NUMBER(4), result) && is_number(*result, 5));
  } else if (kind == 'p') {  // a nested entry pauses
    CHECK(eval(s, "(function stop(q) { debugger; return q + 1 })(20)", result) == LJS_PAUSED);
    CHECK(ljs_pause_reason(a->root) == LJS_PAUSE_STATEMENT);
    CHECK(!ljs_frame_eval(a->root, 0, "q + 1", 5, &a->last) && is_number(a->last, 21));
    CHECK(!ljs_continue(a->root, LJS_STEP_NONE, result) && is_number(*result, 21));
    CHECK(ljs_host_args(a->root, &same) == count && same == args);
  } else *result = args[count - 1];
  return LJS_OK;
}

static void host_calls(void) {
  ljs_value out, other;
  struct answers a = {0};
  ljs_set_debug(1);
  for (int debug = 1; debug >= 0; debug--) {
    ljs_script *s = a.root = start(
      "function twice(x) { return typeof x === 'number' ? x * 2 : x + x }\n"
      "function deep(n) { return n ? host('deep', n - 1) + 1 : 0 }\n"
      "function tried(...a) { try { return host(...a) } catch (e) { return String(e) } }");
    ljs_set_debug(0);
    a.calls = 0;
    CHECK(ljs_set_host_call(NULL, answer_call, &a) == LJS_INVALID && !ljs_set_host_call(s, answer_call, &a));
    CHECK(!eval(s, "let sum = 0; for (let i = 0; i < 20000; i++) sum += host(i); sum", &out) && is_number(out, 199990000) && a.calls == 20000);
    CHECK(!eval(s, "[host(), host(null), host(true)].join()", &out) && is_text(out, ",,true"));
    CHECK(!eval(s, "host('x', 'a\\u00e9')", &out) && is_text(out, "a\xc3\xa9"));
    // The result is one of the arguments, in memory that ends with the call.
    CHECK(!eval(s, "for (let i = 0; i < 300; i++) host([i, ['b']]); host(['a', ['b' + sum], 3]).join('|')", &out) && is_text(out, "a|b199990000|3"));
    CHECK(!eval(s, "host('x', 1, 2, 3, 4, 5, 6, 7, 8, [9]).length", &out) && is_number(out, 1));
    // Entries and collections inside the callback.
    CHECK(!eval(s, "let all = 0; for (let i = 0; i < 20; i++) { const o = {i, t: ['k' + i]}; all += host('enter', i) + o.i; if (o.t[0] !== 'k' + i) throw 1 } all", &out));
    CHECK(is_number(out, 570) && a.nested == 20 && is_number(a.last, 76));
    CHECK(!eval(s, "host('enter', 'ab')", &out) && is_text(out, "abab"));
    a.nested = 0;
    CHECK(!eval(s, "deep(100)", &out) && is_number(out, 100));
    CHECK(!eval(s, "host('deep', 1e6); 1", &out) && a.status == 0);
    // Errors
    CHECK(!eval(s, "tried('throw')", &out) && is_text(out, "Error: no"));
    CHECK(!eval(s, "tried('bad')", &out) && is_text(out, "TypeError: The host gave an invalid value"));
    CHECK(eval(s, "host('throw')", &out) == LJS_THROWN && !strncmp(out.data, "Error: no\n", 10));
    CHECK(!eval(s, "host('script')", &out) && is_number(out, 42));
    // An answer that comes later, at the top and in a nested entry
    CHECK(eval(s, "host('later', 5) + host(1)", &out) == LJS_HOST && !eval(s, "host(3)", &other) && is_number(other, 3));
    CHECK(!ljs_resume(s, &NUMBER(8), &out) && is_number(out, 9));
    CHECK(!eval(s, "host('wait') + host(1)", &out) && is_number(out, 6));
    if (debug) CHECK(!eval(s, "host('pause') + host(1)", &out) && is_number(out, 22));
    if (debug) CHECK(eval(s, "host(2); debugger; host(3)", &out) == LJS_PAUSED && !ljs_continue(s, LJS_STEP_NONE, &out) && is_number(out, 3));
    // A profile walks the frames of the script around a callback.
    size_t length;
    CHECK(!ljs_profile_start(s, 100) && !eval(s, "for (let i = 0; i < 2000; i++) deep(20)", &out));
    char *profile = ljs_profile_stop(s, &length);
    CHECK(profile && strstr(profile, "\"deep\""));
    free(profile);
    // An interrupt stops the script when the callback returns.
    CHECK(eval(s, "var after = 0; try { host('interrupt') } finally { after = 1 }", &out) == LJS_INTERRUPTED && out.type == LJS_UNDEFINED);
    CHECK(!eval(s, "after", &out) && is_number(out, 0));
    CHECK(eval(s, "Promise.resolve().then(() => host('interrupt')); 1", &out) == LJS_INTERRUPTED && !eval(s, "host(1)", &out));
    // Other realms, and microtasks
    ljs_script *realm = ljs_new_realm(s, "");
    CHECK(realm);
    ljs_set_host(realm, "host");
    CHECK(!eval(realm, "var got = 0; Promise.resolve(3).then(v => { got = host(v) }); host(2)", &out) && is_number(out, 2));
    CHECK(!eval(realm, "got", &out) && is_number(out, 3));
    CHECK(!eval(realm, "host('free') + got", &out) && is_number(out, 7));
    ljs_gc(s);
    // Without the callback, the call waits again.
    CHECK(!ljs_set_host_call(s, NULL, NULL) && eval(s, "host(1)", &out) == LJS_HOST && !ljs_resume(s, &NUMBER(2), &out) && is_number(out, 2));
    ljs_free(s);
  }
}

static void errors(void) {
  ljs_value out;
  ljs_script *s = start("var ok = 1; function f() { return missing }");
  CHECK(ljs_call(s, "f", NULL, 0, &out) == LJS_THROWN && !strncmp(out.data, "ReferenceError", 14));
  CHECK(ljs_call(s, "a.b", NULL, 0, &out) == LJS_THROWN && !strncmp(out.data, "TypeError: a.b is not a function", 32));
  CHECK(eval(s, "let = = 1", &out) == LJS_THROWN && !strncmp(out.data, "SyntaxError", 11));
  CHECK(eval(s, "throw 'text'", &out) == LJS_THROWN && is_text(out, "text"));
  CHECK(eval(s, "throw Symbol('q')", &out) == LJS_THROWN && is_text(out, "Symbol(q)"));
  CHECK(eval(s, "throw { toString() { throw 1 } }", &out) == LJS_THROWN && is_text(out, "uncaught exception"));
  CHECK(eval(s, "(function r() { r() })()", &out) == LJS_THROWN && !strncmp(out.data, "RangeError", 10));
  CHECK(eval(s, "queueMicrotask(() => { throw new Error('job') }); queueMicrotask(() => { ok++ }); 5", &out) == LJS_THROWN);
  CHECK(!strncmp(out.data, "Error: job", 10));
  CHECK(!eval(s, "ok", &out) && is_number(out, 2));
  ljs_free(s);

  // The main script can throw too.
  CHECK(!ljs_compile(&s, "var before = 3; throw new Error('main')", NULL));
  CHECK(ljs_start(s, &out) == LJS_THROWN && !strncmp(out.data, "Error: main", 11));
  CHECK(!eval(s, "before", &out) && is_number(out, 3));
  ljs_free(s);

  // Without ljs_start, the old rules apply.
  CHECK(!ljs_compile(&s, "typeof host", NULL));
  ljs_set_host(s, "host");
  const char *text;
  CHECK(!ljs_run(s, &text) && !strcmp(text, "undefined"));
  CHECK(!ljs_run(s, &text) && !strcmp(text, "undefined"));
  ljs_free(s);
}

static const ljs_module *nothing(const char *from, const char *name, void *context) {
  (void)from, (void)name, (void)context;
  return NULL;
}

// The frames of errors are the same in all tiers, and as in V8.
static void stacks(void) {
  ljs_value out;
  // Places behind many others in one function.
  size_t lines = 200000, used = 0;
  char *many = malloc(lines * 5 + 100);
  used += sprintf(many, "function f(o) {\n");
  for (size_t i = 0; i < lines; i++, used += 5) memcpy(many + used, "o.a;\n", 5);
  strcpy(many + used, "try { null.x } catch (e) { return e.stack.match(/:\\d+/)[0] }\n}\nf({a: 1})");
  ljs_script *far = start("0");
  CHECK(!eval(far, many, &out));
  CHECK(is_text(out, ":200002"));
  ljs_free(far);
  free(many);
  ljs_script *s = start(
    "let on = false, r\n"
    "const trace = e => __ljsStack(e).map(f => f[0] + ':' + f[2] + ':' + f[3]).join(' ')\n"
    "function fail(x) { if (on) r = new Error('é'); return x }\n"
    "const outer = x => middle(x) + 1, middle = x => fail(x) + 1\n"
    "class P { constructor(x) { this.x = x; this.y = fail(x) } }\n"
    "class C extends P { f = fail(1); constructor(x) { super(x); this.z = 1 } m(x) { return fail(x) } static s(x) { return this.prototype.m(x) } }\n"
    "class D extends P { }\n"
    "function* items(x) { yield fail(x) }\n"
    "const cases = {\n"
    "  inline: () => outer(1), base: () => new P(1), derived: () => new C(1).z, implied: () => new D(1).y,\n"
    "  method: () => C.s(1) + 1, map: () => [1, 2].map(x => fail(x)).length, generator: () => items(1).next().value,\n"
    "  thrown: () => { try { if (on) null.x; return 1 } catch (e) { r = e; return 2 } }, call: () => { try { if (on) r.x.y(); return 1 } catch (e) { r = e; return 2 } },\n"
    "  sort: () => [2, 1].sort((a, b) => fail(a) - b).length, reach: () => '😀é' && fail(1), closure: () => (() => { let k = 1; return () => fail(k) })()()\n"
    "}\n"
    "function all(count) {\n"
    "  let out = ''\n"
    "  for (const name in cases) {\n"
    "    const f = cases[name]\n"
    "    on = false\n"
    "    for (let i = 0; i < count; i++) f()\n"
    "    on = true\n"
    "    r = 0\n"
    "    f()\n"
    "    out += trace(r).replace(/ all:.*/, '\\n')\n"
    "  }\n"
    "  return out\n"
    "}\n");
  static const char frames[] =
    "fail:3:32 middle:4:49 outer:4:20 inline:10:17\n"
    "fail:3:32 P:5:49 base:10:39\n"
    "fail:3:32 <instance_members_initializer>:6:25 C:6:51 derived:10:64\n"
    "fail:3:32 P:5:49 D:7:1 implied:10:91\n"
    "fail:3:32 m:6:88 s:6:134 method:11:19\n"
    "fail:3:32 :11:56 map:11:47\n"
    "fail:3:32 items:8:28 generator:11:99\n"
    "thrown:12:38\n"
    "call:12:117\n"
    "fail:3:32 :13:37 sort:13:22\n"
    "fail:3:32 reach:13:80\n"
    "fail:3:32 :13:137 closure:13:149\n";

  CHECK(!eval(s, "all(0)", &out) && is_text(out, frames));
  CHECK(!eval(s, "all(3000)", &out) && is_text(out, frames));
  CHECK(!eval(s, "all(100000)", &out) && is_text(out, frames));

  // The text, its limit and the errors of the engine
  CHECK(!eval(s, "function f() { return new RangeError('m') }\nf().stack", &out) && is_text(out, "RangeError: m\n    at f (test:1:23)\n    at test:2:1"));
  // A lone CR ends a line, and columns count UTF-16 units.
  CHECK(!eval(s, "0\r/* \xc3\xa9\xf0\x9f\x98\x80 */ f().stack", &out) && is_text(out, "RangeError: m\n    at f (test:1:23)\n    at test:2:11"));
  CHECK(!eval(s, "Error.stackTraceLimit = 1; f().stack.split('\\n').length", &out) && is_number(out, 2));
  CHECK(!eval(s, "Error.stackTraceLimit = 0; const none = f().stack; Error.stackTraceLimit = 10; none", &out) && is_text(out, "RangeError: m"));
  CHECK(!eval(s, "eval('f()').stack", &out) && is_text(out, "RangeError: m\n    at f (test:1:23)\n    at eval (<anonymous>:1:1)\n    at test:1:1"));
  CHECK(!eval(s, "class E extends Error { } class F extends E { constructor() { super() } }\nnew F().stack.replace(/^.*\\n/, '')", &out) && is_text(out, "    at test:2:1"));
  CHECK(!eval(s, "async function g() { await 0; r = new Error }\ng(); 0", &out) && !eval(s, "JSON.stringify(__ljsStack(r))", &out) && is_text(out, "[[\"g\",\"test\",1,35,2]]"));
  CHECK(!eval(s, "JSON.stringify([__ljsStack(undefined, 1), eval('__ljsStack()')[0]])", &out) && is_text(out, "[[[\"\",\"test\",1,17,4]],[\"eval\",\"<anonymous>\",1,1,12]]"));
  CHECK(!eval(s, "JSON.stringify(eval('(function g() { return __ljsStack(undefined, 1) })()\\n//# sourceURL=a b.js\\n'))", &out) && is_text(out, "[[\"g\",\"a b.js\",1,24,0]]"));
  // Tables of places of all lengths
  CHECK(!eval(s, "var wrong = 0; for (let i = 0; i < 99; i++) { const code = 'r=1;'.repeat(i % 9) + `q='${'x'.repeat(i)}';__ljsStack()`; wrong += eval(code)[0][3] !== code.length - 11 } wrong", &out) && out.number == 0);
  CHECK(!eval(s, "function h() { return __ljsStack(undefined, 9, f2) } function f2() { return h() } JSON.stringify(f2())", &out) && is_text(out, "[[\"\",\"test\",1,98,4]]"));
  CHECK(!eval(s, "'' + [__ljsStack({}), __ljsStack(1), Object.hasOwn(f(), 'stack'), 'stack' in Error.prototype]", &out) && is_text(out, ",,false,true"));

  // The text names the source expression, and a syntax error has its own place.
  static const char *const subjects[][2] = {
    {"const u = undefined, o = {a: {b: 1}, f: () => o}; o.a . b (1)", "o.a.b is not a function"}, {"o.f(')', 1).x()", "o.f(...).x is not a function"},
    {"(o.a)['b']()", "o.a.b is not a function"}, {"new o.a.b(1)", "o.a.b is not a constructor"}, {"o.a.x.y()", "Cannot read properties of undefined (reading 'y')"},
    {"for (const x of o.a);", "o.a is not iterable"}, {"{ const [x] = o.f() }", "o.f is not a function or its return value is not iterable"},
    {"{ late; let late }", "Cannot access 'late' before initialization"}, {"{ late += 1; let late }", "Cannot access 'late' before initialization"}, {"class S { m() { super.zz() } } new S().m()", "(intermediate value).zz is not a function"},
    {"function hot(f) { return f.g(1) }\nfor (let i = 0; i < 100000; i++) hot({g: () => i}); hot({})", "f.g is not a function"},
  };
  for (size_t i = 0; i < sizeof subjects / sizeof *subjects; i++) {
    char text[256];
    snprintf(text, sizeof text, "Error: %s\n    at ", subjects[i][1]);
    CHECK(eval(s, subjects[i][0], &out) == LJS_THROWN && strstr(out.data, text));
  }
  CHECK(eval(s, "let one = 'é';\nlet  one", &out) == LJS_THROWN && is_text(out, "SyntaxError: Identifier 'one' has already been declared\n    at test:2:6"));
  CHECK(!eval(s, "try { eval('\\n+') } catch (e) { JSON.stringify(__ljsStack(e)) }", &out) && is_text(out, "[[\"\",\"<anonymous>\",2,2,20],[\"\",\"test\",1,7,4]]"));
  ljs_script *bad;
  CHECK(ljs_compile(&bad, "1;\nlet a, a", NULL) == LJS_INVALID && strstr(ljs_compile_error(), "declared\n    at <anonymous>:2:8"));
  CHECK(ljs_compile_module(&bad, &(ljs_module){"app:main", "import 'x'", 0}, NULL, nothing, NULL, NULL) == LJS_RESOLUTION && !strcmp(ljs_compile_error(), "SyntaxError: Cannot load the module 'x'"));

  // Own stacks are for each realm.
  ljs_script *page = ljs_new_realm(s, NULL);
  ljs_set_host(page, "host");
  CHECK(!eval(page, "var log = 0; __ljsStack((e, frames) => (log++, e.stack + e.message + frames.map(f => f.join())))", &out) && out.type == LJS_UNDEFINED);
  CHECK(!eval(page, "var e = new Error('a'); Object.getOwnPropertyNames(e) + ' ' + log + ' ' + e.stack + ' ' + e.stack + ' ' + log", &out) && is_text(out, "stack,message 0 undefineda,test,1,9,4 undefineda,test,1,9,4 1"));
  CHECK(!eval(page, "e = new Error('b'); JSON.stringify(Object.getOwnPropertyDescriptor(e, 'stack'))", &out) && is_text(out, "{\"value\":\"undefinedb,test,1,5,4\",\"writable\":true,\"enumerable\":false,\"configurable\":true}"));
  CHECK(!eval(page, "e = new Error; e.stack = 'S'; [e.stack, Object.keys(e).length, delete e.stack, e.stack, 'stack' in Error.prototype]+''", &out) && is_text(out, "S,0,true,,false"));
  CHECK(!eval(page, "e = Object.setPrototypeOf(new Error, null); const child = Object.create(e); child.stack = 1; [e.stack, child.stack]+''", &out) && is_text(out, "NaN,test,1,27,4,1"));
  CHECK(!eval(page, "e = Object.freeze(new Error); try { (() => { 'use strict'; e.stack = 1 })() } catch (x) { [x instanceof TypeError, Object.isFrozen(e), typeof e.stack]+'' }", &out) && is_text(out, "true,true,string"));
  CHECK(!eval(page, "__ljsStack(null); new DOMException('m', 'AbortError').stack", &out) && is_text(out, "AbortError: m\n    at test:1:19"));
  CHECK(!eval(s, "Object.hasOwn(new Error, 'stack')", &out) && !out.number);
  ljs_free(s);
}

static void events(void) {
  ljs_value out;
  const char *text;
  ljs_script *s = start(
    "var log = []; setTimeout(a => { log.push(a); Promise.resolve().then(() => log.push('then')) }, 30, 'timer');\n"
    "Promise.resolve().then(() => log.push('job'));\n"
    "globalThis.__ljsUnhandledRejection = (reason, promise) => { log.push('reject ' + reason + (promise instanceof Promise)) };");
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "job"));
  int polls = 0;
  while (ljs_poll(s, &text) == LJS_PENDING) polls++, usleep(200);
  CHECK(polls && !eval(s, "log.join()", &out) && is_text(out, "job,timer,then"));
  CHECK(ljs_poll(s, NULL) == LJS_OK);
  CHECK(!eval(s, "log = []; Promise.reject(1); let p = Promise.reject(2); p.catch(() => {}); (async () => { throw 3 })(); 0", &out));
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "reject 1true,reject 3true"));
  // A host call and an error from a timer.
  CHECK(!eval(s, "log = []; setTimeout(() => { log.push(host('t')) }, 0); setTimeout(() => { throw new Error('late') }, 0);"
    "setTimeout(() => log.push('last'), 2); 0", &out));
  int status, hosts = 0, thrown = 0;
  while ((status = ljs_poll(s, &text)) != LJS_OK) {
    if (status == LJS_HOST) {
      hosts++;
      CHECK(ljs_poll(s, NULL) == LJS_INVALID);
      status = ljs_resume(s, &NUMBER(8), &out);
      CHECK(status == LJS_OK || status == LJS_PENDING);
    } else if (status == LJS_THROWN) {
      thrown++;
      CHECK(!strncmp(text, "Error: late", 11));
    } else CHECK(status == LJS_PENDING);
  }
  CHECK(hosts == 1 && thrown == 1 && !eval(s, "log.join()", &out) && is_text(out, "8,last"));
  CHECK(!eval(s, "log = []; let t = setInterval(() => { if (log.push(1) == 3) clearInterval(t) }, 1); 0", NULL));
  CHECK(!ljs_run(s, NULL) && !eval(s, "log.length", &out) && is_number(out, 3));
  ljs_free(s);
}

static uint64_t requests[2];

static void operation(ljs_script *s, uint64_t id, const char *name, const char *argument, void *context) {
  CHECK(context == requests && !strcmp(name, "read") && !strcmp(argument, "x"));
  // The engine runs, so it takes no entry.
  CHECK(ljs_call(s, "f", NULL, 0, NULL) == LJS_INVALID);
  requests[requests[0] != 0] = id;
}

static void operations(void) {
  ljs_script *s;
  ljs_value out;
  CHECK(!ljs_compile(&s, "var log = []; op('read', 'x').then(v => log.push(v)); op('read', 'x').catch(e => log.push(e.message))", NULL));
  ljs_set_async_op(s, operation, requests);
  CHECK(!ljs_start(s, NULL) && ljs_poll(s, NULL) == LJS_PENDING);
  CHECK(!ljs_resolve(s, requests[0], "data", 4) && !ljs_reject(s, requests[1], "gone"));
  CHECK(ljs_poll(s, NULL) == LJS_PENDING && ljs_poll(s, NULL) == LJS_OK);
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "data,gone"));
  ljs_free(s);
}

static const ljs_module *load(const char *from, const char *name, void *context) {
  static const ljs_module modules[] = {
    {"a", "export let a = 1; export function up() { return ++a }", 0},
    {"b", "import { up } from 'a'; export default up() + 40; await 0", 0},
    {"c", "syntax error", 0},
    {"cycle", "import 'member'; import 'broken'", 0},
    {"member", "import 'cycle'; await new Promise(r => globalThis.go = r); throw new Error('member')", 0},
    {"broken", "throw new Error('broken')", 0},
  };
  (void)from;
  CHECK(context == load);
  for (size_t i = 0; i < sizeof modules / sizeof *modules; i++) if (!strcmp(name, modules[i].name)) return modules + i;
  return NULL;
}

// Module N imports module N + 1, and the last one fails later.
#define CHAIN 200000
static const ljs_module *chain(const char *from, const char *name, void *context) {
  static ljs_module module;
  static char texts[CHAIN + 1][32];
  int i = atoi(name);
  snprintf(texts[i], 8, "%d", i);
  snprintf(texts[i] + 8, 24, i < CHAIN ? "import '%d'" : "await 0; throw 'end'", i + 1);
  module = (ljs_module){texts[i], texts[i] + 8, 0};
  (void)from;
  (void)context;
  return &module;
}

static void modules(void) {
  ljs_script *s;
  ljs_value out;
  ljs_module main = {"main", "import { a, up } from 'a'; globalThis.log = ['v' + a]; globalThis.up = () => (up(), a);\n"
    "globalThis.later = async n => { try { log.push((await import(n)).default) } catch (e) { log.push(e.name) } }; host(1)", 0};
  CHECK(!ljs_compile_module(&s, &main, NULL, load, load, NULL));
  ljs_set_host(s, "host");
  CHECK(ljs_start(s, &out) == LJS_HOST && !ljs_resume(s, NULL, &out));
  CHECK(!ljs_call(s, "up", NULL, 0, &out) && is_number(out, 2));
  ljs_value b = STRING("b"), c = STRING("c"), d = STRING("d");
  CHECK(!ljs_call(s, "later", &b, 1, &out) && !ljs_call(s, "later", &b, 1, &out));
  CHECK(!ljs_call(s, "later", &c, 1, &out) && !ljs_call(s, "later", &d, 1, &out) && !ljs_poll(s, NULL));
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "v1,43,43,SyntaxError,TypeError"));
  CHECK(!eval(s, "import('b').then(m => log.push(m.default)); 0", &out));
  CHECK(!eval(s, "log.length", &out) && is_number(out, 6));
  ljs_free(s);

  // A member that waits has the error of its cycle, not its own later one.
  main.source = "globalThis.log = []; globalThis.get = n => import(n).catch(e => { log.push(e.message) }); get('cycle')";
  CHECK(!ljs_compile_module(&s, &main, NULL, load, load, NULL));
  CHECK(!ljs_start(s, NULL) && !eval(s, "get('member'); 0", &out) && !eval(s, "go(); 0", &out) && !eval(s, "get('member'); 0", &out));
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "broken,broken,broken"));
  ljs_free(s);

  // Top-level await waits for a timer, then for a call.
  main.source = "await new Promise(r => setTimeout(r, 1)); await new Promise(r => globalThis.go = r); globalThis.done = 1";
  CHECK(!ljs_compile_module(&s, &main, NULL, load, load, NULL));
  CHECK(ljs_start(s, &out) == LJS_PENDING);
  while (!eval(s, "typeof go", &out) && !strcmp(out.data, "undefined")) CHECK(ljs_poll(s, NULL) == LJS_PENDING);
  CHECK(ljs_poll(s, NULL) == LJS_PENDING && !ljs_call(s, "go", NULL, 0, &out) && ljs_poll(s, NULL) == LJS_OK);
  CHECK(!eval(s, "done", &out) && is_number(out, 1));
  ljs_free(s);

  main.source = "await 0; throw new Error('top')";
  CHECK(!ljs_compile_module(&s, &main, NULL, load, load, NULL));
  CHECK(ljs_start(s, &out) == LJS_THROWN && !strncmp(out.data, "Error: top", 10));
  CHECK(!eval(s, "1", &out) && ljs_poll(s, NULL) == LJS_OK);
  ljs_free(s);

  main.source = "globalThis.ends = 0; for (let i = 200000; i; i--) import(String(i)).catch(e => { if (e === 'end') ends++ })";
  CHECK(!ljs_compile_module(&s, &main, NULL, chain, NULL, NULL));
  CHECK(!ljs_start(s, &out) && !ljs_poll(s, NULL) && !eval(s, "ends", &out) && is_number(out, 200000));
  ljs_free(s);
}

static const ljs_module *load_link(const char *from, const char *name, void *context) {
  static const ljs_module importer = {"importer", "import {x} from 'empty'", 0}, empty = {"empty", "", 0};
  (void)from, (void)context;
  return strcmp(name, "empty") ? &importer : &empty;
}

// The texts of errors are those of V8.
static void messages(void) {
  static const struct { const char *source, *message; } cases[] = {
    {"undefined.foo", "TypeError: Cannot read properties of undefined (reading 'foo')"},
    {"null[Symbol.iterator] = 1", "TypeError: Cannot set properties of null (setting 'Symbol(Symbol.iterator)')"},
    {"missing", "ReferenceError: missing is not defined"},
    {"const c = 1; c = 2", "TypeError: Assignment to constant variable."},
    {"[1].map(2)", "TypeError: number 2 is not a function"},
    {"new Map([1])", "TypeError: Iterator value 1 is not an entry object"},
    {"Map.prototype.get.call({})", "TypeError: Method Map.prototype.get called on incompatible receiver #<Object>"},
    {"class A { #x; static f(o) { return o.#x } } A.f({})",
      "TypeError: Cannot read private member #x from an object whose class did not declare it"},
    {"class B {} B()", "TypeError: Class constructor B cannot be invoked without 'new'"},
    {"new class extends Object { constructor() {} }",
      "ReferenceError: Must call super constructor in derived class before accessing 'this' or returning from derived constructor"},
    {"(function f() { f() })()", "RangeError: Maximum call stack size exceeded"},
    {"[].length = -1", "RangeError: Invalid array length"},
    {"1n + 1", "TypeError: Cannot mix BigInt and other types, use explicit conversions"},
    {"`${Symbol()}`", "TypeError: Cannot convert a Symbol value to a string"},
    {"'use strict'; Object.freeze({x: 1}).x = 2", "TypeError: Cannot assign to read only property 'x' of object '#<Object>'"},
    {"'use strict'; delete Object.freeze({x: 1}).x", "TypeError: Cannot delete property 'x' of #<Object>"},
    {"Object.defineProperty(Object.freeze({}), 'x', {})", "TypeError: Cannot define property x, object is not extensible"},
    {"'use strict'; new Proxy({}, {set() {}}).x = 1", "TypeError: 'set' on proxy: trap returned falsish for property 'x'"},
    {"'x' in 'y'", "TypeError: Cannot use 'in' operator to search for 'x' in y"},
    {"JSON.parse('{a}')", "SyntaxError: Expected property name or '}' in JSON at position 1 (line 1 column 2)"},
    {"JSON.parse('[1')", "SyntaxError: Expected ',' or ']' after array element in JSON at position 2 (line 1 column 3)"},
    {"JSON.parse('[\"\\u{1f603}\",\\r\\n 01]')", "SyntaxError: Unexpected number in JSON at position 10 (line 2 column 3)"},
    {"JSON.parse('{\"x\":0,}')", "SyntaxError: Expected double-quoted property name in JSON at position 7 (line 1 column 8)"},
    {"JSON.parse('['.repeat(1026) + 'x')", "SyntaxError: Unexpected token 'x', ...\"[[[[[[[[[[x\" is not valid JSON"},
    {"JSON.parse('a')", "SyntaxError: Unexpected token 'a', \"a\" is not valid JSON"},
    {"JSON.parse('\"a\\0b\"')", "SyntaxError: Bad control character in string literal in JSON at position 2 (line 1 column 3)"},
    {"JSON.parse('\\x01')", "SyntaxError: Unexpected token '\1', \"\1\" is not valid JSON"},
    {"JSON.parse('\"\\\\')", "SyntaxError: Unexpected end of JSON input"},
    {"JSON.rawJSON('1 ')", "SyntaxError: Invalid value for JSON.rawJSON"},
    {"JSON.rawJSON('')", "SyntaxError: Invalid value for JSON.rawJSON"},
    {"JSON.rawJSON(' 1')", "SyntaxError: Unexpected token ' ', \" 1\" is not valid JSON"},
    {"new RegExp('(')", "SyntaxError: Invalid regular expression: /(/: Unterminated group"},
    // Getters and toString of the values do not run.
    {"var ran = 0; try { [1].map({get name() { ran = 1 }, toString() { ran = 1 }}) } catch { } if (ran) throw 1; null.x",
      "TypeError: Cannot read properties of null (reading 'x')"},
    // Syntax errors
    {"let = = 1", "SyntaxError: Unexpected token '='"},
    {"f(", "SyntaxError: Unexpected end of input"},
    {"f(1 2)", "SyntaxError: missing ) after argument list"},
    {"a b", "SyntaxError: Unexpected identifier 'b'"},
    {"let twice; let twice", "SyntaxError: Identifier 'twice' has already been declared"},
    {"const none", "SyntaxError: Missing initializer in const declaration"},
    {"1 = 2", "SyntaxError: Invalid left-hand side in assignment"},
    {"'use strict'; let public", "SyntaxError: Unexpected strict mode reserved word"},
    {"break far", "SyntaxError: Undefined label 'far'"},
    {"class C { m() { this.#no } }", "SyntaxError: Private field '#no' must be declared in an enclosing class"},
    {"import a from 'a'", "SyntaxError: Cannot use import statement outside a module"},
    {"() => { await 1 }", "SyntaxError: await is only valid in async functions and the top level bodies of modules"},
  };
  ljs_value out;
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
    ljs_script *s = start("0");
    size_t length = strlen(cases[i].message);
    CHECK(eval(s, cases[i].source, &out) == LJS_THROWN);
    int same = !strncmp(out.data, cases[i].message, length) && (!out.data[length] || out.data[length] == '\n');
    if (!same) printf("%s: %s\n", cases[i].source, out.data);
    CHECK(same);
    ljs_free(s);
  }
  // An import without a binding, found while the graph links.
  ljs_script *s;
  ljs_module main = {"main", "globalThis.later = n => import(n).catch(e => { globalThis.text = e.message }); 0", 0};
  CHECK(!ljs_compile_module(&s, &main, NULL, load_link, NULL, NULL) && !ljs_start(s, NULL));
  CHECK(!ljs_call(s, "later", &STRING("importer"), 1, NULL) && !ljs_poll(s, NULL));
  CHECK(!eval(s, "text", &out) && is_text(out, "The requested module 'empty' does not provide an export named 'x'"));
  ljs_free(s);
}

// A host call that runs a script: its value, its error and its own host calls.
static void context(void) {
  ljs_value out;
  ljs_script *s = start(
    "var log = [], scope = __ljsAsyncContext;\n"
    "function run(c, f) { const last = scope(c); try { return f() } finally { scope(last) } }\n"
    "const a = { n: 'a' }, b = { n: 'b' }, at = name => log.push(name + (scope()?.n ?? '-'));\n"
    "const thenable = { then(f) { at('t'); f() } };\n"
    "async function steps() { at('0'); await 1; at('1'); await Promise.resolve(); at('2'); await thenable; at('3'); run(b, () => queueMicrotask(() => at('q'))); await 0; at('4') }\n"
    "async function* list() { yield 1; at('g'); yield 2 }\n"
    "var open, wait = new Promise(r => open = r);\n"
    "run(a, () => { steps(); wait.then(() => at('w')); (async () => { for await (const x of list()) at('f') })(); new Promise((_, r) => r(1)).catch(() => at('c')) });\n"
    "run(b, () => open()); Promise.resolve().then(() => at('n'))");
  CHECK(!eval(s, "log.sort().join() + '|' + scope()", &out) && is_text(out, "0a,1a,2a,3a,4a,ca,fa,fa,ga,n-,qb,ta,wa|undefined"));
  // The collector keeps a context that only a job or the current run has.
  CHECK(!eval(s, "var end, keep; scope({ n: 'x', big: [1, 2, 3] }); keep = new Promise(r => end = r).then(() => scope().big.length); scope(0); 0", NULL));
  ljs_gc(s);
  CHECK(!eval(s, "for (let i = 0, x; i < 1e5; i++) x = { i }; end(); keep.then(n => log = n); 0", NULL));
  CHECK(!eval(s, "log", &out) && is_number(out, 3));
  // A context of the host's entry stays for the next one, also when a job throws.
  CHECK(!eval(s, "scope(a); 0", NULL));
  CHECK(eval(s, "queueMicrotask(() => { throw 1 }); run(b, () => queueMicrotask(() => {}))", &out) == LJS_THROWN);
  CHECK(!eval(s, "scope().n", &out) && is_text(out, "a"));
  // Realms of a group share it.
  ljs_script *page = ljs_new_realm(s, "");
  ljs_set_host(page, "host");
  CHECK(!eval(page, "__ljsAsyncContext().n", &out) && is_text(out, "a"));
  CHECK(!eval(s, "[new Proxy({}, {}), new Proxy(() => 1, {}), {}, [], 1, undefined].map(__ljsIsProxy).join()", &out) && is_text(out, "true,true,false,false,false,false"));
  CHECK(!eval(s, "__ljsIsProxy()", &out) && out.type == LJS_BOOLEAN && !out.number);
  // Plain data is cloned, all others give undefined before user code runs.
  CHECK(!eval(s, "{ let a = {n: 1, list: [1, , 'x', {y: null}], m: new Map([[{k: 1}, new Set([2])]])}; a.self = a;"
    "let b = __ljsClone(a); [b !== a, b.self === b, 1 in b.list, b.list[3].y, b.list[3] !== a.list[3], [...b.m][0][0].k, [...[...b.m][0][1]][0]].join() }", &out)
    && is_text(out, "true,true,false,,true,1,2"));
  CHECK(!eval(s, "{ let ran = 0, get = {get x() { return ran++ }}; [{a: 1, get}, [Symbol()], {f() {}}, new Proxy({}, {ownKeys() { ran++; return [] }}),"
    "new Uint8Array(1), new Error('e'), new (class A {}), undefined].map(v => __ljsClone(v) === undefined).join() + ran }", &out)
    && is_text(out, "true,true,true,true,true,true,true,true0"));
  CHECK(!eval(s, "{ let deep = []; for (let i = 0; i < 1e6; i++) deep = [deep]; let name; try { __ljsClone(deep) } catch (e) { name = e.name } name + __ljsClone([[7]])[0][0] }", &out)
    && is_text(out, "RangeError7"));
  // UTF-8 without a host call.
  CHECK(!eval(s, "{ let bytes = new Uint8Array(40), bad = []; for (let t of ['', 'a', 'abcdefghijklm', 'a\\0b', '\\0', 'a'.repeat(15) + '\\0' + 'b'.repeat(16),"
    "'\\u00e9\\u20ac\\u{1f600}x', '\\ud7ff\\ue000', 'long' + 'er text'.repeat(3) + String(Math.E).slice(0, 4)]) {"
    "bytes.fill(255); let n = __ljsEncode(t, bytes), back = __ljsDecode(bytes.subarray(0, n), true); if (back !== t || back.length !== t.length || bytes[n] !== 255) bad.push(t) } bad.length }", &out)
    && is_number(out, 0));
  CHECK(!eval(s, "{ let b = new Uint8Array(9), n = __ljsEncode('\\udc00a\\ud800\\0', b); [n, ...b].join() }", &out) && is_text(out, "8,239,191,189,97,239,191,189,0,0"));
  CHECK(!eval(s, "{ let b = new Uint8Array([97, 0xff, 0xe2, 0x82, 0, 98]), v = new DataView(b.buffer, 4); [__ljsDecode(b), __ljsDecode(b, false) === 'a\\ufffd\\ufffd\\0b', __ljsDecode(b, true), __ljsDecode(b.buffer, 1).length, __ljsDecode(v, true) === '\\0b', __ljsDecode()].join('|') }", &out)
    && is_text(out, "|true||5|true|"));
  CHECK(!eval(s, "{ let b = new Uint8Array(3), shared = new Uint8Array(new SharedArrayBuffer(4)), gone = new Uint8Array(4); gone.buffer.transfer();"
    "[__ljsEncode('abcd', b), b[0], __ljsEncode(1, b), __ljsEncode('a', gone), __ljsEncode('', gone), __ljsEncode('ab', shared), __ljsDecode(shared), __ljsDecode(shared.buffer, true), __ljsDecode(gone, true), __ljsDecode({}, true), __ljsEncode('a', [])].map(String).join() }", &out)
    && is_text(out, "undefined,0,undefined,undefined,0,2,undefined,undefined,,undefined,undefined"));
  // The numbers of dead weak references come once, also when more collections run before.
  CHECK(!eval(s, "var held = [], refs = [], taken = () => { let list = []; for (let n; (n = __ljsWatchRef()) !== undefined;) list.push(n); return list };"
    "(() => { for (let i = 0; i < 2e4; i++) { let o = {i}, ref = new WeakRef(o); if (i % 4) refs.push(ref); if (i % 2) held.push(o); __ljsWatchRef(ref, i) } })(); taken().length", &out) && is_number(out, 0));
  ljs_gc(s);
  CHECK(!eval(s, "'' + [refs.filter(ref => !ref.deref()).length, __ljsWatchRef(), __ljsWatchRef({}, 1), __ljsWatchRef(refs[0], 'x')]", &out));
  ljs_gc(s);
  ljs_gc(s);
  CHECK(!eval(s, "{ let list = taken(); [list.length, new Set(list).size, list.every(i => i % 4 === 2), taken().length, __ljsWatchRef()].join() }", &out) && is_text(out, "4999,4999,true,0,"));
  CHECK(!eval(s, "held.length = 5000; 0", &out));
  ljs_gc(s);
  CHECK(!eval(s, "{ let list = taken(); [list.length, list.every(i => i % 2 && i >= 1e4)].join() }", &out) && is_text(out, "5000,true"));
  // A reference that is dead itself has nothing to report.
  CHECK(!eval(s, "held.length = 0; 0", &out));
  ljs_gc(s);
  CHECK(!eval(s, "refs = 0", &out));
  ljs_gc(s);
  CHECK(!eval(s, "taken().length < 10", &out) && out.number);
  // A realm has layouts of its own, and gets objects of others.
  {
    ljs_script *page = ljs_new_realm(s, "function make(i) { let o = {name: 'n' + i}; o.hash = {name: i}; o.list = [i]; return o }");
    CHECK(page);
    ljs_set_host(page, "host");
    CHECK(!eval(page, "{ let bad = 0; for (let i = 0; i < 3000; i++) { let c = __ljsClone(make(i)), d = __ljsClone(Object.assign({}, c, {x: {i}})); c.more = d.more = 1;"
      "if (c.name !== 'n' + i || c.hash.name !== i || c.list[0] !== i || d.x.i !== i || d.hash.name !== i) bad++ } bad }", &out) && is_number(out, 0));
    ljs_free(page);
  }
  // Collections run while clones are half done.
  CHECK(!eval(s, "{ let list = Array.from({length: 3e4}, (_, i) => ({i, s: 's' + i, in: {a: [i, {i}]}})), bad = 0; for (let r = 0; r < 40; r++) { let c = __ljsClone(list);"
    "for (let i = r; i < 3e4; i += 97) if (c[i].in.a[1].i !== i || c[i].s !== 's' + i) bad++ } bad }", &out) && is_number(out, 0));
  CHECK(!eval(page, "Reflect.setPrototypeOf(globalThis, {}) && globalThis instanceof Object", &out) && out.number);
  ljs_fix_prototype(page);
  CHECK(!eval(page, "Reflect.setPrototypeOf(globalThis, {}) || !Reflect.setPrototypeOf(globalThis, Object.getPrototypeOf(globalThis))", &out) && !out.number);
  CHECK(!eval(s, "Reflect.setPrototypeOf(globalThis, {})", &out) && out.number);
  ljs_free(s);
}

static const ljs_module *some(const char *from, const char *name, void *context) {
  (void)from;
  const ljs_module *m = context;
  return strcmp(name, m->name) ? NULL : m;
}

static void imports(void) {
  ljs_value out;
  ljs_module file = {"app:late", "export const url = import.meta.url; export default () => import('./more')", 0};
  ljs_script *s;
  ljs_module main = {"main",
    "globalThis.log = []; globalThis.get = p => p.then(v => log.push(v?.default ?? v), e => log.push(e.name));\n"
    "globalThis.__ljsImport = function(name, from, type) {\n"
    "  if (name === 'bad') throw new RangeError();\n"
    "  if (name === 'late') return Promise.resolve().then(() => import('app:late'));\n"
    "  return name + ' ' + from + ' ' + type }", 0};
  CHECK(!ljs_compile_module(&s, &main, NULL, some, &file, NULL));
  ljs_set_host(s, "host");
  CHECK(!ljs_start(s, NULL));
  CHECK(!eval(s, "get(import('data:x')); get(import('bad')); get(import('y', { with: { type: 'json' } })); import('late').then(m => (log.push(m.url), get(m.default()))); 0", &out));
  CHECK(!eval(s, "log.sort().join()", &out));
  CHECK(is_text(out, "./more app:late undefined,RangeError,app:late,data:x main undefined,y main json"));
  CHECK(!eval(s, "log = []; __ljsImport = 0; get(import('data:x')); 0", NULL));
  CHECK(!eval(s, "log.join()", &out) && is_text(out, "TypeError"));
  // A realm can have a loader of its own, and has its own modules.
  ljs_module other = {"app:late", "export default 7", 0};
  ljs_script *page = ljs_new_realm(s, "var log = []");
  CHECK(!ljs_set_loader(page, some, &other));
  CHECK(!eval(page, "import('app:late').then(m => log.push(m.default)); 0", NULL) && !eval(page, "log.join()", &out) && is_text(out, "7"));
  ljs_module json = {"bad.json", "[x]", 0};
  CHECK(!ljs_set_loader(page, some, &json));
  CHECK(!eval(page, "import('bad.json', {with: {type: 'json'}}).catch(e => log.push(e.message)); 0", NULL));
  CHECK(!eval(page, "log[1]", &out) && is_text(out, "Unexpected token 'x', \"[x]\" is not valid JSON"));
  ljs_free(s);
}

static ljs_script *sharing(ljs_shared *shared) {
  ljs_script *s = start("");
  CHECK(eval(s, "var buffer = host(), a = new Int32Array(buffer)", NULL) == LJS_HOST);
  CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_SHARED, .data = (char *)shared}, NULL));
  return s;
}

static void *waiter(void *shared) {
  ljs_value out;
  ljs_script *s = sharing(shared);
  CHECK(eval(s, "Atomics.wait(a, 0, 0)", &out) == LJS_THROWN);
  ljs_allow_wait(s, 1);
  CHECK(!eval(s, "Atomics.store(a, 1, 1); Atomics.wait(a, 0, 0, 20000)", &out) && (is_text(out, "ok") || is_text(out, "not-equal")));
  CHECK(!eval(s, "for (let i = 0; i < 1e5; i++) Atomics.add(a, 2, 1); Atomics.load(a, 0)", &out) && is_number(out, 7));
  ljs_free(s);
  return NULL;
}

static void count_wake(void *wakes) {
  ++*(int *)wakes;
}

static void shared(void) {
  ljs_value out;
  ljs_script *s = start("var buffer = new SharedArrayBuffer(16), a = new Int32Array(buffer), grow = new SharedArrayBuffer(8, { maxByteLength: 1 << 20 }), all = new Uint8Array(grow);");
  CHECK(!eval(s, "new ArrayBuffer(8)", &out) && !ljs_share(s, &out));
  CHECK(!eval(s, "buffer", &out));
  ljs_shared *m = ljs_share(s, &out);
  CHECK(m);
  pthread_t thread[2];
  for (int i = 0; i < 2; i++) CHECK(!pthread_create(thread + i, NULL, waiter, m));
  do CHECK(!eval(s, "Atomics.load(a, 1)", &out)); while (out.number != 1);
  usleep(20000);
  CHECK(!eval(s, "Atomics.store(a, 0, 7); Atomics.notify(a, 0) + ' ' + buffer.byteLength", &out));
  for (int i = 0; i < 2; i++) pthread_join(thread[i], NULL);
  CHECK(!eval(s, "a[2]", &out) && is_number(out, 2e5));

  // Growth shows in all scripts, and the memory outlives the script that made it.
  CHECK(!eval(s, "grow", &out));
  ljs_shared *g = ljs_share(s, &out);
  CHECK(g);
  ljs_script *t = start("");
  CHECK(eval(t, "var grow = host(), all = new Uint8Array(grow)", NULL) == LJS_HOST);
  CHECK(!ljs_resume(t, &(ljs_value){.type = LJS_SHARED, .data = (char *)g}, NULL));
  ljs_unshare(g);
  CHECK(!eval(t, "grow.grow(4096); all[4095] = 9; grow.growable + ' ' + grow.maxByteLength", &out) && is_text(out, "true 1048576"));
  CHECK(!eval(s, "grow.byteLength + ' ' + all.length + ' ' + all[4095]", &out) && is_text(out, "4096 4096 9"));
  CHECK(eval(s, "grow.grow(100)", &out) == LJS_THROWN);
  ljs_free(s);
  CHECK(!eval(t, "all[4095]", &out) && is_number(out, 9));
  t = (ljs_free(t), sharing(m));
  CHECK(!eval(t, "a[2] + ' ' + buffer.byteLength", &out) && is_text(out, "200000 16"));
  // Another script ends an asynchronous wait and wakes the host. Timeouts have a due time.
  ljs_script *o = sharing(m);
  int wakes = 0;
  ljs_set_wake(t, count_wake, &wakes);
  CHECK(isinf(ljs_next_event(t)));
  CHECK(!eval(t, "var log = ''; Atomics.waitAsync(a, 3, 0, 50000).value.then(v => log += v); 0", &out));
  CHECK(ljs_next_event(t) > 40000 && ljs_next_event(t) <= 50000 && !wakes);
  CHECK(!eval(o, "Atomics.notify(a, 3)", &out) && is_number(out, 1) && wakes == 1 && !ljs_next_event(t));
  CHECK(!ljs_poll(t, NULL) && isinf(ljs_next_event(t)) && !eval(t, "log", &out) && is_text(out, "ok"));
  ljs_free(o);
  ljs_unshare(m);
  CHECK(!eval(t, "for (let i = 0; i < 2e4; i++) new SharedArrayBuffer(1 << 16); a[0]", &out) && is_number(out, 7));
  ljs_free(t);
}

// A page with (import "m" "memory" (memory 1 4 shared)), atomic add, grow, wait and notify.
static const char guest[] =
  "var add, size, grow, wait, notify, memory, module, keep = value => value;\n"
  "function load() { const e = new WebAssembly.Instance(module, {m: {memory}}).exports; ({add, size, grow, wait, notify} = e); return e.memory === memory }\n"
  "function build() {\n"
  "  const text = s => [s.length, ...[...s].map(c => c.charCodeAt())], part = (id, b) => [id, b.length, ...b];\n"
  "  const body = code => [code.length + 2, 0, ...code, 11], funcs = [\n"
  "    [32,0, 32,1, 0xfe,0x1e,2,0], [63,0], [32,0, 64,0], [32,0, 32,1, 66,127, 0xfe,1,2,0], [32,0, 32,1, 0xfe,0,2,0]];\n"
  "  return new Uint8Array([0,97,115,109,1,0,0,0, ...part(1, [3, 96,2,127,127,1,127, 96,0,1,127, 96,1,127,1,127]),\n"
  "    ...part(2, [1, ...text('m'), ...text('memory'), 2,3,1,4]), ...part(3, [5, 0,1,2,0,0]),\n"
  "    ...part(7, [6, ...['add','size','grow','wait','notify'].flatMap((n, i) => [...text(n), 0, i]), ...text('memory'), 2, 0]),\n"
  "    ...part(10, [5, ...funcs.flatMap(body)])]);\n"
  "}\n";

static ljs_shared *share(ljs_script *s, const char *source) {
  ljs_value out;
  CHECK(!eval(s, source, &out));
  return ljs_share(s, &out);
}

static void receive(ljs_script *s, const char *name, ljs_shared *shared) {
  char source[64];
  snprintf(source, sizeof source, "%s = host(); 0", name);
  CHECK(eval(s, source, NULL) == LJS_HOST);
  CHECK(!ljs_resume(s, &(ljs_value){.type = LJS_SHARED, .data = (char *)shared}, NULL));
}

static void *guest_thread(void *data) {
  ljs_shared **shared = data;
  ljs_value out;
  ljs_script *s = start(guest);
  receive(s, "memory", shared[0]);
  receive(s, "module", shared[1]);
  ljs_allow_wait(s, 1);
  CHECK(!eval(s, "load() && memory instanceof WebAssembly.Memory && module instanceof WebAssembly.Module", &out) && out.number == 1);
  CHECK(!eval(s, "add(4, 1); wait(0, 0)", &out) && is_number(out, 0));
  CHECK(!eval(s, "for (let i = 0; i < 1e5; i++) add(8, 1); size() + ' ' + memory.buffer.byteLength", &out) && is_text(out, "3 196608"));
  ljs_free(s);
  return NULL;
}

static void shared_wasm(void) {
  ljs_value out;
  ljs_script *s = start(guest);
  CHECK(!eval(s, "module = new WebAssembly.Module(build()); memory = new WebAssembly.Memory({initial: 1, maximum: 4, shared: true}); load()", &out) && out.number == 1);
  CHECK(!share(s, "new WebAssembly.Memory({initial: 1})") && !share(s, "new WebAssembly.Memory({initial: 1}).buffer") && !share(s, "({})") && !share(s, "keep"));
  ljs_shared *both[] = {share(s, "memory"), share(s, "module")}, *view = share(s, "var first = memory.buffer; first");
  CHECK(both[0] && both[1] && view);
  pthread_t thread[2];
  for (int i = 0; i < 2; i++) CHECK(!pthread_create(thread + i, NULL, guest_thread, both));
  do CHECK(!eval(s, "add(4, 0)", &out)); while (out.number != 2);
  CHECK(!eval(s, "grow(2)", &out) && is_number(out, 1));
  // JS and Wasm wake the waiters of Wasm.
  CHECK(!eval(s, "var words = new Int32Array(memory.buffer); while (!notify(0, 1)); while (!Atomics.notify(words, 0, 1)); 0", NULL));
  for (int i = 0; i < 2; i++) pthread_join(thread[i], NULL);
  CHECK(!eval(s, "add(8, 0)", &out) && is_number(out, 2e5));

  // Growth in another script shows here, and old buffers keep their length.
  ljs_script *t = start(guest);
  receive(t, "memory", both[0]);
  receive(t, "keep", view);
  CHECK(!eval(t, "memory.grow(1) + ' ' + keep.byteLength + ' ' + (keep instanceof SharedArrayBuffer) + ' ' + new Int32Array(keep)[2]", &out) && is_text(out, "3 65536 true 200000"));
  CHECK(!eval(s, "first.byteLength + ' ' + memory.buffer.byteLength + ' ' + (memory.buffer === memory.buffer)", &out) && is_text(out, "65536 262144 true"));
  CHECK(!eval(t, "try { memory.grow(1) } catch (e) { e.name }", &out) && is_text(out, "RangeError"));
  // A growable buffer follows the memory, and growing it grows the memory for both.
  ljs_script *g[] = {start("var memory = new WebAssembly.Memory({initial: 1, maximum: 5, shared: true})"), start("var memory")};
  ljs_shared *common = share(g[0], "memory");
  CHECK(common);
  receive(g[1], "memory", common);
  ljs_unshare(common);
  for (int i = 0; i < 2; i++) CHECK(!eval(g[i], "var buffer = memory.toResizableBuffer(), bytes = new Uint8Array(buffer), old; buffer.growable + ' ' + buffer.byteLength + ' ' + buffer.maxByteLength", &out) && is_text(out, "true 65536 327680"));
  CHECK(!eval(g[0], "memory.grow(1); buffer.byteLength + ' ' + bytes.length", &out) && is_text(out, "131072 131072"));
  CHECK(!eval(g[1], "(memory.buffer === buffer) + ' ' + buffer.byteLength + ' ' + bytes.length", &out) && is_text(out, "true 131072 131072"));
  CHECK(!eval(g[1], "buffer.grow(196608); bytes[196607] = 7; memory.grow(0)", &out) && is_number(out, 3));
  CHECK(!eval(g[0], "buffer.byteLength + ' ' + bytes[196607] + ' ' + memory.grow(0)", &out) && is_text(out, "196608 7 3"));
  CHECK(!eval(g[0], "[131072, 196609, 393216].map(n => { try { buffer.grow(n) } catch (e) { return e.name } }) + ' ' + buffer.byteLength", &out) && is_text(out, "RangeError,RangeError,RangeError 196608"));
  CHECK(!eval(g[0], "old = memory.toFixedLengthBuffer(); old.growable + ' ' + old.byteLength + ' ' + (memory.buffer === old)", &out) && is_text(out, "false 196608 true"));
  CHECK(!eval(g[1], "memory.grow(1); memory.toFixedLengthBuffer().byteLength + ' ' + buffer.byteLength", &out) && is_text(out, "262144 262144"));
  CHECK(!eval(g[0], "old.byteLength + ' ' + memory.buffer.byteLength + ' ' + memory.toResizableBuffer().byteLength", &out) && is_text(out, "196608 262144 262144"));
  for (int i = 0; i < 2; i++) ljs_free(g[i]);
  // A view can go on to a third script.
  ljs_shared *again = share(t, "keep");
  CHECK(again);
  ljs_unshare(view);
  ljs_unshare(both[0]);
  CHECK(!eval(t, "keep = 0; new Uint8Array(memory.buffer)[262143] = 5; 0", NULL));
  ljs_free(s);
  ljs_gc(t);
  CHECK(!eval(t, "new Uint8Array(memory.buffer)[262143]", &out) && is_number(out, 5));
  // An instance keeps the memory that only it uses.
  receive(t, "module", both[1]);
  ljs_unshare(both[1]);
  CHECK(!eval(t, "load(); memory = 0; for (let i = 0; i < 1e5; i++) keep = [i]; 0", NULL));
  ljs_gc(t);
  CHECK(!eval(t, "for (let i = 0; i < 300; i++) new WebAssembly.Memory({initial: 1, maximum: 1000, shared: true}).buffer; add(8, 0)", &out) && is_number(out, 2e5));
  CHECK(!eval(t, "const c = structuredClone(new WebAssembly.Memory({initial: 1, maximum: 1, shared: true})); c.buffer.byteLength", &out) && is_number(out, 65536));
  ljs_free(t);
  t = start("var buffer");
  receive(t, "buffer", again);
  ljs_unshare(again);
  CHECK(!eval(t, "new Int32Array(buffer)[2] + ' ' + buffer.byteLength", &out) && is_text(out, "200000 65536"));
  ljs_free(t);

  // The options of a module go with it.
  s = start("var module = new WebAssembly.Module(new Uint8Array([0,97,115,109,1,0,0,0, 2,8,1,1,115,1,120,3,111,0, 7,5,1,1,103,3,0]), {builtins: ['js-string'], importedStringConstants: 's'});");
  ljs_shared *m = share(s, "module");
  ljs_free(s);
  t = start("var module");
  receive(t, "module", m);
  ljs_unshare(m);
  CHECK(!eval(t, "new WebAssembly.Instance(module, {}).exports.g.value", &out) && is_text(out, "x"));
  ljs_free(t);
}

static void scripts(void) {
  ljs_value out;
  ljs_script *s = start("var total = 1; globalThis.run = n => { try { return host(n) } catch (e) { return [e === thrown, String(e)] } }");
  static const char *sources[] = {"var made = total + 1; let kept = 5; (n => eval('n + made + kept'))", "throw globalThis.thrown = new RangeError('x')",
                                  "host(1) + 1", "let kept = 1", "kept = 7; void 0"};
  for (int i = 0; i < 5; i++) {
    size_t size = strlen(sources[i]);
    char *source = strdup(sources[i]);
    ljs_value n = NUMBER(i), code = {LJS_SCRIPT, 0, 0, source, size};
    CHECK(ljs_call(s, "run", &n, 1, &out) == LJS_HOST);
    int status = ljs_resume(s, &code, &out);
    memset(source, 'x', size);
    free(source);
    const ljs_value *items = (const void *)out.data;
    if (!i) {
      CHECK(!status && out.type == LJS_OBJECT);
      ljs_ref f = ljs_hold(s, &out);
      ljs_value three = NUMBER(3);
      CHECK(!ljs_call_ref(s, f, &three, 1, &out) && is_number(out, 10));
    }
    if (i == 1) CHECK(!status && out.type == LJS_ARRAY && items[0].number == 1 && is_text(items[1], "RangeError: x"));
    if (i == 2) {
      ljs_value four = NUMBER(4);
      CHECK(status == LJS_HOST && !ljs_resume(s, &four, &out) && is_number(out, 5));
    }
    if (i == 3) CHECK(!status && out.type == LJS_ARRAY && !strncmp(items[1].data, "SyntaxError", 11));
    if (i == 4) CHECK(!status && out.type == LJS_UNDEFINED && !eval(s, "kept", &out) && is_number(out, 7));
  }
  ljs_value script = {LJS_SCRIPT, 0, 0, "1", 1};
  CHECK(ljs_call(s, "run", &script, 1, &out) == LJS_INVALID);
  // A script larger than most bundles, and one over the limit.
  size_t size = 0, room = 12 << 20;
  char *big = malloc(LJS_MAX_SOURCE + 1);
  for (int i = 0; size < room; i++)
    size += sprintf(big + size, "function f%d(a) { return {a, b: [a * %d], text: 'value %d'} }\n", i, i, i);
  size += sprintf(big + size, "f1000(2).b[0]");
  CHECK(!ljs_eval(s, "app:big", big, size, &out) && is_number(out, 2000));
  CHECK(ljs_eval(s, "app:big", big, LJS_MAX_SOURCE + 1, &out) == LJS_LIMIT);
  free(big);
  // Methods that share the range of their ids with constructors have only their own properties.
  static const char own[] = "[Map.prototype.set, Set.prototype.isSubsetOf, ShadowRealm.prototype.evaluate].every(f => Reflect.ownKeys(f).length == 2)";
  CHECK(!ljs_eval(s, "app:own", own, sizeof own - 1, &out) && out.type == LJS_BOOLEAN && out.number == 1);
  ljs_free(s);
}

// Check the innermost frame, and the reason of the pause.
static void at(ljs_script *s, int reason, const char *function, uint32_t line, uint32_t column) {
  const ljs_frame *f;
  size_t count = ljs_frames(s, &f);
  if (!count || ljs_pause_reason(s) != reason || strcmp(f->function, function) || f->line != line || f->column != column)
    fprintf(stderr, "%zu frames, reason %d, %s %u:%u\n", count, ljs_pause_reason(s), count ? f->function : "", count ? f->line : 0, count ? f->column : 0);
  CHECK(count && ljs_pause_reason(s) == reason && !strcmp(f->function, function) && f->line == line && f->column == column);
}

static int look(ljs_script *s, size_t frame, const char *source, ljs_value *out) {
  return ljs_frame_eval(s, frame, source, strlen(source), out);
}

static void *pauser(void *script) {
  usleep(30000);
  ljs_pause(script);
  return NULL;
}

static void debugger(void) {
  static const char code[] =
    "let base = 10;\n"
    "function add(a, b) {\n"
    "  const sum = a + b;\n"
    "  return sum + base;\n"
    "}\n"
    "function run(n) {\n"
    "  let total = 0;\n"
    "  for (let i = 0; i < n; i++) {\n"
    "    const f = x => add(x, i);\n"
    "    total += f(1);\n"
    "  }\n"
    "  debugger; return total;\n"
    "}\n"
    "function fail(kind) { try { if (kind) throw new TypeError('in'); missing() } catch (e) { return String(e) } }\n"
    "function lost() { throw {code: 7} }\n"
    "async function wait(v) {\n"
    "  const a = await v;\n"
    "  host(a);\n"
    "  return a;\n"
    "}\n"
    "function* count() { let n = 1; yield n; n++; yield n }\n"
    "class A { #p = 5; get() { with_(this); return this.#p } } function with_() {}\n"
    "function sloppy(o) { with (o) { var inner = q; { let q2 = q; host(q2) } } }\n"
    "function spin() { for (;;) { if (globalThis.halt) return 'halted' } }\n";
  ljs_value out;
  const ljs_value *v;
  const ljs_source *sources;
  const ljs_frame *frames;
  const ljs_name *names;
  ljs_set_debug(1);
  ljs_script *s = start("");
  ljs_set_debug(0);
  ljs_script *plain = start("");
  CHECK(ljs_set_breakpoint(plain, "a", 1, 0, 1) == LJS_INVALID && !eval(plain, "debugger; 1", &out) && is_number(out, 1));
  CHECK(!ljs_sources(plain, &sources) && !sources);
  ljs_free(plain);

  // A breakpoint can come before its script.
  CHECK(!ljs_set_breakpoint(s, "app.js", 4, 0, 1));
  CHECK(!ljs_eval(s, "app.js", code, strlen(code), &out));
  size_t count = ljs_sources(s, &sources);
  CHECK(count == 1 && !strcmp(sources->name, "app.js") && !strcmp(sources->text, code) && sources->realm == s);
  ljs_value two = NUMBER(2);
  CHECK(!ljs_pause_reason(s) && ljs_call(s, "run", &two, 1, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_BREAKPOINT, "add", 4, 3);
  CHECK(ljs_resume(s, NULL, &out) == LJS_INVALID && !ljs_host_args(s, &v));
  CHECK(ljs_frames(s, &frames) == 3 && frames[1].line == 9 && frames[1].column == 20 && !strcmp(frames[2].function, "run") && frames[2].line == 10);
  count = ljs_frame_names(s, 0, &names);
  CHECK(count >= 3 && !strcmp(names[0].name, "sum") + !strcmp(names[1].name, "sum") + !strcmp(names[2].name, "sum") == 1);
  CHECK(!look(s, 0, "[a, b, sum, base].join()", &out) && is_text(out, "1,0,1,10"));
  // As in V8, a function sees the variables around it that some function uses.
  CHECK(!look(s, 1, "[x, i].join()", &out) && is_text(out, "1,0") && look(s, 1, "total", &out) == LJS_THROWN);
  CHECK(!look(s, 2, "[n, i, total, typeof f].join()", &out) && is_text(out, "2,0,0,function"));
  CHECK(look(s, 0, "total", &out) == LJS_THROWN && look(s, 0, "(", &out) == LJS_THROWN && look(s, 3, "1", &out) == LJS_INVALID);
  // Write a variable, run debug code in a pause, and collect.
  CHECK(!look(s, 2, "total = 100; add(1, 1)", &out) && is_number(out, 12));
  ljs_gc(s);
  at(s, LJS_PAUSE_BREAKPOINT, "add", 4, 3);
  CHECK(!ljs_set_breakpoint(s, "app.js", 4, 0, 0));
  CHECK(ljs_continue(s, 9, &out) == LJS_INVALID && ljs_continue(s, LJS_STEP_OUT, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "run", 9, 5);
  CHECK(!look(s, 0, "[i, total].join()", &out) && is_text(out, "1,11"));
  CHECK(ljs_continue(s, LJS_STEP_OVER, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "run", 10, 5);
  CHECK(ljs_continue(s, LJS_STEP_INTO, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "f", 9, 20);
  CHECK(ljs_continue(s, LJS_STEP_INTO, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "add", 3, 3);
  CHECK(look(s, 0, "sum", &out) == LJS_THROWN);
  CHECK(ljs_continue(s, LJS_STEP_NONE, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STATEMENT, "run", 12, 3);
  CHECK(!look(s, 0, "total += 100", &out) && is_number(out, 123) && ljs_continue(s, LJS_STEP_OVER, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "run", 12, 13);
  // A step ends with its entry.
  CHECK(!ljs_continue(s, LJS_STEP_OVER, &out) && is_number(out, 123) && !eval(s, "1", &out));
  CHECK(ljs_continue(s, 0, &out) == LJS_INVALID && !ljs_frames(s, &frames));

  // Exceptions
  ljs_pause_on_throw(s, LJS_THROWS_ALL);
  ljs_value one = NUMBER(1);
  CHECK(ljs_call(s, "fail", &one, 1, &out) == LJS_PAUSED && ljs_pause_reason(s) == LJS_PAUSE_THROW);
  CHECK(ljs_host_args(s, &v) == 1 && v->type == LJS_OBJECT && !look(s, 0, "kind", &out) && is_number(out, 1));
  CHECK(!ljs_continue(s, 0, &out) && is_text(out, "TypeError: in"));
  CHECK(ljs_call(s, "fail", NULL, 0, &out) == LJS_PAUSED && !ljs_continue(s, 0, &out) && !strncmp(out.data, "ReferenceError", 14));
  ljs_pause_on_throw(s, LJS_THROWS_UNCAUGHT);
  CHECK(!ljs_call(s, "fail", &one, 1, &out) && ljs_call(s, "lost", NULL, 0, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_THROW, "lost", 15, 19);
  CHECK(ljs_continue(s, 0, &out) == LJS_THROWN);
  ljs_pause_on_throw(s, LJS_THROWS_NONE);

  // Steps follow an async function over its await. Host calls work in between.
  CHECK(!ljs_set_breakpoint(s, "app.js", 17, 0, 1) && ljs_call(s, "wait", &one, 1, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_BREAKPOINT, "wait", 17, 3);
  CHECK(ljs_continue(s, LJS_STEP_OVER, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "wait", 18, 3);
  CHECK(!look(s, 0, "a", &out) && is_number(out, 1) && ljs_continue(s, LJS_STEP_OVER, &out) == LJS_HOST);
  CHECK(!ljs_pause_reason(s) && ljs_frames(s, &frames) == 1 && frames->line == 18 && ljs_resume(s, NULL, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STEP, "wait", 19, 3);
  CHECK(!ljs_continue(s, 0, &out) && !ljs_set_breakpoint(s, "app.js", 17, 0, 0));

  // Generators, private names, with, and a host call in the evaluated code.
  CHECK(!ljs_set_breakpoint(s, "app.js", 21, 41, 1) && eval(s, "[...count()].join()", &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_BREAKPOINT, "count", 21, 41);
  CHECK(!look(s, 0, "n = 5", &out) && !ljs_continue(s, 0, &out) && is_text(out, "1,6"));
  CHECK(!ljs_set_breakpoint(s, "app.js", 22, 40, 1) && eval(s, "new A().get()", &out) == LJS_PAUSED);
  CHECK(!look(s, 0, "this.#p + this.#p", &out) && is_number(out, 10) && !ljs_continue(s, 0, &out) && is_number(out, 5));
  CHECK(eval(s, "sloppy({q: 3})", &out) == LJS_HOST && !look(s, 0, "q + q2 + inner", &out) && is_number(out, 9));
  CHECK(look(s, 0, "q = host(o) + 1", &out) == LJS_HOST && !ljs_resume(s, &one, &out) && is_number(out, 2));
  CHECK(!look(s, 0, "o.q", &out) && is_number(out, 2) && !ljs_resume(s, NULL, &out));

  // The frames of derived constructors.
  CHECK(!eval(s, "class Base { constructor(x) { this.x = x; debugger; } }\n"
    "class Derived extends Base { constructor(x) { super(x + 1); this.y = x; } }\n"
    "class Last extends Derived { constructor(x) { super(x + 1); } }\n"
    "function construct() { return new Last(1).x; } 1", &out));
  CHECK(ljs_call(s, "construct", NULL, 0, &out) == LJS_PAUSED);
  at(s, LJS_PAUSE_STATEMENT, "Base", 1, 43);
  CHECK(ljs_frames(s, &frames) == 4 && !strcmp(frames[1].function, "Derived") && frames[1].line == 2 &&
    !strcmp(frames[2].function, "Last") && frames[2].line == 3 && !strcmp(frames[3].function, "construct") && frames[3].line == 4);
  CHECK(!look(s, 1, "x", &out) && is_number(out, 2) && !look(s, 2, "x", &out) && is_number(out, 1));
  ljs_gc(s);
  CHECK(!ljs_continue(s, 0, &out) && is_number(out, 3));

  // Pause and interrupt a loop.
  pthread_t t;
  CHECK(!pthread_create(&t, NULL, pauser, s) && ljs_call(s, "spin", NULL, 0, &out) == LJS_PAUSED && !pthread_join(t, NULL));
  CHECK(ljs_pause_reason(s) == LJS_PAUSE_REQUEST && !look(s, 0, "globalThis.halt = 1", &out));
  CHECK(!ljs_continue(s, 0, &out) && is_text(out, "halted") && !eval(s, "halt = 0", NULL));
  ljs_pause(s);
  CHECK(ljs_call(s, "spin", NULL, 0, &out) == LJS_PAUSED);
  ljs_interrupt(s);
  // An evaluation that the interrupt refuses keeps no memory.
  size_t before = 0;
  for (int i = 0; i < 20000; i++) {
    CHECK(look(s, 0, "1", &out) == LJS_INTERRUPTED);
    ljs_interrupt(s);
    if (i == 100) before = allocated();
  }
  CHECK(allocated() < before + 100000);
  CHECK(ljs_continue(s, 0, &out) == LJS_INTERRUPTED && !eval(s, "1", &out));

  // The prelude of a realm does not stop, but its functions do.
  for (int throws = 0; throws < 2; throws++) {
    ljs_pause_on_throw(s, throws ? LJS_THROWS_ALL : LJS_THROWS_NONE);
    ljs_script *realm = ljs_new_realm(s, "var n = 1; function f() { debugger; return ++n } debugger;\n"
      "try { throw 1 } catch { n++ } Promise.resolve().then(() => { debugger; n++ })");
    CHECK(realm && !ljs_pause_reason(s) && !ljs_poll(s, NULL));
    CHECK(ljs_call(realm, "f", NULL, 0, &out) == LJS_PAUSED && ljs_pause_reason(s) == LJS_PAUSE_STATEMENT);
    // Also while the main script is paused.
    CHECK(ljs_new_realm(s, "debugger") && !ljs_new_realm(s, "debugger; throw 1") && ljs_host_realm(s) == realm);
    CHECK(!ljs_continue(s, 0, &out) && is_number(out, 4));
    ljs_free(realm);
  }
  ljs_pause_on_throw(s, LJS_THROWS_NONE);

  // Free a script while it is paused by an exception and code of the debugger waits.
  ljs_pause_on_throw(s, LJS_THROWS_ALL);
  CHECK(eval(s, "(() => { let list = [1, [2]]; throw list })()", &out) == LJS_PAUSED);
  CHECK(ljs_frame_eval(s, 0, "host(list)", 10, &out) == LJS_HOST);
  ljs_free(s);

  // Machine code leaves for the debugger with the variables of its frame.
  static const char hot[] =
    "function step(a, k) {\n"
    "  const twice = a * 2;\n"
    "  let unused = 'dead' + k;\n"
    "  if (k === globalThis.at) host(k);\n"
    "  return twice - a;\n"
    "}\n"
    "function hot(n) {\n"
    "  let sum = 0, name = 'hot', list = [1, 2, 3];\n"
    "  for (let i = 0; i < n; i++) {\n"
    "    const before = sum;\n"
    "    sum += step(i, i);\n"
    "    list.forEach(v => { sum += v - 2 });\n"
    "  }\n"
    "  return sum;\n"
    "}\n"
    "function numbers(a) { let s = 0, t = 0; for (;;) { for (let i = 0; i < a.length; i++) { const v = a[i]; s += v; t = v } if (globalThis.halt) return s } }\n";
  ljs_set_debug(1);
  s = start("");
  ljs_set_debug(0);
  CHECK(!ljs_eval(s, "hot.js", hot, strlen(hot), &out));
  ljs_value n = NUMBER(20000);
  CHECK(!ljs_call(s, "hot", &n, 1, &out) && is_number(out, 199990000));
  for (int k = 0; k < 4; k++) {
    // Pause, step and set breakpoints while the callers are machine code.
    CHECK(!eval(s, "at = 15000", &out) && ljs_call(s, "hot", &n, 1, &out) == LJS_HOST);
    if (k == 3) CHECK(!ljs_set_breakpoint(s, "hot.js", 12, 24, 1));
    else ljs_pause(s);
    CHECK(ljs_resume(s, NULL, &out) == LJS_PAUSED);
    if (k == 3) {
      at(s, LJS_PAUSE_BREAKPOINT, "", 12, 25);
      CHECK(!ljs_set_breakpoint(s, "hot.js", 12, 24, 0) && !look(s, 0, "v", &out) && is_number(out, 1));
    } else {
      at(s, LJS_PAUSE_REQUEST, "step", 5, 3);
      CHECK(!look(s, 0, "[a, k, twice, unused].join()", &out) && is_text(out, "15000,15000,30000,dead15000"));
    }
    if (k) {
      CHECK(ljs_continue(s, LJS_STEP_OUT, &out) == LJS_PAUSED);
      at(s, LJS_PAUSE_STEP, "hot", k == 3 ? 10 : 12, 5);
      CHECK(!look(s, 0, "[n, name, list].join('|')", &out) && is_text(out, "20000|hot|1,2,3"));
      if (k < 3) CHECK(!look(s, 0, "[i, before].join()", &out) && is_text(out, "15000,112492500"));
    }
    if (k == 2) CHECK(!look(s, 0, "sum += 5", &out));
    CHECK(!ljs_continue(s, 0, &out) && is_number(out, k == 2 ? 199990005 : 199990000));
  }
  CHECK(!eval(s, "var data = Float64Array.from({length: 1000}, (v, i) => i); function go() { return numbers(data) }", &out));
  CHECK(!pthread_create(&t, NULL, pauser, s) && ljs_call(s, "go", NULL, 0, &out) == LJS_PAUSED && !pthread_join(t, NULL));
  CHECK(!look(s, 0, "a === data && s > 0 && t >= 0 && t < 1000", &out) && out.type == LJS_BOOLEAN && out.number);
  CHECK(!look(s, 0, "s = 0.5; halt = 1", &out) && !ljs_continue(s, 0, &out) && out.type == LJS_NUMBER && out.number != (long)out.number);
  ljs_free(s);
}

// An imported table can have a type without null.
static void tables(void) {
  ljs_value out;
  ljs_script *s = start("const sec = (id, ...b) => [id, b.length, ...b], type = sec(1, 1, 0x60, 0, 1, 0x7f);"
    "const load = (imports, ...s) => new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, ...s.flat()])), imports).exports;"
    "const {t} = load({}, type, sec(3, 1, 0), sec(4, 1, 0x40, 0, 0x64, 0x70, 0, 2, 0xd2, 0, 0x0b), sec(7, 1, 1, 116, 1, 0), sec(10, 1, 4, 0, 0x41, 7, 0x0b));"
    "const call = t => load({a: {t}}, type, sec(2, 1, 1, 97, 1, 116, 1, 0x64, 0x70, 0, 1), sec(3, 1, 0), sec(7, 1, 1, 102, 0, 0), sec(10, 1, 7, 0, 0x41, 1, 0x11, 0, 0, 0x0b)).f();"
    "const name = f => { try { return f() } catch (e) { return e.name } }");
  CHECK(!eval(s, "[call(t), name(() => call(new WebAssembly.Table({element: 'anyfunc', initial: 2}))), name(() => load({}, type, sec(4, 1, 0x64, 0x70, 0, 1)))].join()", &out));
  CHECK(is_text(out, "7,LinkError,CompileError"));
  ljs_free(s);
}

static void wasm(void) {
  // (import "m" "f" (func (param i32) (result i32))) (func (export "g") (param i32) (result i32) local.get 0 call 0)
  ljs_value out;
  const ljs_value *v;
  ljs_script *s = start("var code = new Uint8Array([0,97,115,109,1,0,0,0,1,6,1,96,1,127,1,127,2,7,1,1,109,1,102,0,0,3,2,1,0,"
    "7,5,1,1,103,0,1,10,8,1,6,0,32,0,16,0,11]);\n"
    "var g = new WebAssembly.Instance(new WebAssembly.Module(code), {m: {f: n => host(n) + 1}}).exports.g;"
    "function run(n) { return g(n) } function garbage() { let a = []; for (let i = 0; i < 3e5; i++) a = [a.length, 'x' + i]; return 6 }");
  ljs_value n = NUMBER(4);
  for (int i = 0; i < 100; i++) {
    CHECK(ljs_call(s, "run", &n, 1, &out) == LJS_HOST && ljs_host_args(s, &v) == 1 && is_number(v[0], 4));
    if (i % 20 == 0) CHECK(!ljs_call(s, "garbage", NULL, 0, &out));
    CHECK(ljs_call(s, "run", &n, 1, &out) == LJS_HOST);
    CHECK(!ljs_resume(s, &NUMBER(10), &out) && is_number(out, 11));
    CHECK(!ljs_resume(s, &NUMBER(20), &out) && is_number(out, 21));
  }
  ljs_free(s);
}

// Calls that fill the space for machine code. Its end falls at another place of
// a call for each PAD.
static void full_code(void) {
  ljs_value out;
  ljs_script *s = start(
    "let leb = n => { let a = []; do { a.push(n & 127 | (n > 127 ? 128 : 0)); n >>>= 7 } while (n); return a }, section = (id, a) => [id, ...leb(a.length), ...a];\n"
    "let types = Array(6).fill([127, 125]).flat(), values = Array(6).fill([65, 0, 67, 0, 0, 0, 0]).flat(), one = [...values, 65, 0, 17, 0, 0, ...Array(24).fill(26)];\n"
    "function build(calls, pad, bodies) {\n"
    "  let head = [0, 97, 115, 109, 1, 0, 0, 0, ...section(1, [1, 96, 0, 12, ...types]), ...section(3, [bodies, ...Array(bodies).fill(0)]), ...section(4, [1, 112, 0, 1])];\n"
    "  let start = [1, ...leb(5000), 127, ...Array(pad).fill([32, 0, 69, 26]).flat()], end = [...values, 11], size = start.length + calls * one.length + end.length;\n"
    "  let body = [...leb(size), ...start], length = body.length + calls * one.length + end.length; head.push(10, ...leb(1 + bodies * length), bodies);\n"
    "  let code = new Uint8Array(head.length + bodies * length), at = head.length + body.length; code.set(head); code.set(body, head.length); code.set(one, at);\n"
    "  for (let n = one.length, all = calls * n; n < all; n *= 2) code.copyWithin(at + n, at, at + Math.min(n, all - n));\n"
    "  code.set(end, at + calls * one.length); for (let i = 1; i < bodies; i++) code.copyWithin(head.length + i * length, head.length, head.length + length); return code }\n"
    "function full(...a) { try { new WebAssembly.Module(build(...a)); return 'fits' } catch (e) { return e.name } }");
  CHECK(!eval(s, "full(1000, 0, 2)", &out) && is_text(out, "fits"));
  for (int pad = 0; pad < 64; pad += 5) {
    ljs_value n[] = {NUMBER(100000), NUMBER(pad), NUMBER(3)};
    CHECK(!ljs_call(s, "full", n, 3, &out) && is_text(out, "CompileError"));
  }
  ljs_free(s);
}

static void realms(void) {
  ljs_value out;
  ljs_script *s = start("var who = 'main'; function f() { return host(who) }");
  CHECK(!ljs_new_realm(s, "syntax error") && !ljs_new_realm(s, "throw 1"));
  ljs_script *page = ljs_new_realm(s, "var who = 'page', id = 1; function f() { return bridge(who) }");
  CHECK(page && !eval(page, "typeof host + typeof bridge", &out) && is_text(out, "undefinedundefined"));
  ljs_set_host(page, "bridge");
  CHECK(ljs_call(page, "f", NULL, 0, &out) == LJS_HOST);
  const ljs_value *v;
  CHECK(ljs_host_args(s, &v) == 1 && is_text(v[0], "page") && ljs_host_realm(s) == page);
  CHECK(ljs_call(s, "f", NULL, 0, &out) == LJS_HOST && ljs_host_args(page, &v) == 1 && is_text(v[0], "main"));
  CHECK(!ljs_resume(s, &NUMBER(1), &out) && is_number(out, 1) && !ljs_resume(page, &NUMBER(2), &out) && is_number(out, 2));
  CHECK(!eval(page, "setTimeout(() => bridge('late'), 0); Promise.reject(4);"
    "var __ljsUnhandledRejection = r => { id = r }; 0", &out));
  CHECK(!eval(page, "id", &out) && is_number(out, 4) && !eval(s, "typeof id", &out) && is_text(out, "undefined"));
  int status;
  while ((status = ljs_poll(s, NULL)) == LJS_PENDING);
  CHECK(status == LJS_HOST && ljs_host_realm(s) == page && !ljs_resume(s, NULL, NULL));
  CHECK(eval(page, "throw new Error('page')", &out) == LJS_THROWN && !strncmp(out.data, "Error: page", 11));
  CHECK(!eval(page, "setTimeout(() => { throw new Error('timer') }, 0); 0", NULL));
  const char *text;
  while ((status = ljs_poll(s, &text)) == LJS_PENDING);
  CHECK(status == LJS_THROWN && !strncmp(text, "Error: timer", 12));
  // Reload the page many times. Its timers end with it.
  size_t most = 0;
  for (int i = 0; i < 60; i++) {
    CHECK(!eval(page, "setInterval(() => bridge('zombie'), 1); var big = new Array(1e5).fill(0).map((_, i) => ({i})); 0", NULL));
    ljs_free(page);
    ljs_gc(s);
    if (ljs_heap_bytes(s) > most) most = ljs_heap_bytes(s);
    CHECK((page = ljs_new_realm(s, "var id = 5")));
  }
  CHECK(most < 32 << 20 && ljs_poll(s, NULL) == LJS_OK);
  CHECK(!eval(page, "id", &out) && is_number(out, 5));
  // ljs_free charges the memory of a realm, and that alone can collect this realm.
  for (int i = 0; i < 60; i++) {
    CHECK(!eval(page, "var big = new Array(1e5).fill(0).map((_, i) => ({i})); 0", NULL));
    ljs_free(page);
    CHECK((page = ljs_new_realm(s, "var id = 5")));
  }
  // A realm that is released while its host call waits.
  ljs_set_host(page, "bridge");
  CHECK(eval(page, "bridge(); id + 1", &out) == LJS_HOST);
  ljs_free(page);
  ljs_gc(s);
  CHECK(!ljs_resume(s, NULL, &out) && is_number(out, 6));
  ljs_gc(s);
  CHECK(!eval(s, "who", &out) && is_text(out, "main"));
  ljs_free(s);

  // The script drops its realms, but something still refers into the first one.
  CHECK(!ljs_compile(&s, "var kept; function make(n) { for (let i = 0; i < n; i++) { let r = createRealm(); r.eval('var o = {n: 1}, f = () => ++o.n'); kept = kept || r.eval('f') } }", NULL));
  ljs_set_realm_host(s, "globalThis");
  CHECK(!ljs_start(s, NULL) && !eval(s, "make(200)", &out));
  ljs_gc(s);
  CHECK(ljs_heap_bytes(s) < 1 << 20);
  CHECK(!eval(s, "kept() + kept()", &out) && is_number(out, 5));
  ljs_free(s);
}

// What a function from new Function taught the realm stays when the function dies.
static void records(void) {
  enum { BLOCKS = 256, SIZE = 4096 };
  static unsigned char *blocks[BLOCKS];
  ljs_value out;
  ljs_script *s = start(
    "var f = new Function('o', 'v', 'return Object.assign(o, {b: v}).b');\n"
    "function renew(n) { f = new Function('o', 'v', 'return Object.assign(o, {b: v}).b + 0 * ' + n) }\n"
    "function heat(n) { let sum = 0; for (let i = 0; i < n; i++) sum += f({a: i}, i); return sum }\n"
    "function merge(n) { let sum = 0; for (let i = 0; i < n; i++) sum += Object.assign({c: i}, {d: i}).d + Object.assign({e: 1, f: 2}, {g: i}).g + Object.assign({h: 1}, {a: i, b: 2}).a; return sum }");
  for (int round = 0; round < 3; round++) {
    CHECK(!eval(s, "heat(3000)", &out) && is_number(out, 4498500));
    // Another text is another function, so the last one dies.
    CHECK(!ljs_call(s, "renew", &NUMBER(round), 1, &out));
    ljs_gc(s);
    // Memory of the size of the table that Object.assign uses. Nothing else writes to it.
    for (int i = 0; i < BLOCKS; i++) memset(blocks[i] = malloc(SIZE), 0x5a, SIZE);
    CHECK(!eval(s, "merge(3000)", &out) && is_number(out, 3 * 4498500));
    int changed = 0;
    for (int i = 0; i < BLOCKS; i++) {
      for (int j = 0; j < SIZE; j++) changed |= blocks[i][j] != 0x5a;
      free(blocks[i]);
    }
    CHECK(!changed);
  }
  ljs_free(s);
}

static void garbage(void) {
  ljs_value out;
  const ljs_value *v;
  ljs_script *s = start(
    "var keep = 'k'.repeat(50);\n"
    "function hold(i) { let o = {i, s: 'local' + i}; let a = [i, 'item' + i];\n"
    "  let r = host('argument' + i, a, new Uint8Array([i & 255, 1])); return o.s + a[1] + r.length + o.i }\n"
    "function waste(n) { let a = null; for (let i = 0; i < n; i++) a = {a: i % 100 ? a : null, s: keep + i, b: [i, i]}; return a.s }\n"
    "function loop(n) { let t = 0; for (let i = 0; i < n; i++) t += host('a' + i, {i}).length; return t }");
  char text[128];
  ljs_value amount = NUMBER(200000);
  for (int i = 0; i < 60; i++) {
    ljs_value n = NUMBER(i);
    CHECK(ljs_call(s, "hold", &n, 1, &out) == LJS_HOST);
    CHECK(!ljs_call(s, "waste", &amount, 1, &out));
    if (i % 10 == 0) ljs_gc(s);
    CHECK(ljs_host_args(s, &v) == 3);
    snprintf(text, sizeof text, "argument%d", i);
    CHECK(is_text(v[0], text));
    snprintf(text, sizeof text, "item%d", i);
    CHECK(is_text(((const ljs_value *)v[1].data)[1], text));
    CHECK(v[2].type == LJS_BYTES && v[2].data[0] == i && v[2].data[1] == 1);
    CHECK(!ljs_resume(s, &STRING("result"), &out));
    snprintf(text, sizeof text, "local%ditem%d6%d", i, i, i);
    CHECK(is_text(out, text));
  }
  // The result of an entry survives a collection.
  CHECK(!eval(s, "['res' + keep.length, ('x'.repeat(400) + keep.length)]", &out));
  ljs_gc(s);
  CHECK(is_text(((const ljs_value *)out.data)[0], "res50") && ((const ljs_value *)out.data)[1].length == 402);

  // So do many joined strings, which the call flattens, and strings in arrays.
  CHECK(eval(s, "{ let part = i => keep + i + keep; host(...Array.from({length: 40}, (_, i) => i % 2 ? [part(i)] : part(i))) }", &out) == LJS_HOST);
  for (int i = 0; i < 5; i++) {
    CHECK(!ljs_call(s, "waste", &amount, 1, NULL));
    ljs_gc(s);
  }
  CHECK(ljs_host_args(s, &v) == 40);
  for (int i = 0; i < 40; i++) {
    const ljs_value *item = i % 2 ? (const void *)v[i].data : v + i;
    CHECK(item->type == LJS_STRING && item->length == (i < 10 ? 101 : 102) && strlen(item->data) == item->length);
    CHECK(atoi(item->data + 50) == i && item->data[item->length - 1] == 'k');
  }
  CHECK(!ljs_resume(s, NULL, NULL));

  ljs_value count = NUMBER(100000);
  char *reply = malloc(1000);
  memset(reply, 'r', 1000);
  int calls = 0, status = ljs_call(s, "loop", &count, 1, &out);
  double begin = now();
  for (; status == LJS_HOST; calls++) {
    ljs_host_args(s, &v);
    CHECK(v[0].type == LJS_STRING && atoi(v[0].data + 1) == calls && v[1].type == LJS_OBJECT);
    status = ljs_resume(s, &(ljs_value){.type = LJS_STRING, .data = reply, .length = 1000}, &out);
  }
  CHECK(!status && calls == 100000 && is_number(out, 1e8));
  printf("  100k host calls with two arguments and a 1 KB result: %.0f ns each\n", (now() - begin) * 10);
  free(reply);

  // Memory must not grow over many entries of each kind.
  size_t first = 0, last = 0;
  for (int round = 0; round < 6; round++) {
    amount = NUMBER(50);
    for (int i = 0; i < 20000; i++) CHECK(!ljs_call(s, "waste", &amount, 1, NULL));
    for (int i = 0; i < 2000; i++) {
      snprintf(text, sizeof text, "(function() { let v = %d; return () => v })()()", i + round * 2000);
      CHECK(!eval(s, text, &out) && is_number(out, i + round * 2000));
    }
    ljs_gc(s);
    last = ljs_heap_bytes(s);
    if (round == 1) first = last;
  }
  printf("  heap after 24k and 72k entries: %zu, %zu bytes\n", first, last);
  CHECK(last < first + (1 << 20));
  ljs_free(s);
}

// An empty array must not keep the cell behind it.
static void neighbors(void) {
  static const char *const forms[] = {"[]", "((...r) => r)()", "none.slice()", "Array.from(none)", "[1, 2].filter(x => x > 2)", "(([...r]) => r)(none)"};
  char text[300];
  for (size_t i = 0; i < sizeof forms / sizeof *forms; i++) {
    ljs_script *s = start("var none = [], kept = []");
    snprintf(text, sizeof text, "(function(n) { for (let i = 0; i < n; i++) { const a = %s; if (i %% 5000 == 0) kept.push(a) } })(200000); 0", forms[i]);
    CHECK(!eval(s, text, NULL));
    ljs_gc(s);
    CHECK(ljs_heap_bytes(s) < 1 << 20);
    ljs_free(s);
  }
}

// Text that a built-in needs for a moment must not stay in the heap.
static void leftovers(void) {
  static const char *const forms[] = {
    "parseFloat(i / 3)", "parseInt(i * 1e30)", "Symbol(i / 3)", "JSON.parse(i / 4)", "new SuppressedError(1, 2, i / 3)",
    "new Error('x').stack",
    "/(\\d)/.exec('xyz' + i) && RegExp.$1", "/(y+)/.exec('x'.repeat(500) + 'y') && RegExp.leftContext + RegExp.$1 + RegExp.$2",
    "date.formatToParts(i * 1e8)", "date.formatRange(i * 1e8, i * 1e8 + 5e9)", "relative.format(i % 99, 'day')",
  };
  char text[300];
  for (size_t i = 0; i < sizeof forms / sizeof *forms; i++) {
#ifdef LJS_NO_INTL
    if (strstr(forms[i], "date.") || strstr(forms[i], "relative.")) continue;
    ljs_script *s = start("var last");
#else
    ljs_script *s = start("var last, date = new Intl.DateTimeFormat('en'), relative = new Intl.RelativeTimeFormat('en')");
#endif
    snprintf(text, sizeof text, "(function(n) { for (let i = 0; i < n; i++) last = %s })(%d); 0", forms[i], strstr(forms[i], "date.") ? 50000 : 200000);
    CHECK(!eval(s, text, NULL));
    ljs_gc(s);
    CHECK(ljs_heap_bytes(s) < 1 << 20);
    ljs_free(s);
  }
  // Failed compilations are slower. The second half must add nothing.
  ljs_script *s = start("var last");
  size_t bytes[2];
  for (int i = 0; i < 2; i++) {
    CHECK(!eval(s, "for (let i = 0; i < 5000; i++) try { new Function('1+') } catch (e) { last = e.stack } 0", NULL));
    ljs_gc(s);
    bytes[i] = ljs_heap_bytes(s);
  }
  CHECK(bytes[1] < bytes[0] + 20000);
  ljs_free(s);
}

static void *watchdog(void *script) {
  usleep(60000);
  ljs_interrupt(script);
  return NULL;
}

// Run SOURCE until the watchdog stops it. Then the realm must still work.
static void endless(ljs_script *s, ljs_script *realm, const char *source) {
  ljs_value out;
  pthread_t t;
  CHECK(!pthread_create(&t, NULL, watchdog, s));
  double begin = now();
  int status = eval(realm, source, &out);
  double time = now() - begin;
  pthread_join(t, NULL);
  if (status != LJS_INTERRUPTED || time > 1000) fprintf(stderr, "%s: %d after %.0f ms\n", source, status, time);
  CHECK(status == LJS_INTERRUPTED && time < 1000);
  CHECK(!eval(realm, "sum(1000)", &out) && is_number(out, 499500));
}

static void interrupts(void) {
  static const char *const sources[] = {
    "for (;;);",
    "while (true) { }",
    "{ let n = 0; do n++; while (n) }",
    "{ let n = 0, m = 0; for (;;) { n = (n + 1) | 0; if (n & 1) m += n; else m ^= n } }",
    "(function f() { let a = [1, 2, 3], t = 0; for (let i = 0;; i++) t += a[i % 3]; })()",
    "(function f() { for (;;) for (let i = 0; i < 1e9; i++) for (let j = 0; j < 3; j++); })()",
    "(function f() { let x = 0.5; while (x) x = Math.sqrt(x) + 1; })()",
    "(function f() { let o = {n: 0}; for (;;) o.n = sum(o.n & 7); })()",
    "(function f() { let o; for (let i = 0;; i++) o = {i, o: null}; })()",
    "(function f() { let s = ''; for (let i = 0;; i++) s = i % 100 ? s + i : ''; })()",
    "(function f() { let a = new Float64Array(64); for (let i = 0;; i = (i + 1) & 63) a[i] += i; })()",
    "(function f(n) { return n < 2 ? n : f(n - 1) + f(n - 2) })(90)",
    "(function f(n) { try { f(n + 1) } catch { } try { f(n + 1) } catch { } })(0)",
    "{ class C { m(n) { return n ? this.m(n - 1) + this.m(n - 1) : 1 } } new C().m(100) }",
    "(function f() { for (;;) try { for (;;); } catch { } finally { ran = 1; continue } })()",
    "for (;;) try { throw 1 } catch { }",
    "for (let x of (function* () { for (;;) yield 1 })());",
    "[1, 2, 3].forEach(() => { for (;;); })",
    "[3, 1, 2].sort(() => { for (;;); })",
    "Array.from({length: 1e9}, (_, i) => i & 1).length",
    "JSON.stringify({toJSON() { for (;;); }})",
    "`${{toString() { for (;;); }}}`",
    "for (let k of new Proxy([1], {get(t, k, r) { for (;;); }}));",
    "/^(a+)+$/.test('a'.repeat(60) + 'b')",
    "/^(?:(\\w+)\\s?)*$/.test('aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa!')",
    "/(?:.*)*(?:.*)*(?:.*)*(?:.*)*=x/.test('\\u0100'.repeat(20000))",
    "(function f() { queueMicrotask(f) })()",
    "(async function f() { for (;;) await 0 })()",
    "Promise.resolve().then(function f() { return Promise.resolve().then(f) })",
    "Function('for (;;);')()",
    "wasm.loop()",
    "wasm.fib(80)",
    "wasm.back(() => { for (;;); })",
    "wasm.back(() => wasm.loop())",
  };
  ljs_value out;
  ljs_script *s = start(
    "var ran = 0; function sum(n) { let t = 0; for (let i = 0; i < n; i++) t += i; return t }\n"
    "var wasm = (() => {\n"
    "  // (import '' 'f' (func)) loop: (loop br 0), fib: recursive, back: calls the import\n"
    "  let f, code = new Uint8Array([0,97,115,109,1,0,0,0, 1,9,2,96,0,0,96,1,127,1,127, 2,6,1,0,1,102,0,0, 3,4,3,0,1,0,\n"
    "    7,21,3,4,108,111,111,112,0,1,3,102,105,98,0,2,4,98,97,99,107,0,3,\n"
    "    10,43,3, 7,0,3,64,12,0,11,11, 28,0,32,0,65,2,72,4,127,32,0,5,32,0,65,1,107,16,2,32,0,65,2,107,16,2,106,11,11, 4,0,16,0,11]);\n"
    "  let {loop, fib, back} = new WebAssembly.Instance(new WebAssembly.Module(code), {'': {f: () => f()}}).exports;\n"
    "  return {loop, fib, back(g) { f = g; back() }} })()");
  CHECK(!eval(s, "wasm.fib(20)", &out) && is_number(out, 6765));
  // Nothing runs, so this has no effect.
  ljs_interrupt(s);
  CHECK(!eval(s, "sum(10)", &out) && is_number(out, 45));
  // Twice, because the second run starts with compiled code.
  for (int round = 0; round < 2; round++)
    for (size_t i = 0; i < sizeof sources / sizeof *sources; i++) endless(s, s, sources[i]);
  CHECK(!eval(s, "ran", &out) && is_number(out, 0));
  CHECK(!eval(s, "wasm.fib(20) + [3, 1, 2].sort().join('')", &out) && is_text(out, "6765123"));

  // Another realm, and a call into it.
  ljs_script *page = ljs_new_realm(s, "function sum(n) { let t = 0; for (let i = 0; i < n; i++) t += i; return t }");
  endless(s, page, "for (;;);");
  char near[200];
  snprintf(near, sizeof near, "var near = Array.from({length: 4096}, (_, i) => (%zu + (i - 2048) * 2 ** 26) * 5e-324)", (size_t)s);
  CHECK(!eval(s, near, NULL));
  // A nested entry stops the outer one too, even if the host resumes it.
  CHECK(eval(s, "try { host(1); ran = 1 } catch { ran = 2 } finally { ran = 3 }", &out) == LJS_HOST);
  CHECK(ljs_call(page, "sum", &NUMBER(3), 1, &out) == LJS_OK);
  pthread_t t;
  CHECK(!pthread_create(&t, NULL, watchdog, s));
  CHECK(eval(page, "for (;;);", &out) == LJS_INTERRUPTED);
  pthread_join(t, NULL);
  // Numbers with the bits of addresses keep the realm that did not start, which has no pool to collect.
  CHECK(ljs_call(page, "sum", &NUMBER(3), 1, &out) == LJS_INTERRUPTED && !ljs_new_realm(s, "1"));
  ljs_gc(s);
  CHECK(ljs_resume(s, &NUMBER(1), &out) == LJS_INTERRUPTED && ljs_resume(s, NULL, &out) == LJS_INVALID);
  CHECK(!eval(s, "ran", &out) && is_number(out, 0));
  // A script that waits for its host.
  CHECK(eval(s, "host(1); ran = 1", &out) == LJS_HOST);
  ljs_interrupt(s);
  CHECK(ljs_resume(s, NULL, &out) == LJS_INTERRUPTED && !eval(s, "ran", &out) && is_number(out, 0));
  // Waits.
  CHECK(!eval(s, "var id = setTimeout(() => {}, 1e8); 0", NULL) && !pthread_create(&t, NULL, watchdog, s));
  CHECK(ljs_run(s, NULL) == LJS_INTERRUPTED);
  pthread_join(t, NULL);
  CHECK(!eval(s, "clearTimeout(id); setTimeout(() => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0), 0); 0", NULL));
  CHECK(!pthread_create(&t, NULL, watchdog, s));
  CHECK(ljs_run(s, NULL) == LJS_INTERRUPTED);
  pthread_join(t, NULL);
  CHECK(!ljs_run(s, NULL));
  // The prelude of a realm, and the main script.
  CHECK(!pthread_create(&t, NULL, watchdog, s));
  CHECK(!ljs_new_realm(s, "for (;;);"));
  pthread_join(t, NULL);
  CHECK(!eval(s, "sum(10)", &out) && is_number(out, 45));
  ljs_free(s);
  CHECK(!ljs_compile(&s, "var before = 1; for (;;);", NULL) && !pthread_create(&t, NULL, watchdog, s));
  CHECK(ljs_start(s, &out) == LJS_INTERRUPTED);
  pthread_join(t, NULL);
  CHECK(!eval(s, "before", &out) && is_number(out, 1));
  ljs_free(s);
}

// The way of omapp-blood: some main scripts on one thread call each other while
// a host call waits. Each gives the host its entry function when it starts.
static void contexts(void) {
  static const char source[] =
    "'use strict'; (() => {\n"
    "  const native = host, entries = {run: script => script.call(entries, 5), n: 3,\n"
    "    send: () => { try { return native('send') } catch (e) { return e.message } finally { globalThis.ran = 1 } },\n"
    "    receive: (text, bytes) => [text + bytes.length], hang: () => { for (;;); }};\n"
    "  native('start', (name, ...args) => entries[name](...args)); globalThis.ready = 1 })()";
  ljs_script *s[2];
  ljs_ref entry[2];
  ljs_value out;
  const ljs_value *v;
  for (int i = 0; i < 2; i++) {
    CHECK(!ljs_compile(&s[i], source, NULL));
    ljs_set_host(s[i], "host");
    CHECK(ljs_start(s[i], &out) == LJS_HOST && ljs_host_args(s[i], &v) == 2 && (entry[i] = ljs_hold(s[i], v + 1)));
    CHECK(!ljs_resume(s[i], NULL, &out) && !eval(s[i], "ready", &out) && is_number(out, 1));
  }
  // Pass a script of the app as a function.
  CHECK(!eval(s[0], "(function (n) { return n + this.n })", &out));
  ljs_ref script = ljs_hold(s[0], &out);
  ljs_value run[] = {TEXT("run"), {.type = LJS_REF, .length = script}};
  CHECK(!ljs_call_ref(s[0], entry[0], run, 2, &out) && is_number(out, 8));
  ljs_drop(s[0], script);
  CHECK(ljs_call_ref(s[0], entry[0], run, 2, &out) == LJS_INVALID);
  // A message, and one that hangs. The host stops all contexts, idle or not.
  ljs_value message[] = {TEXT("receive"), TEXT("hi"), {.type = LJS_BYTES, .data = "abc", .length = 3}};
  for (int both = 0; both < 2; both++) {
    CHECK(ljs_call_ref(s[0], entry[0], &TEXT("send"), 1, &out) == LJS_HOST);
    CHECK(!ljs_call_ref(s[1], entry[1], message, 3, &out) && out.type == LJS_ARRAY && is_text(*(const ljs_value *)out.data, "hi3"));
    pthread_t t;
    CHECK(!pthread_create(&t, NULL, watchdog, s[1]));
    CHECK(ljs_call_ref(s[1], entry[1], &TEXT("hang"), 1, &out) == LJS_INTERRUPTED);
    pthread_join(t, NULL);
    if (both) ljs_interrupt(s[0]);
    int status = ljs_resume(s[0], &(ljs_value){.type = LJS_ERROR, .data = "stopped", .length = 7}, &out);
    CHECK(both ? status == LJS_INTERRUPTED : !status && is_text(out, "stopped"));
    CHECK(!ljs_call_ref(s[1], entry[1], message, 3, &out));
  }
  // Named elements of a window: a proxy below the global object.
  CHECK(!eval(s[0], "Object.setPrototypeOf(globalThis, Object.create(new Proxy({}, {has: (o, k) => k === 'form', get: (o, k) => k + 1})));"
    "form + typeof none", &out) && is_text(out, "form1undefined"));
  CHECK(eval(s[0], "none", &out) == LJS_THROWN && !strncmp(out.data, "ReferenceError", 14));
  CHECK(eval(s[0], "(() => { 'use strict'; none = 1 })()", &out) == LJS_THROWN && !strncmp(out.data, "ReferenceError", 14));
  ljs_free(s[1]);
  ljs_free(s[0]);
}

static int racing;

static void *racer(void *script) {
  while (__atomic_load_n(&racing, __ATOMIC_RELAXED)) ljs_interrupt(script);
  return NULL;
}

// Interrupt at any moment, with realms that come and go.
static void races(void) {
  ljs_value out;
  ljs_script *s = start("function f(n) { let a = []; for (let i = 0; i < n; i++) a.push({i, s: 's' + i}); return a.length }");
  pthread_t t;
  racing = 1;
  CHECK(!pthread_create(&t, NULL, racer, s));
  int stopped = 0, done = 0;
  for (double begin = now(); now() - begin < 1500;) {
    int status = ljs_call(s, "f", &NUMBER(done % 300), 1, &out);
    CHECK(status == LJS_OK || status == LJS_INTERRUPTED);
    if (status) stopped++;
    else CHECK(is_number(out, done % 300));
    done++;
    if (done % 64) continue;
    ljs_script *page = ljs_new_realm(s, "var x = [1, 2, 3].map(n => n * 2)");
    if (page) ljs_free(page);
    ljs_gc(s);
  }
  __atomic_store_n(&racing, 0, __ATOMIC_RELAXED);
  pthread_join(t, NULL);
  CHECK(stopped && !ljs_call(s, "f", &NUMBER(5000), 1, &out) && is_number(out, 5000));
  ljs_free(s);
}

static void *stopper(void *script) {
  for (unsigned i = 1; __atomic_load_n(&racing, __ATOMIC_RELAXED); i = i * 48271u % 0x7fffffff) {
    usleep(i % 1500);
    ljs_interrupt(script);
  }
  return NULL;
}

// Stop code that has calls but no loop. In all tiers only the test of the stack limit sees that.
static void call_stops(void) {
  static const char *const names[] = {"fib", "method", "mixed", "closure"};
  ljs_value out, depth;
  ljs_script *s = start("function fib(n) { return n < 2 ? n : fib(n - 1) + fib(n - 2) }\n"
    "class C { constructor() { this.n = 1 } m(n) { return n ? this.m(n - 1) + this.m(n - 1) : this.n } }\n"
    "var c = new C, id = x => x; function method(n) { return c.m(n) }\n"
    "function mixed(n) { return n ? id(mixed(id(n - 1))) + mixed(n - 1, 0) : 1 }\n"
    "function closure(n) { const f = k => k ? f(k - 1) + f(k - 1) : n; return f(n) }\n"
    "function deep(n) { try { return deep(n + 1) } catch (e) { return e instanceof RangeError ? n : -1 } }");
  CHECK(!ljs_call(s, "deep", &NUMBER(0), 1, &depth) && depth.number > 5000);
  pthread_t t;
  racing = 1;
  CHECK(!pthread_create(&t, NULL, stopper, s));
  for (int i = 0; i < 400; i++) CHECK(ljs_call(s, names[i % 4], &NUMBER(90), 1, &out) == LJS_INTERRUPTED);
  __atomic_store_n(&racing, 0, __ATOMIC_RELAXED);
  pthread_join(t, NULL);
  // Nothing is left of the stops: calls work, and the stack is as deep as before.
  CHECK(!ljs_call(s, "fib", &NUMBER(20), 1, &out) && is_number(out, 6765));
  for (int i = 0; i < 100; i++) CHECK(!ljs_call(s, "deep", &NUMBER(0), 1, &out) && out.number > 5000);
  ljs_free(s);
  // The setup of a realm runs on a stack of its own, and later calls into it do not.
  static const char deep[] = "function deep(n) { try { return deep(n + 1) } catch { return n } } var depth = deep(0); globalThis";
  char source[400];
  snprintf(source, sizeof source, "%s; var page = createRealm(), all = [depth, deep(0), page.eval('depth'), page.eval('deep')(0), deep(0)]", deep);
  CHECK(!ljs_compile(&s, source, NULL));
  ljs_set_realm_host(s, deep);
  CHECK(!ljs_start(s, &out) && !eval(s, "all.every(n => n > 5000)", &out) && out.type == LJS_BOOLEAN && out.number);
  ljs_free(s);
}

#ifndef _WIN32
// A host can handle signals on the stack of the script, where only the memory below sp is free.
static int signals_seen, signaling;
static void on_stack(int number) {
  volatile char room[16384];
  for (size_t i = 0; i < sizeof room; i++) room[i] = 0xa5;
  signals_seen += number != 0;
}

static void *signaler(void *thread) {
  while (__atomic_load_n(&signaling, __ATOMIC_RELAXED)) {
    pthread_kill(*(pthread_t *)thread, SIGUSR1);
    usleep(20);
  }
  return NULL;
}

static void signals(void) {
  ljs_value out;
  ljs_script *s = start(
    "let big = Array.from({length: 20000}, (_, i) => i), text = String(function (k) {\n"
    "  let some = (a, b, c, d, e) => (a ?? 1) + (b ?? 2) + (c ?? 3) + (d ?? 4) + (e ?? 5), most = (a, b) => a - b, rest = (a, ...r) => a + r.length + r[r.length - 1];\n"
    "  function all(a) { return arguments.length + arguments[arguments.length - 1] + a } function loose(a, b, c) { b = c; return this === globalThis && b === undefined ? a : -1 }\n"
    "  class A { constructor(a, b, c) { this.v = c === undefined ? a : b } set w(v) { this.v = v } } class B extends A { constructor(a, b, ...r) { super(a, b); this.r = r.length } }\n"
    "  function fail(n, a) { if (n) return fail(n - 1, a) + 1; throw a }\n"
    "  let sum = 0, o = new A(1);\n"
    // The frame that catches is far above the one that throws.
    "  for (let i = 0; i < k; i++) { let x = i, y = [i], z = 'k' + i; try { fail(3, i) } catch (e) { sum += e - x + y[0] - i + z.length; o.w = i; sum += o.v - i } }\n"
    "  for (let i = 0; i < k; i++) sum += some() + some(i) + some(i, 1, 2) + most(i, 1, 2, 3, 4) + rest(i, 1, 2, 3) + all(i, 5, 6) + loose(i) + new A(i).v + new B(i, 1, 2, 3).r;\n"
    "  for (let i = 0; i < 3; i++) sum += rest(...big) + all(...big) + most(...big) + new B(...big).r + rest.apply(null, big) + Math.max(...big);\n"
    "  sum += [1, 2, 3].map((v, i, a, none) => none === undefined ? v + i : 0).reduce((a, b, i, all, none) => none ? 0 : a + b) + [3, 1, 2].sort((a, b, c) => c ? 0 : a - b)[0];\n"
    "  sum += [..._s('abc')].length + JSON.stringify({a: [1, {b: 2}]}).length + 'a-b-c'.replace(/-/g, m => m + m).length;\n"
    "  return sum }), _s = v => v;\n"
    // New code starts in the interpreter each time and then gets compiled.
    "let round = 0, fresh = k => (0, eval)('(' + text + ')//' + round++)(k), hot = (0, eval)('(' + text + ')');");
  double few, many;
  CHECK(!eval(s, "fresh(3)", &out) && out.type == LJS_NUMBER);
  few = out.number;
  CHECK(!eval(s, "fresh(3000)", &out) && out.type == LJS_NUMBER);
  many = out.number;
  struct sigaction old, action = {.sa_handler = on_stack, .sa_flags = SA_RESTART};
  CHECK(!sigaction(SIGUSR1, &action, &old));
  pthread_t self = pthread_self(), t;
  signaling = 1;
  CHECK(!pthread_create(&t, NULL, signaler, &self));
  for (double begin = now(); now() - begin < 1500;) {
    for (int i = 0; i < 20; i++) CHECK(!eval(s, "fresh(3)", &out) && is_number(out, few));
    CHECK(!eval(s, "fresh(3000)", &out) && is_number(out, many));
    CHECK(!eval(s, "hot(3000)", &out) && is_number(out, many));
  }
  __atomic_store_n(&signaling, 0, __ATOMIC_RELAXED);
  pthread_join(t, NULL);
  sigaction(SIGUSR1, &old, NULL);
  CHECK(signals_seen > 100);
  ljs_free(s);
}
#endif

static void *worker(void *seed) {
  ljs_value out;
  const ljs_value *v;
  ljs_script *s = start("function f(n) { let t = 0; for (let i = 0; i < 100; i++) t += host({a: ['s' + i]}.a[0], n); return t }");
  double id = (double)(intptr_t)seed;
  for (int i = 0; i < 300; i++) {
    ljs_value n = NUMBER(id);
    int status = ljs_call(s, "f", &n, 1, &out);
    while (status == LJS_HOST) {
      CHECK(ljs_host_args(s, &v) == 2 && v[1].number == id);
      status = ljs_resume(s, &NUMBER(id), &out);
    }
    CHECK(!status && is_number(out, id * 100));
  }
  ljs_free(s);
  return NULL;
}

static void threads(void) {
  pthread_t t[4];
  for (intptr_t i = 0; i < 4; i++) CHECK(!pthread_create(t + i, NULL, worker, (void *)(i + 1)));
  for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
}

static void speed(void) {
  ljs_value out, n = NUMBER(1000000);
  ljs_script *s = start("function f(n) { let t = 0; for (let i = 0; i < n; i++) t += host(i); return t } function g(n) { return n }");
  double begin = now();
  int status = ljs_call(s, "f", &n, 1, &out);
  while (status == LJS_HOST) status = ljs_resume(s, &NUMBER(1), &out);
  CHECK(!status && is_number(out, 1e6));
  printf("  host call round trip: %.0f ns\n", (now() - begin));
  begin = now();
  for (int i = 0; i < 1000000; i++) CHECK(!ljs_call(s, "g", &n, 1, &out));
  printf("  ljs_call round trip: %.0f ns\n", (now() - begin));
  ljs_free(s);
}

// Compiled code that leaves after a call must resume behind it.
static void exits(void) {
  // The store calls the runtime for a dictionary object. A collection expires the cached lookup of push.
  ljs_free(start(
    "function after(a, b) { return b.line > a.line }\n"
    "const list = {items: [], gone: 1, last: {line: -1}, add(item) {\n"
    "  if (after(this.last, item)) { this.last = item; this.items.push(item) }\n"
    "  else { this.sorted = false; this.items.push(item) }\n"
    "}};\n"
    "delete list.gone;\n"
    "let line = 0, garbage;\n"
    "for (; line < 5000; line++) list.add({line});\n"
    "for (; line < 7000; line++) { garbage = new Array(10000).fill(line); list.add({line}) }\n"
    "if (list.items.length !== 7000 || list.items.some((item, i) => item.line !== i)) throw new Error('store')"));
  // The constructor changes a prototype that the code of f depends on.
  ljs_free(start(
    "let count = 0; const proto = {m() { return 1 }}; function Receiver() {} Receiver.prototype = proto;\n"
    "const receiver = new Receiver();\n"
    "function Box(v) {\n"
    "  this.v = v; if (++count === 9000) proto.m = function () { return 2 }\n"
    "  try { count += 0 } catch {}\n"
    "}\n"
    "function f(a, v) { return a.m() > 5 || new Box(v) }\n"
    "for (let i = 0; i < 10000; i++) if (f(receiver, i).v !== i) throw new Error('new ' + i)"));
}

// JS that reads a profile or a snapshot.
static const char reader[] =
  "function profile(text) {\n"
  "  const p = JSON.parse(text), nodes = new Map(p.nodes.map(n => [n.id, n])), hits = {};\n"
  "  if (p.samples.length !== p.timeDeltas.length || !p.samples.every(i => nodes.has(i))) return 'samples';\n"
  "  if (!p.nodes.every(n => n.children.every(i => nodes.has(i)))) return 'children';\n"
  "  if (p.nodes.reduce((sum, n) => sum + n.hitCount, 0) !== p.samples.length) return 'hits';\n"
  "  for (const {callFrame: f, hitCount} of p.nodes) hits[`${f.functionName} ${f.url}:${f.lineNumber}:${f.columnNumber}`] = hitCount;\n"
  "  globalThis.hits = hits; globalThis.nodes = p.nodes;\n"
  "  return 'ok';\n"
  "}\n"
  "function snapshot(text) {\n"
  "  const {snapshot: {meta, node_count, edge_count}, nodes, edges, strings} = JSON.parse(text), list = [];\n"
  "  if (nodes.length !== node_count * 7 || edges.length !== edge_count * 3) return 'counts';\n"
  "  for (let i = 0, e = 0; i < nodes.length; i += 7) {\n"
  "    const n = {type: meta.node_types[0][nodes[i]], name: strings[nodes[i + 1]], id: nodes[i + 2], size: nodes[i + 3], edges: [e, e += nodes[i + 4]]};\n"
  "    if (n.type === undefined || n.name === undefined) return 'node ' + i;\n"
  "    list.push(n);\n"
  "  }\n"
  "  if (list.at(-1).edges[1] !== edge_count || new Set(list.map(n => n.id)).size !== node_count) return 'ids';\n"
  "  const seen = new Set([list[0]]);\n"
  "  for (const n of seen) {\n"
  "    const [from, to] = n.edges;\n"
  "    n.to = {};\n"
  "    for (let i = from * 3; i < to * 3; i += 3) {\n"
  "      const type = meta.edge_types[0][edges[i]], target = list[edges[i + 2] / 7];\n"
  "      if (!type || !target) return 'edge ' + i;\n"
  "      n.to[type === 'property' || type === 'internal' ? strings[edges[i + 1]] : type + edges[i + 1]] = target;\n"
  "      seen.add(target);\n"
  "    }\n"
  "  }\n"
  "  if (seen.size !== node_count) return 'lost ' + (node_count - seen.size);\n"
  "  globalThis.list = list; globalThis.roots = list[1].to;\n"
  "  return 'ok';\n"
  "}\n";

static ljs_script *reading(const char *function, char *text, size_t length) {
  ljs_script *s = start(reader);
  ljs_value out, v = {.type = LJS_STRING, .data = text, .length = length};
  CHECK(text && strlen(text) == length && !ljs_call(s, function, &v, 1, &out) && is_text(out, "ok"));
  free(text);
  return s;
}

static void *sampled(void *data) {
  ljs_script *s = start(
    "class Shape { constructor(n) { this.n = n; this.list = [n, 'a' + n] } area() { return this.n * 2 } }\n"
    "function deep(n) { return n ? deep(n - 1) + 1 : 0 }\n"
    "function bad(n) { try { if (n & 1) throw new Error(n); return null.x } catch (e) { return 1 } }\n"
    "async function later(n) { for (let i = 0; i < n; i++) await i; return n }\n"
    "function work() {\n"
    "  let sum = 0;\n"
    "  for (let i = 0; i < 20000; i++) sum += new Shape(i).area() + bad(i);\n"
    "  for (let i = 0; i < 100; i++) sum += deep(300) + host(i);\n"
    "  later(1000);\n"
    "  return [3, 1, 2].sort((a, b) => a - b).map(x => x * 2).join() + JSON.stringify({sum});\n"
    "}\n");
  ljs_value out, one = NUMBER(1);
  size_t length;
  for (int i = 0; i < 4; i++) {
    CHECK(!ljs_profile_start(s, 50));
    int status = ljs_call(s, "work", NULL, 0, &out);
    while (status == LJS_HOST) status = ljs_resume(s, &one, &out);
    CHECK(!status && is_text(out, "2,4,6{\"sum\":400030100}"));
    char *text = ljs_profile_stop(s, &length);
    ljs_free(reading("profile", text, length));
  }
  CHECK(!ljs_profile_start(s, 50) && !eval(s, "deep(100)", &out));
  ljs_free(s);
  return data;
}

// Host memory of live objects gives the script a larger budget until the host returns it.
static void charges(void) {
  ljs_script *s = start("function churn(n) { let k; for (let i = 0; i < n; i++) k = {a: i, b: [i]}; return k.a }");
  ljs_value n = NUMBER(900000);
  size_t used[3];
  for (int i = 0; i < 3; i++) {
    if (i) ljs_charge(s, i == 1 ? 400 << 20 : -(400 << 20));
    ljs_gc(s);
    CHECK(!ljs_call(s, "churn", &n, 1, NULL));
    used[i] = ljs_heap_bytes(s);
  }
  // The check build marks at each 256 KB.
  if (used[0] > 0x100000) CHECK(used[0] < 0x1800000 && used[1] > 0x1800000 && used[2] < 0x1800000);
  ljs_free(s);
}

// A host says where a collection hurts nobody, and its loop gives the free pages back after GC_IDLE_MS.
static void slack(void) {
  ljs_script *s = start(
    "var keep = [], refs = [], log = ''; const registry = new FinalizationRegistry(x => log = x);\n"
    "for (let i = 0; i < 400000; i++) keep.push({i, o: {i}});\n"
    "function churn() { let k; for (let i = 0; i < 100000; i++) k = {a: i, b: [i]}; registry.register({}, 'x'); refs = [new WeakRef({w: 7}), new WeakRef(keep[9])]; return k.a }\n"
    "function test() { let bad = 0; for (let i = 0; i < 400000; i++) if (keep[i].o.i !== i) bad++; return [bad, !refs[0].deref(), refs[1].deref().i, log].join() }");
  ljs_value out;
  ljs_gc(s);
  size_t live = ljs_heap_bytes(s), calls = 0, turns = 0;
  CHECK(!ljs_slack(s) && !ljs_call(s, "churn", NULL, 0, NULL) && !ljs_slack(s));
  while (ljs_heap_bytes(s) < live + live / 3 + 0x100000 && ++calls < 8) CHECK(!ljs_call(s, "churn", NULL, 0, NULL));
  if (getenv("SLACK_TRACE")) printf("live %zu now %zu calls %zu\n", live, ljs_heap_bytes(s), calls);
  // The check build marks during the calls and leaves nothing for the host.
  if (ljs_heap_bytes(s) < live + live / 3) ljs_gc(s);
  else CHECK(ljs_slack(s) && ljs_heap_bytes(s) < live + 0x800000 && !ljs_slack(s));
  for (double due; isfinite(due = ljs_next_event(s)); turns++) {
    CHECK(due <= 5000 && turns < 100);
    if (due) usleep(due * 1000);
    else CHECK(ljs_poll(s, NULL) >= 0);
  }
  if (getenv("SLACK_TRACE")) printf("turns %zu\n", turns);
  CHECK(!ljs_call(s, "test", NULL, 0, &out) && is_text(out, "0,true,9,x"));
  ljs_free(s);
}

// A cell must not get the rest of a longer one that a bin of another size borrowed.
static void mixed_sizes(void) {
  ljs_value out;
  ljs_script *s = start(
    "function garbage() { let k; for (let i = 0; i < 700000; i++) k = {a: i, b: [i]}; return k }"
    "function round(r) { let bad = 0; const kept = []; garbage();"
    "  for (let n = 24; n < 1000; n += 7) kept.push([new Array(n).fill(0).map((_, i) => ({v: i * r})), 'x'.repeat(n * 3 + r) + r, n]);"
    "  for (let j = 0; j < 3; j++) { const e = [];"
    "    for (let n = 20; n < 900; n += 11) { const a = Array.from({length: n}, (_, i) => [i, j]); e.push([a, ('ab' + j).repeat(n), n]) }"
    "    garbage();"
    "    for (const [a, t, n] of e) if (t !== ('ab' + j).repeat(n) || a.some((v, i) => !Array.isArray(v) || v[0] !== i || v[1] !== j)) bad++ }"
    "  for (const [a, t, n] of kept) if (t !== 'x'.repeat(n * 3 + r) + r || a.some((v, i) => v?.v !== i * r)) bad++;"
    "  return bad }");
  for (int i = 0; i < 12; i++) {
    ljs_value r = NUMBER(i);
    CHECK(!ljs_call(s, "round", &r, 1, &out) && is_number(out, 0));
  }
  ljs_free(s);
}

static void profiler(void) {
  static const char code[] =
    "function slow() { const end = Date.now() + 60; let n = 0; while (Date.now() < end) n++; return n }\n"
    "\r/* \xc3\xa9\xf0\x9f\x98\x80 */ function outer() { slow(); slow(); return 1 }\n";
  size_t length;
  ljs_value out;
  ljs_script *s = start("");
  CHECK(!ljs_profile_stop(s, &length) && !ljs_eval(s, "a \"b\".js", code, strlen(code), &out));
#if !defined(__APPLE__) && !defined(_WIN32)
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGPROF);
  pthread_sigmask(SIG_BLOCK, &set, NULL);
  CHECK(ljs_profile_start(s, 0) == LJS_INVALID);
  pthread_sigmask(SIG_UNBLOCK, &set, NULL);
#endif
  int status = ljs_profile_start(s, 0);
#if defined(_WIN32) && defined(__x86_64__)
  // Not possible under emulation
  if (status == LJS_LIMIT) {
    ljs_free(s);
    return;
  }
#endif
  CHECK(!status && ljs_profile_start(s, 0) == LJS_INVALID);
  CHECK(!ljs_call(s, "outer", NULL, 0, &out));
  usleep(20000);
  char *text = ljs_profile_stop(s, &length);
  CHECK(!ljs_profile_stop(s, NULL));
  ljs_script *r = reading("profile", text, length);
  CHECK(!eval(r, "hits['slow a \"b\".js:0:0'] > 10 && hits['(idle) :-1:-1'] > 2 && 'outer a \"b\".js:2:10' in hits && "
    "nodes.find(n => n.callFrame.functionName === 'outer').children.length === 1", &out) && out.type == LJS_BOOLEAN && out.number);
  ljs_free(r);
  // A realm can go away during a profile.
  ljs_script *realm = ljs_new_realm(s, NULL);
  CHECK(!ljs_profile_start(s, 100) && !ljs_eval(realm, "gone.js", code, strlen(code), &out) && !ljs_call(realm, "outer", NULL, 0, &out));
  ljs_free(realm);
  CHECK(!eval(s, "slow()", &out));
  ljs_gc(s);
  text = ljs_profile_stop(s, &length);
  r = reading("profile", text, length);
  CHECK(!eval(r, "Object.keys(hits).some(k => k.startsWith('slow :')) && hits['slow a \"b\".js:0:0'] > 5", &out) && out.number);
  ljs_free(r);
  ljs_free(s);
  pthread_t threads[2];
  for (int i = 0; i < 2; i++) CHECK(!pthread_create(threads + i, NULL, sampled, NULL));
  for (int i = 0; i < 2; i++) CHECK(!pthread_join(threads[i], NULL));
}

static void snapshots(void) {
  ljs_script *s = start(
    "class Item { constructor(i) { this.id = i; this.label = 'item ' + i } }\n"
    "var items = Array.from({length: 1000}, (_, i) => new Item(i));\n"
    "class Vault { #gold; constructor(v) { this.#gold = v } has(o) { return #gold in o } }\n"
    "let secret = {deep: {text: ['n\\u00e9edle', '\\ud83d\\ude00', '\\ud800 \"'].join(' ')}};\n"
    "var wide = {}; for (let i = 0; i < 300; i++) wide['k' + i] = {i};\n"
    "var getter = {get now() { return secret }, 1: [1.5, 2.5]};\n"
    "var closure = (() => { const hidden = {inside: [secret]}; return () => hidden })();\n"
    "var map = new Map([[{key: 1}, {value: 1}]]), bytes = new Uint8Array(100000), again = items, vault = new Vault({coins: [7]});\n"
    "items[5].self = items[5]; function pause() { const local = new Item(-1); host(local); return local.id }");
  size_t length;
  ljs_value out;
  char *text = ljs_heap_snapshot(s, &length);
  ljs_script *r = reading("snapshot", text, length);
#define TRUE(source) CHECK(!eval(r, source, &out) && out.type == LJS_BOOLEAN && out.number)
  TRUE("roots.items.name === 'Array' && roots.items === roots.again && roots.items.size >= 8000");
  TRUE("list.filter(n => n.name === 'Item' && n.type === 'object').length === 1000");
  TRUE("roots.items.to.element7.to.label.name === 'item 7' && roots.items.to.element5.to.self === roots.items.to.element5");
  TRUE("roots.secret.to.deep.to.text.name === 'n\\u00e9edle \\ud83d\\ude00 \\ud800 \"'");
  TRUE("Object.keys(roots.wide.to).filter(k => /^k\\d+$/.test(k)).length === 300");
  TRUE("roots.getter.to.now.type === 'closure' && roots.getter.to[1].name === 'Array'");
  TRUE("roots.closure.type === 'closure' && Object.values(roots.closure.to.context.to).some(n => n.to.inside?.to.element0 === roots.secret)");
  TRUE("Object.entries(roots.vault.to).some(([k, n]) => (k === '#gold' || k === '<symbol>') && n.to.coins?.name === 'Array')");
  TRUE("roots.map.name === 'Map' && list.some(n => n.name === 'ArrayBuffer' && n.size >= 100000) && roots.Item.name === 'Item'");
  TRUE("globalThis.id = roots.secret.id; true");
  // Objects keep their ids. A host call and a second realm keep their objects.
  CHECK(!eval(s, "items = again = null; wide = {}", &out) && ljs_call(s, "pause", NULL, 0, &out) == LJS_HOST);
  text = ljs_heap_snapshot(s, &length);
  ljs_value v = {.type = LJS_STRING, .data = text, .length = length};
  CHECK(text && !ljs_call(r, "snapshot", &v, 1, &out) && is_text(out, "ok"));
  free(text);
  TRUE("roots.secret.id === id && list.filter(n => n.name === 'Item' && n.type === 'object').length === 1");
  CHECK(!ljs_resume(s, NULL, &out) && is_number(out, -1));
  ljs_script *realm = ljs_new_realm(s, "var other = {a: [1, {b: 2}]}");
  text = ljs_heap_snapshot(realm, &length);
  v = (ljs_value){.type = LJS_STRING, .data = text, .length = length};
  CHECK(text && !ljs_call(r, "snapshot", &v, 1, &out) && is_text(out, "ok"));
  free(text);
  TRUE("roots.other.to.a.to.element1.name === 'Object' && !roots.secret");
  ljs_free(r);
  ljs_free(s);
}

static void dates(void) {
  static const char *const cases[][2] = {
    {"Temporal.ZonedDateTime.from('2020-06-01T12:00Z[+05:30]', {offset: 'ignore'}).toString()", "2020-06-01T17:30:00+05:30[+05:30]"},
    {"Temporal.ZonedDateTime.from('2020-06-01T12:00+01:00[+05:30]', {offset: 'ignore'}).toString()", "2020-06-01T12:00:00+05:30[+05:30]"},
    {"['\\u202f', '\\xa0', '\\u3000', '\\ufeff'].map(c => new Date(`Jan${c}5, 2024, 10:05${c}PM${c}GMT`).toISOString() === '2024-01-05T22:05:00.000Z').join()", "true,true,true,true"},
#ifndef LJS_NO_INTL
    {"new Date(0).toLocaleTimeString('en', {timeZone: 'UTC', timeZoneName: 'short'})", "12:00:00 AM UTC"},
    {"new Intl.DateTimeFormat('en', {hour: 'numeric', timeZone: 'UTC'}).formatRange(9 * 36e5, 15 * 36e5)", "9 AM\xe2\x80\x89–\xe2\x80\x89" "3 PM"},
    {"Array.from({length: 12}, (_, i) => new Intl.DateTimeFormat('en', {calendar: 'islamic-civil', month: 'short', timeZone: 'UTC'}).format((i + 0.5) * 29.5 * 864e5)).filter((x, i, a) => a.indexOf(x) === i).length + ''", "12"},
    {"new Intl.DateTimeFormat('en', {calendar: 'hebrew', month: 'narrow', timeZone: 'UTC'}).format(Date.UTC(2023, 5, 1))", "10"},
    {"['megabit-per-second', 'liter-per-minute', 'mile-per-hour'].map(unit => ['short', 'narrow', 'long'].map(unitDisplay => new Intl.NumberFormat('en', {style: 'unit', unit, unitDisplay}).format(5)).join()).join()",
      "5 Mb/s,5Mb/s,5 megabits per second,5 L/min,5L/min,5 liters per minute,5 mph,5mph,5 miles per hour"},
    {"new Intl.NumberFormat('en', {style: 'unit', unit: 'foot-per-minute', unitDisplay: 'long'}).formatToParts(1).map(p => p.type + ':' + p.value).join()", "integer:1,literal: ,unit:foot per minute"},
#endif
  };
  ljs_value out;
  ljs_script *s = start("0");
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
    int same = !eval(s, cases[i][0], &out) && is_text(out, cases[i][1]);
    if (!same) printf("%s: %s\n", cases[i][0], (char *)out.data);
    CHECK(same);
  }
  ljs_free(s);
}

static void intl(void) {
  ljs_value out;
  ljs_script *s = start("0");
#ifdef LJS_NO_INTL
  CHECK(!eval(s, "typeof Intl + (1234.5).toLocaleString() + 'a'.localeCompare('b') + '\\u00e9'.localeCompare('e\\u0301')", &out));
  CHECK(is_text(out, "undefined1234.5-10"));
  CHECK(!eval(s, "Temporal.PlainDate.from('2024-02-29').toLocaleString()", &out) && is_text(out, "2024-02-29"));
  CHECK(!eval(s, "try { Temporal.PlainDate.from('2024-02-29[u-ca=gregory]') } catch (e) { e.name }", &out) && is_text(out, "RangeError"));
  CHECK(!eval(s, "'Intl' in globalThis", &out) && out.type == LJS_BOOLEAN && !out.number);
#else
  const char *german = "new Intl.NumberFormat('de').format(1234.5) + new Intl.DateTimeFormat('de', {month: 'long', timeZone: 'UTC'}).format(0)";
  const char *words = "Array.from(new Intl.Segmenter('zh', {granularity: 'word'}).segment('\xe4\xbb\x8a\xe5\xa4\xa9\xe5\x8e\xbb'), s => s.segment).join('|')";
  CHECK(!eval(s, german, &out) && is_text(out, "1.234,5Januar"));
  ljs_script *realm = ljs_new_realm(s, NULL);
  CHECK(realm);
  CHECK(!eval(realm, german, &out) && is_text(out, "1.234,5Januar"));
  CHECK(!eval(s, words, &out) && is_text(out, "\xe4\xbb\x8a\xe5\xa4\xa9|\xe5\x8e\xbb"));
  CHECK(!eval(s, "['lv', 'sl', 'ka', 'ar', 'ro', 'si', 'fr'].map(l => [[1, 10], [100, 101], [0, 2]].map(r => new Intl.PluralRules(l).selectRange(...r))).join(' ')", &out));
  CHECK(is_text(out, "other,one,other other,few,two one,other,other few,other,zero few,few,few other,other,other other,other,other"));
#endif
  ljs_free(s);
}

int main(int argc, char **argv) {
  static const struct { const char *name; void (*run)(void); } tests[] = {
    {"persistence", persistence}, {"arguments", arguments}, {"results", results}, {"references", references}, {"external", external}, {"iteration", iteration}, {"changes", changes}, {"marks", marks}, {"lazy", lazy}, {"accessors", accessors}, {"fused contexts", fused_contexts}, {"skeletons", skeletons}, {"far marks", far_marks}, {"long runs", long_runs}, {"long texts", long_texts}, {"view species", view_species}, {"many views", many_views}, {"text positions", text_positions}, {"arm exits", arm_exits}, {"large numbers", large_numbers}, {"finalizers", finalizers}, 
#ifndef LJS_CHECK_HEAP
    {"full pools", full_pools},
    {"refills", refills},
#endif
    {"tail sites", tail_sites}, {"new parents", new_parents}, {"handler loops", handler_loops}, {"typed methods", typed_methods}, {"unit blocks", unit_blocks}, {"unit cuts", unit_cuts}, {"shared getters", shared_getters}, {"literals", literals}, {"arrays", arrays}, {"revokers", revokers}, {"ropes", ropes}, {"natives", natives}, {"callbacks", callbacks}, {"inlining", inlining}, {"overflows", overflows}, {"conditions", conditions}, {"echoes", echoes}, {"nesting", nesting}, {"host calls", host_calls},
    {"errors", errors}, {"messages", messages}, {"stacks", stacks}, {"events", events}, {"operations", operations}, {"modules", modules}, {"context", context}, {"imports", imports}, {"shared", shared}, {"shared wasm", shared_wasm}, {"scripts", scripts}, {"debugger", debugger}, {"profiler", profiler}, {"snapshots", snapshots},
    {"wasm", wasm}, {"tables", tables}, {"full code", full_code},
    {"realms", realms}, {"records", records}, {"garbage", garbage}, {"mixed sizes", mixed_sizes}, {"charges", charges}, {"slack", slack}, {"neighbors", neighbors}, {"leftovers", leftovers}, {"interrupts", interrupts}, {"contexts", contexts}, {"races", races}, {"call stops", call_stops},
#ifndef _WIN32
    {"signals", signals},
#endif
    {"threads", threads}, {"speed", speed}, {"dates", dates}, {"intl", intl}, {"exits", exits},
  };
  setbuf(stdout, NULL);
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++) {
    if (argc > 1 && strcmp(argv[1], tests[i].name)) continue;
    printf("%s\n", tests[i].name);
    tests[i].run();
  }
  return 0;
}
