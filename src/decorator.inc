  js_text Ldecorator_kind,"kind"
  js_text Ldecorator_static,"static"
  js_text Ldecorator_private,"private"
  js_text Ldecorator_access,"access"
  js_text Ldecorator_has,"has"
  js_text Ldecorator_get,"get"
  js_text Ldecorator_set,"set"
  js_text Ldecorator_init,"addInitializer"
  js_text Ldecorator_first,"init"
Ldecorator_types:
  .asciz "method"
  .zero 9
  .asciz "getter"
  .zero 9
  .asciz "setter"
  .zero 9
  .asciz "field"
  .zero 10
  .asciz "class"
  .zero 10
  .asciz "accessor"
.p2align 2

// The result of a member's decorators, which Ldecorated_define consumes.
#define DECORATED_VALUE 0       // method or field initializer
#define DECORATED_TRANSFORMS 8  // [next, function] for the initial value
#define DECORATED_EXTRAS 16     // [next, function] from addInitializer
#define DECORATED_GET 24        // auto-accessor
#define DECORATED_SET 32
#define DECORATED_BACKING 40    // its private name
#define DECORATED_SIZE 48

// Call the decorators of a class or a member. Return the new class or the
// record above. The member is defined later, once all were decorated.
// R holds the current value, field transforms, name and element kind.
Ldecorate:
  mov R,B
  mov D,C
  shrq(D,8)
  mask(C,255)
  st(C,R,24)
  imm(A,0)
  st(A,R,8)
  shlq(D,4)
  mov B,R
  plus(B,32)
  plus(D,B)
  record_cell C,DECORATED_SIZE,KIND_TABLE
  st(A,C,DECORATED_GET)
  st(A,C,DECORATED_SET)
  st(A,C,DECORATED_BACKING)
  keep(C,C)
  keep(A,A)
  keep(B,D)
  ld(C,R,24)
  cmp C,16
  ne 1f
  // A static member can already hide the name of the class.
  ld(A,R,0)
  untag A
  ld(A,A,8)
  ld(A,A,FN_NAME)
  jnz(A,11f)
  addr(A,Lempty)
11:
  imm(D,StrTag)
  bits(A,D)
  st(A,R,16)
  jump Ldecorate_next
1:
  ld(A,R,0)
  untag A
  ld(E,D,8)
  cmp C,8
  lo 2f
  ld(E,D,0)
2:
  st(E,A,HOME_OBJECT)
  ld(B,R,16)
  imm(A,StrTag)
  cmp B,A
  hs 1f
  if_private B,D,1f
  mov A,B
  invoke(Lis_symbol)
  eq 1f
  imm(C,Template)
  invoke(Lunary)
  st(A,R,16)
1:
  ld(C,R,24)
  mask(C,7)
  cmp C,5
  ne Ldecorate_next
  ld(A,R,16)
  invoke(Lauto_pair)
  ld(C,SP,32)
  st(D,C,DECORATED_GET)
  st(G,C,DECORATED_SET)
  st(H,C,DECORATED_BACKING)
Ldecorate_next:
  ld(A,SP,16)
  cmp A,0
  ne 1f
  imm(B,16)
  allocate KIND_UNKNOWN,Lzero_cell
  st(A,SP,16)
1:
  invoke(Lnew_object)
  keep(A,C)
  ld(A,R,24)
  cmp A,16
  ne 1f
  imm(A,4)
  jump 2f
1:
  mask(A,7)
2:
  shlq(A,4)
  addr(B,Ldecorator_types)
  plus(A,B)
  key_value A
  addr(B,Ldecorator_kind)
  invoke(Ladd_property)
  ld(A,R,16)
  if_private A,B,1f
  jump 2f
1:
  cell_ptr A
  ld(A,A,0)
2:
  addr(B,Lname_key)
  invoke(Ladd_property)
  ld(D,R,24)
  cmp D,16
  eq 3f
  literal Tag+2
  cmp D,8
  lo 1f
  plus(A,1)
1:
  addr(B,Ldecorator_static)
  invoke(Ladd_property)
  literal Tag+2
  ld(B,R,16)
  if_private B,D,1f
  jump 2f
1:
  plus(A,1)
