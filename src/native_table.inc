// Entries of the built-in functions by id. An id is the value of a function without Tag.

// First id, last id, entry and flags in the order of the ids. All other ids cannot be called.
// Lnative_method lists the registers of an entry.
.macro native_list row
  .set Lnative_id,0
  \row Error,Error,Lnative_new_error
  \row Object,Object,Lnative_wrap
  \row TypeErr,UriErr,Lnative_new_error
  \row NativeString,NativeString,Lnative_function_text
  \row NativeValue,NativeValue,Lnative_legacy
  \row NativePush,NativePush,Lnative_push
  \row NativeJoin,NativeJoin,Lnative_join
  \row ArrayCtor,ArrayCtor,Lnative_array
  \row NativeOwn,NativeEnumerable,Lnative_own
  \row NativeCall,NativeCall,Lnative_call,KEEP_THIS+KEEP_ARGS+TAIL_CALL
  \row NativeProto,NativeProto,Lnative_is_proto
  \row ArrayMethods,ArrayMethods,Lnative_array_method,KEEP_THIS+KEEP_ARGS
  \row ArrayMethods+1,ArrayMethods+3,Lnative_array_method
  \row ArrayMethods+4,ArrayMethods+4,Lnative_array_method,KEEP_THIS+KEEP_ARGS
  \row ArrayMethods+5,StringMethods-1,Lnative_array_method
  \row StringMethods,StringMethods+15,Lnative_string_method,KEEP_THIS
  \row StringMethods+16,StringMethods+16,Lnative_string_method,KEEP_THIS+KEEP_ARGS
  \row StringMethods+17,StringMethods+63,Lnative_string_method,KEEP_THIS
  \row NativeBind,NativeBind,Lfunction_bind
  \row NativeApply,NativeApply,Lfunction_apply,KEEP_THIS+KEEP_ARGS+TAIL_CALL
  \row NativeObjectText,NativeObjectText,Lobject_text_method
  \row NativeSymbolFor,NativeDescription,Lsymbol_methods
  \row NativeNumberValue,NativeBigText,Lprimitive_methods
  \row NativeNext,NativeThrow,Lgenerator_method
  \row NativeIterator,NativeIterator,Ldispatch_done
  \row NativeTypeThrow,NativeTypeThrow,Lthrow_poison
  \row CollectionMethods,CollectionNext-1,Lcollection_method
  \row CollectionNext,CollectionNext,Lcollection_next
  \row CollectionSpecies,CollectionSpecies,Ldispatch_done
  \row ObjectGroupBy,MapGroupBy,Lnative_group
  \row NativeDeref,NativeDeref,Lweak_deref
  \row NativeDateText,NativeDateTime,Lnative_date
  \row PromiseThen,PromiseResolvers,Lnative_promise
  \row AsyncNext,AsyncThrow,Lnative_async
  \row PromiseAll,PromiseAllSettledKeyed,Lnative_promise
  \row NativeRef+Function,NativeRef+Function,Lnative_new_function
  \row NativeRef+Print,NativeRef+Print,Lnative_print
  \row NativeRef+Is,NativeRef+Is,Lnative_is
  \row NativeRef+Abs,NativeRef+Exp,Lnative_math
  \row NativeRef+ToNumber,NativeRef+ToNumber,Lnative_number
  \row NativeRef+ToString,NativeRef+ToString,Lnative_string
  \row NativeRef+ToBool,NativeRef+ToBool,Lnative_boolean
  \row NativeRef+IsNaN,NativeRef+IsNaN,Lnative_is_nan
  \row NativeRef+IsFinite,NativeRef+IsFinite,Lnative_is_finite
  \row NativeRef+Pow,NativeRef+Pow,Lnative_binary_math
  \row NativeRef+Min,NativeRef+Max,Lnative_minmax
  \row NativeRef+GlobalNaN,NativeRef+GlobalNaN,Lnative_global_nan
  \row NativeRef+GlobalFinite,NativeRef+GlobalFinite,Lnative_global_finite
  \row NativeRef+SymbolFn,NativeRef+SymbolFn,Lnative_symbol
  \row NativeRef+Define,NativeRef+Define,Lnative_define
  \row NativeRef+Eval,NativeRef+Eval,Lnative_eval
  \row NativeRef+Big,NativeRef+Big,Lnative_bigint
  \row NativeRef+DateCtor,NativeRef+DateCtor,Lnative_date_ref
  \row NativeRef+ArrayIs,NativeRef+ArrayIs,Lnative_is_array
  \row NativeRef+ArrayOf,NativeRef+ArrayOf,Lnative_factory
  \row NativeRef+FromChar,NativeRef+FromPoint,Lnative_from_char
  \row NativeRef+ProxyCtor,NativeRef+ProxyCtor,Lnative_needs_new
  \row NativeRef+ProxyRevocable,NativeRef+ProxyRevocable,Lnative_proxy
  \row NativeRef+RegExpCtor,NativeRef+RegExpCtor,Lregexp_native
  \row NativeRef+TypedMethods,NativeRef+ArrayNext-1,Lnative_typed
  \row NativeRef+ArrayNext,NativeRef+ArrayNext,Lnative_array_next
  \row NativeRef+TypedTag,NativeRef+364,Lnative_typed
  \row NativeRef+ArrayFrom,NativeRef+ArrayFrom,Lnative_factory
  \row NativeRef+ViewMethods,NativeRef+BufferMethods-1,Lview_method
  \row NativeRef+BufferMethods,NativeRef+BufferMethods+7,Lnative_buffer
  \row NativeRef+BufferMethods+8,NativeRef+AtomicPause,Lnative_atomic
  \row NativeRef+RegExpExec,NativeRef+RegExpTest,Lnative_regexp,KEEP_THIS+KEEP_ARGS
  \row NativeRef+RegExpText,NativeRef+RegExpReplace,Lnative_regexp
  \row NativeRef+437,NativeRef+437,Lnative_regexp_escape
  \row NativeRef+438,NativeRef+438,Ldispatch_done
  \row NativeRef+RegExpCompile,NativeRef+RegExpCompile,Lnative_regexp_legacy
  \row NativeRef+RegExpAll,NativeRef+RegExpAll,Lnative_regexp
  \row NativeRef+RegExpNext,NativeRef+RegExpNext,Lnative_regexp_next
  \row NativeRef+RegExpInput-1,NativeRef+RegExpInput+13,Lnative_regexp_legacy
  \row NativeRef+StringRaw,NativeRef+StringRaw,Lnative_raw
  \row NativeRef+SetCtor,NativeRef+PromiseCtor,Lnative_needs_new
  \row NativeRef+AggregateCtor,NativeRef+AggregateCtor,Lnative_aggregate
  \row NativeRef+IteratorCtor,NativeRef+IterDispose,Lnative_iterator
  \row NativeRef+ObjectAssign,NativeRef+ObjectDescriptors,Lnative_object_method
  \row NativeRef+JsonParse,NativeRef+JsonIsRaw,Lnative_json
  \row NativeRef+MathBase+7,NativeRef+Clz32,Lnative_math
  \row NativeRef+Atan2,NativeRef+Imul,Lnative_binary_math
  \row NativeRef+Hypot,NativeRef+Hypot,Lnative_hypot
  \row NativeRef+GetProto,NativeRef+OwnSymbols,Lnative_object_unary
  \row NativeRef+Create,NativeRef+Create,Lnative_create
  \row NativeRef+SetProto,NativeRef+SetProto,Lnative_set_proto
  \row NativeRef+Descriptor,NativeRef+HasOwn,Lnative_own_query
  \row NativeRef+DefineMany,NativeRef+DefineMany,Lnative_define_many
  \row NativeRef+IsInteger,NativeRef+IsSafeInteger,Lnative_integer
  \row NativeRef+ParseFloat,NativeRef+ParseFloat,Lnative_parse_float
  \row NativeRef+ParseInt,NativeRef+ParseInt,Lnative_parse_int
  \row NativeRef+Float16View,NativeRef+TypedBase,Lnative_needs_new
  \row NativeRef+TypedOf,NativeRef+TypedFrom,Lnative_typed_static
  \row NativeRef+BufferView,NativeRef+TypedSubarray,Lnative_typed
  \row NativeRef+RefApply,NativeRef+RefApply,Lnative_reflect_apply,TAIL_CALL
  \row NativeRef+RefConstruct,NativeRef+RefSetProto,Lnative_reflect
  \row NativeRef+DateNow,NativeRef+DateLast,Lnative_date_ref
  \row NativeRef+UriEncode,NativeRef+UriUnescape,Lnative_uri
  \row NativeRef+ErrorIs,NativeRef+ErrorStackSet,Lnative_error_method
  \row NativeRef+BytesFromHex,NativeRef+BytesTo64,Lnative_bytes
  \row DisposableCtor,AsyncDisposableCtor,Lthrow_needs_new
  \row SuppressedCtor,SuppressedCtor,Lnative_suppressed
  \row DisposeUse,AsyncDisposeState,Lnative_resource
  \row ArrayFromAsync,ArrayFromAsync,Lnative_factory
  \row BufferImmutable,BufferTransferImmutable,Lbuffer_method
  \row NativeNumberLocale,NativeBigLocale,Lprimitive_methods
  \row NativeObjectLocale,LegacyGetSetter,Lnative_legacy
  \row NumberFixed,NumberPrecision,Lprimitive_methods
  \row MathRandom,MathRandom,Lnative_random
  \row GenFnCtor,AsyncGenFnCtor,Lnative_special_function
  \row NativeHasInstance,NativeHasInstance,Lnative_has_instance
  \row FinalRegister,FinalUnregister,Lfinal_method
  \row NativeRef+ShadowCtor,NativeRef+ShadowCtor,Lthrow_needs_new
  \row ShadowEvaluate,ShadowImport,Lshadow_method
  \row BigIntN,BigUintN,Lbigint_bits
  \row MathHalf,MathHalf,Lmath_half
  \row MathSum,MathSum,Lmath_sum
  \row AsyncIterSelf,AsyncIterSelf,Ldispatch_done
  \row AsyncIterDispose,AsyncIterDispose,Lnative_iter_dispose
  \row AbstractModuleCtor,AbstractModuleCtor,Lthrow_needs_new
  \row AbstractModuleTag,AbstractModuleTag,Lnative_undefined
  \row NativeRef+FinalCtor,NativeRef+FinalCtor,Lthrow_needs_new
  \row WasmModule,WasmException,Lthrow_needs_new
  \row WasmCompileError,WasmRuntimeError,Lnative_new_error
  \row WasmValidate,WasmExports,Lnative_wasm
  \row TmDate,TmEnd-1,Lnative_temporal