2:
  addr(B,Ldecorator_private)
  invoke(Ladd_property)
  invoke(Lnew_object)
  ld(A,R,16)
  addr(B,Ldecorator_has)
  addr(D,Ldecorator_has_entry)
  imm(E,1)
  invoke(Ldecorator_method)
  ld(D,R,24)
  mask(D,7)
  cmp D,2
  eq 2f
  ld(A,R,16)
  addr(B,Ldecorator_get)
  addr(D,Ldecorator_get_entry)
  imm(E,1)
  invoke(Ldecorator_method)
  ld(D,R,24)
  mask(D,7)
  cmp D,2
  lo 1f
2:
  ld(A,R,16)
  addr(B,Ldecorator_set)
  addr(D,Ldecorator_set_entry)
  imm(E,2)
  invoke(Ldecorator_method)
1:
  tag_object A,C
  ld(C,SP,8)
  addr(B,Ldecorator_access)
  invoke(Ladd_property)
3:
  ld(A,SP,32)
  addr(B,Ldecorator_init)
  addr(D,Ldecorator_add)
  imm(E,1)
  invoke(Ldecorator_method)
  untag A
  st(A,SP,40)
  // The context object, then the value for the decorator.
  ld(A,R,0)
  ld(B,R,24)
  mask(B,7)
  cmp B,3
  lo 1f
  imm(A,Tag)
  cmp B,5
  ne 1f
  invoke(Lnew_object)
  ld(D,SP,48)
  ld(A,D,DECORATED_GET)
  addr(B,Ldecorator_get)
  invoke(Ladd_property)
  ld(D,SP,48)
  ld(A,D,DECORATED_SET)
  addr(B,Ldecorator_set)
  invoke(Ladd_property)
  tag_object A,C
1:
  st(A,SP,8)
  addr(A,Ldecorator_threw)
  protect
  ld(D,SP,64)
  ld(A,D,0)
  ld(B,D,8)
  keep(A,B)
  ld(C,SP,64)
  ld(A,SP,72)
  keep(A,A)
  keep(C,C)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(D,0)
  jump 1f
Ldecorator_threw:
  imm(D,1)
1:
  plus(SP,16)
  ld(C,SP,24)
  imm(B,0)
  st(B,C,HOME_OBJECT)
  cmp D,0
  ne Lraise
  imm(B,Tag)
  cmp A,B
  eq Ldecorate_continue
  ld(B,R,24)
  mask(B,7)
  cmp B,5
  ne 2f
  imm(B,ArrTag)
  cmp A,B
  hs 21f
  invoke(Lcallable)
  ne Lthrow_decorator_result
21:
  keep(A,A)
  mov B,A
  addr(A,Ldecorator_get)
  invoke(Ldecorator_part)
  jz(A,3f)
  ld(C,SP,48)
  st(A,C,DECORATED_GET)
3:
  ld(B,SP,0)
  addr(A,Ldecorator_set)
  invoke(Ldecorator_part)
  jz(A,3f)
  ld(C,SP,48)
  st(A,C,DECORATED_SET)
3:
  take(B,C)
  addr(A,Ldecorator_first)
  invoke(Ldecorator_part)
  jz(A,Ldecorate_continue)
  jump 1f
2:
  invoke(Lcallable)
  ne Lthrow_decorator_result
  ld(B,R,24)
  mask(B,7)
  cmp B,3
  hs 1f
  st(A,R,0)
  jump Ldecorate_continue
1:
  keep(A,R)
  imm(B,16)
  allocate KIND_UNKNOWN,Lzero_cell
  take(B,R)
  ld(C,R,8)
  st(C,A,0)
  st(B,A,8)
  st(A,R,8)
Ldecorate_continue:
  ld(B,SP,0)
  plus(B,16)
  ld(D,SP,8)
  st(B,SP,0)
  cmp B,D
  lo Ldecorate_next
  ld(B,SP,16)
  ld(B,B,0)
  ld(C,R,24)
  cmp C,16
  eq 1f
  ld(A,SP,32)
  st(B,A,DECORATED_EXTRAS)
  ld(B,R,0)
  st(B,A,DECORATED_VALUE)
  ld(B,R,8)
  st(B,A,DECORATED_TRANSFORMS)
  jump 2f
1:
  // Class initializers run after the static elements.
  ld(D,SP,8)
  ld(E,D,0)
  imm(C,8+3)
  invoke(Ldecorator_extras)
  ld(A,R,0)
2:
  take(B,D)
  plus(SP,32)
  leave