#ifndef LJS_NO_INTL
  \row IntlLocale,IntlEnd-1,Lnative_intl
#endif
  \row HostRealm,HostRealm,Lhost_realm
  \row HostScript,HostScript,Lhost_script
  \row HostGC,HostGC,Lhost_gc
  \row SetTimeout,QueueMicrotask,Lhost_timer
  \row AsyncOp,AsyncOp,Lasync_op
  \row PerformanceNow,PerformanceNow,Lhost_timer
  \row StructuredClone,StructuredClone,Lnative_clone
  \row DomException,DomException,Lthrow_needs_new
  \row DomName,DomCode,Ldom_get
#ifdef LJS_TEST262
  \row AgentStart,AgentClock,Lagent_method
#endif
  \row HostCall,HostCall,Lhost_call
  \row HostContext,HostContext,Lhost_context
  \row HostIsProxy,HostIsProxy,Lhost_is_proxy
  \row HostStack,StackSet,Lstack_native
  \row HostClone,HostClone,Lhost_clone
  \row HostDecode,HostDecode,Lhost_decode
  \row HostEncode,HostEncode,Lhost_encode
.endm

.macro native_entry_row first,last,label,flags=0
  .if (\first)<Lnative_id
  .error "native order"
  .endif
  .rept (\first)-Lnative_id
    .long Lthrow_not_callable-Lnative_entries
  .endr
  .rept (\last)-(\first)+1
    .long \label-Lnative_entries
  .endr
  .set Lnative_id,(\last)+1
.endm
.macro native_flags_row first,last,label,flags=0
  .skip (\first)-Lnative_id
  .fill (\last)-(\first)+1,1,\flags
  .set Lnative_id,(\last)+1
.endm
.p2align 2
Lnative_entries:
  native_list native_entry_row
Lnative_flags:
  native_list native_flags_row
.p2align 2