// A = the record of a decorated member, B = key, C = kind, E = class and
// F = its prototype. The frame of Lclass_member is open.
Ldecorated_define:
  mov R,A
  keep(C,E)
  ld(A,R,DECORATED_VALUE)
  mov D,C
  mask(D,7)
  cmp D,5
  eq 1f
  invoke(Ldecorated_member)
  jump 2f
1:
  invoke(Ldecorated_accessor)
2:
  ld(B,R,DECORATED_TRANSFORMS)
  jz(B,3f)
  st(B,C,32)
3:
  ld(B,R,DECORATED_EXTRAS)
  take(C,E)
  invoke(Ldecorator_extras)
  leave

Ldecorated_member:
  entry
  jump Lclass_member_ready
Ldecorated_accessor:
  entry
  keep(E,F)
  ld(D,R,DECORATED_GET)
  ld(G,R,DECORATED_SET)
  ld(H,R,DECORATED_BACKING)
  mov R,C
  jump Lclass_accessor

// Read an optional function from the result of an accessor decorator.
// In: A = key text, B = object
// Out: A = function, or 0 for undefined
Ldecorator_part:
  entry
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  ne 1f
  imm(A,0)
  leave
1:
  invoke(Lcallable)
  ne Lthrow_decorator_result
  leave

// Record the initializers in list B for a member of kind C in class E.
Ldecorator_extras:
  entry
  mov R,B
  keep(C,E)
1:
  jz(R,2f)
  ld(A,R,8)
  ld(C,SP,0)
  ld(E,SP,8)
  invoke(Ldecorator_record)
  ld(R,R,0)
  jump 1b
2:
  take(C,E)
  leave

// Method initializers precede all fields. Field initializers follow their
// field. Both use the class's normal instance or static initialization list.
Ldecorator_record:
  entry
  keep(E,E)
  mov R,C
  mask(R,8)
  plus(R,6)
  mask(C,7)
  cmp C,3
  lo 1f
  plus(R,1)
1:
  imm(B,0)
  jump Lclass_record

// Add a native method to object C under the name in B.
Ldecorator_method:
  entry
  keep(B,C)
  invoke(Lclass_native)
  take(B,C)
  invoke(Ladd_property)
  leave

// In: A = home object, B = name text, D = entry point, E = arity
// Out: A = strict native method
Lclass_native:
  entry
  mov R,A
  keep(B,B)
  keep(D,E)
  imm(B,64)
  allocate KIND_CODE,Lzero_cell
  take(D,E)
  st(D,A,ENTRY_PC)
  st(E,A,ARITY)
  imm(D,48)
  st(D,A,FRAME_SIZE)
  imm(D,METHOD+STRICT_FN)
  st(D,A,FLAGS)
  take(D,E)
  st(D,A,FN_NAME)
  invoke(Lclosure)
  mov D,A
  untag D
  st(R,D,HOME_OBJECT)
  leave

Ldecorator_has_entry:
  ld(B,K,SELF)
  untag B
  ld(B,B,HOME_OBJECT)
  ld(A,K,FIRST_SLOT)
  imm(C,InOp)
  jump Lbinary
Ldecorator_get_entry:
  ld(A,K,SELF)
  untag A
  ld(A,A,HOME_OBJECT)
  ld(B,K,FIRST_SLOT)
  imm(C,At)
  jump Lbinary
Ldecorator_set_entry:
  entry
  ld(B,K,SELF)
  untag B
  ld(B,B,HOME_OBJECT)
  ld(C,K,FIRST_SLOT)
  ld(A,K,FIRST_SLOT+8)
  invoke(Lset_index_value)
  cmp D,-1
  eq Lthrow_read_only_field
  jump Lreturn_undefined
Ldecorator_add:
  entry
  ld(R,K,SELF)
  untag R
  ld(R,R,HOME_OBJECT)
  cmp R,0
  eq Lthrow_initializer
  ld(A,K,FIRST_SLOT)
  invoke(Lcallable)
  ne Lthrow_value_callback
  imm(B,16)
  allocate KIND_UNKNOWN,Lzero_cell
  ld(B,K,FIRST_SLOT)
  st(B,A,8)
  ld(B,R,8)
  cmp B,0
  ne 1f
  mov B,R
1:
  st(A,B,0)
  st(A,R,8)
  jump Lreturn_undefined
