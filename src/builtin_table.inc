// Names, IDs and arity of the built-ins.

// Lazily materialize the properties of built-ins used as values.
.macro builtin owner,id,key,arity
  .short \id,\owner
  .byte \arity
  .asciz "\key"
.endm
Lbuiltins:
  builtin 0,DisposableCtor,"DisposableStack",0
  builtin 0,AsyncDisposableCtor,"AsyncDisposableStack",0
  builtin 0,SuppressedCtor,"SuppressedError",3
  builtin 999,DisposeUse,"use",1
  builtin 999,DisposeAdopt,"adopt",2
  builtin 999,DisposeDefer,"defer",1
  builtin 999,DisposeMove,"move",0
  builtin 999,DisposeNow,"dispose",0
  builtin 999,DisposeState,"get disposed",0
  builtin 999,AsyncDisposeUse,"use",1
  builtin 999,AsyncDisposeAdopt,"adopt",2
  builtin 999,AsyncDisposeDefer,"defer",1
  builtin 999,AsyncDisposeMove,"move",0
  builtin 999,AsyncDisposeNow,"disposeAsync",0
  builtin 999,AsyncDisposeState,"get disposed",0
  builtin 0,NativeRef+Function,"Function",1
  builtin 999,GenFnCtor,"GeneratorFunction",1
  builtin 999,AsyncFnCtor,"AsyncFunction",1
  builtin 999,AsyncGenFnCtor,"AsyncGeneratorFunction",1
  builtin 999,NativeHasInstance,"[Symbol.hasInstance]",1
  builtin 999,AsyncIterSelf,"[Symbol.asyncIterator]",0
  builtin 999,AsyncIterDispose,"[Symbol.asyncDispose]",0
  builtin 999,AbstractModuleCtor,"AbstractModuleSource",0
  builtin 999,AbstractModuleTag,"get [Symbol.toStringTag]",0
Lwasm_builtins:
  builtin WasmNamespace,WasmModule,"Module",1
  builtin WasmNamespace,WasmInstance,"Instance",1
  builtin WasmNamespace,WasmMemory,"Memory",1
  builtin WasmNamespace,WasmTable,"Table",1
  builtin WasmNamespace,WasmGlobal,"Global",1
  builtin WasmNamespace,WasmTag,"Tag",1
  builtin WasmNamespace,WasmException,"Exception",2
  builtin WasmNamespace,WasmLinkError,"LinkError",1
  builtin WasmNamespace,WasmCompileError,"CompileError",1
  builtin WasmNamespace,WasmRuntimeError,"RuntimeError",1
  builtin WasmNamespace,WasmValidate,"validate",1
  builtin WasmNamespace,WasmCompile,"compile",1
  builtin WasmNamespace,WasmInstantiate,"instantiate",1
Lwasm_get_exports:
  builtin 999,WasmModuleImports,"imports",1
  builtin 999,WasmModuleExports,"exports",1
  builtin 999,WasmCustomSections,"customSections",2
Lwasm_methods:
  builtin 999,WasmBuffer,"get buffer",0
  builtin 999,WasmGrow,"grow",1
  builtin 999,WasmFixedBuffer,"toFixedLengthBuffer",0
  builtin 999,WasmResizableBuffer,"toResizableBuffer",0
  builtin 999,WasmTableLength,"get length",0
  builtin 999,WasmTableGrow,"grow",1
  builtin 999,WasmTableGet,"get",1
  builtin 999,WasmTableSet,"set",1
  builtin 999,WasmGlobalGet,"get value",0
  builtin 999,WasmGlobalSet,"set value",1
  builtin 999,WasmGlobalValue,"valueOf",0
  builtin 999,WasmExceptionIs,"is",1
  builtin 999,WasmExceptionArg,"getArg",2
  builtin 999,WasmExports,"get exports",0
  builtin 0,NativeRef+Eval,"eval",1
  builtin 0,NativeRef+Print,"print",1
  builtin 0,SetTimeout,"setTimeout",2
  builtin 0,SetInterval,"setInterval",2
  builtin 0,ClearTimeout,"clearTimeout",1
  builtin 0,ClearInterval,"clearInterval",1
  builtin 0,QueueMicrotask,"queueMicrotask",1
  builtin 0,StructuredClone,"structuredClone",1
  builtin 0,DomException,"DOMException",0
  builtin 999,DomName,"get name",0
  builtin 999,DomMessage,"get message",0
  builtin 999,DomCode,"get code",0
  builtin 0,AsyncOp,"op",2
  builtin 999,HostCall,"hostCall",0
  builtin 999,HostContext,"asyncContext",1
  builtin 999,HostIsProxy,"isProxy",1
  builtin 999,HostStack,"stack",1
  builtin 999,HostClone,"clone",1
  builtin 999,HostDecode,"decode",2
  builtin 999,HostEncode,"encode",2
  builtin 999,HostWatchRef,"watchRef",2
  builtin 999,StackGet,"stack",0
  builtin 999,StackSet,"stack",1
  builtin 999,PerformanceNow,"now",0
  builtin 0,NativeRef+IteratorCtor,"Iterator",0
  builtin NativeRef+IteratorCtor,NativeRef+IterFrom,"from",1
  builtin NativeRef+IteratorCtor,NativeRef+IterZip,"zip",1
  builtin NativeRef+IteratorCtor,NativeRef+IterZipKeyed,"zipKeyed",1
  builtin 999,NativeRef+IterDispose,"[Symbol.dispose]",0
  builtin IteratorCtor,NativeRef+IterMap,"map",1
  builtin IteratorCtor,NativeRef+IterFilter,"filter",1
  builtin IteratorCtor,NativeRef+IterTake,"take",1
  builtin IteratorCtor,NativeRef+IterDrop,"drop",1
  builtin IteratorCtor,NativeRef+IterFlatMap,"flatMap",1
  builtin IteratorCtor,NativeRef+IterReduce,"reduce",1
  builtin IteratorCtor,NativeRef+IterToArray,"toArray",0
  builtin IteratorCtor,NativeRef+IterForEach,"forEach",1
  builtin IteratorCtor,NativeRef+IterSome,"some",1
  builtin IteratorCtor,NativeRef+IterEvery,"every",1
  builtin IteratorCtor,NativeRef+IterFind,"find",1
  builtin 999,NativeRef+IterNext,"next",0
  builtin 999,NativeRef+IterReturn,"return",0
  builtin 999,NativeRef+IterWrapNext,"next",0
  builtin 999,NativeRef+IterWrapReturn,"return",0
  builtin 999,NativeRef+IterStringNext,"next",0
  builtin 999,NativeRef+IterString,"[Symbol.iterator]",0
  builtin NativeRef+IteratorCtor,NativeRef+IterConcat,"concat",0
  builtin IteratorCtor,NativeRef+IterJoin,"join",1
  builtin IteratorCtor,NativeRef+IterIncludes,"includes",1
  builtin IteratorCtor,NativeRef+IterChunks,"chunks",1
  builtin IteratorCtor,NativeRef+IterWindows,"windows",1
  builtin 999,NativeRef+IterCtorGetter,"get constructor",0
  builtin 999,NativeRef+IterCtorSetter,"set constructor",1
  builtin 999,NativeRef+IterTagGetter,"get [Symbol.toStringTag]",0
  builtin 999,NativeRef+IterTagSetter,"set [Symbol.toStringTag]",1
  builtin 0,NativeRef+SetCtor,"Set",0
  builtin SetCtor,CollectionMethods+0,"add",1
  builtin SetCtor,CollectionMethods+1,"has",1
  builtin SetCtor,CollectionMethods+2,"delete",1
  builtin SetCtor,CollectionMethods+3,"clear",0
  builtin SetCtor,CollectionMethods+4,"get size",0
  builtin SetCtor,CollectionMethods+5,"forEach",1
  builtin SetCtor,CollectionMethods+6,"values",0
  builtin SetCtor,CollectionMethods+7,"entries",0
  builtin SetCtor,CollectionMethods+8,"union",1
  builtin SetCtor,CollectionMethods+9,"intersection",1
  builtin SetCtor,CollectionMethods+10,"difference",1
  builtin SetCtor,CollectionMethods+11,"symmetricDifference",1
  builtin SetCtor,CollectionMethods+12,"isSubsetOf",1
  builtin SetCtor,CollectionMethods+13,"isSupersetOf",1
  builtin SetCtor,CollectionMethods+14,"isDisjointFrom",1
  builtin 0,NativeRef+MapCtor,"Map",0
  builtin MapCtor,CollectionMethods+16,"set",2
  builtin MapCtor,CollectionMethods+17,"has",1
  builtin MapCtor,CollectionMethods+18,"delete",1
  builtin MapCtor,CollectionMethods+19,"clear",0
  builtin MapCtor,CollectionMethods+20,"get size",0
  builtin MapCtor,CollectionMethods+21,"forEach",1
  builtin MapCtor,CollectionMethods+22,"values",0
  builtin MapCtor,CollectionMethods+23,"entries",0
  builtin MapCtor,CollectionMethods+24,"get",1
  builtin MapCtor,CollectionMethods+25,"keys",0
  builtin MapCtor,CollectionMethods+26,"getOrInsert",2
  builtin MapCtor,CollectionMethods+27,"getOrInsertComputed",2
  builtin NativeRef+MapCtor,MapGroupBy,"groupBy",2
  builtin Object,ObjectGroupBy,"groupBy",2
  builtin 0,NativeRef+WeakSetCtor,"WeakSet",0
  builtin WeakSetCtor,CollectionMethods+32,"add",1
  builtin WeakSetCtor,CollectionMethods+33,"has",1
  builtin WeakSetCtor,CollectionMethods+34,"delete",1
  builtin 0,NativeRef+WeakMapCtor,"WeakMap",0
  builtin 0,NativeRef+WeakRefCtor,"WeakRef",1
  builtin 0,NativeRef+FinalCtor,"FinalizationRegistry",1
  builtin 0,NativeRef+ShadowCtor,"ShadowRealm",0
  builtin ShadowCtor,ShadowEvaluate,"evaluate",1
  builtin ShadowCtor,ShadowImport,"importValue",2
  builtin FinalCtor,FinalRegister,"register",2
  builtin FinalCtor,FinalUnregister,"unregister",1
  builtin 0,NativeRef+PromiseCtor,"Promise",1
  builtin 0,NativeRef+AggregateCtor,"AggregateError",2
  builtin PromiseCtor,PromiseThen,"then",2
  builtin PromiseCtor,PromiseCatch,"catch",1
  builtin PromiseCtor,PromiseFinally,"finally",1
  builtin NativeRef+PromiseCtor,PromiseAll,"all",1
  builtin NativeRef+PromiseCtor,PromiseAllKeyed,"allKeyed",1
  builtin NativeRef+PromiseCtor,PromiseAllSettledKeyed,"allSettledKeyed",1
  builtin NativeRef+PromiseCtor,PromiseAllSettled,"allSettled",1
  builtin NativeRef+PromiseCtor,PromiseAny,"any",1
  builtin NativeRef+PromiseCtor,PromiseRace,"race",1
  builtin NativeRef+PromiseCtor,PromiseTry,"try",1
  builtin NativeRef+PromiseCtor,PromiseResolve,"resolve",1
  builtin NativeRef+PromiseCtor,PromiseReject,"reject",1
  builtin NativeRef+PromiseCtor,PromiseResolvers,"withResolvers",0
  builtin WeakRefCtor,NativeDeref,"deref",0
  builtin WeakMapCtor,CollectionMethods+48,"set",2
  builtin WeakMapCtor,CollectionMethods+49,"has",1
  builtin WeakMapCtor,CollectionMethods+50,"delete",1
  builtin WeakMapCtor,CollectionMethods+56,"get",1
  builtin WeakMapCtor,CollectionMethods+58,"getOrInsert",2
  builtin WeakMapCtor,CollectionMethods+59,"getOrInsertComputed",2
  builtin 0,CollectionNext,"next",0
  builtin 0,CollectionSpecies,"get [Symbol.species]",0
  builtin 0,Object,"Object",1
  builtin 0,ArrayCtor,"Array",1
  builtin 0,NativeRef+BigIntView,"BigInt64Array",3
  builtin 0,NativeRef+Float16View,"Float16Array",3
  builtin 0,NativeRef+ViewMarker,"DataView",1
  builtin 0,NativeRef+BigUintView,"BigUint64Array",3
  builtin 0,NativeRef+576,"Int8Array",3
  builtin 0,NativeRef+Uint8View,"Uint8Array",3
  builtin NativeRef+Uint8View,NativeRef+BytesFromHex,"fromHex",1
  builtin NativeRef+Uint8View,NativeRef+BytesFrom64,"fromBase64",1
  builtin 999,NativeRef+BytesSetHex,"setFromHex",1
  builtin 999,NativeRef+BytesSet64,"setFromBase64",1
  builtin 999,NativeRef+BytesToHex,"toHex",0
  builtin 999,NativeRef+BytesTo64,"toBase64",0
  builtin 0,NativeRef+578,"Uint8ClampedArray",3
  builtin 0,NativeRef+579,"Int16Array",3
  builtin 0,NativeRef+580,"Uint16Array",3
  builtin 0,NativeRef+581,"Int32Array",3
  builtin 0,NativeRef+582,"Uint32Array",3
  builtin 0,NativeRef+583,"Float32Array",3
  builtin 0,NativeRef+584,"Float64Array",3
  builtin 0,NativeRef+585,"ArrayBuffer",1
  builtin 0,NativeRef+SharedMarker,"SharedArrayBuffer",1
  builtin 999,NativeRef+TypedBase,"TypedArray",0
  builtin NativeRef+TypedBase,NativeRef+TypedOf,"of",0
  builtin NativeRef+TypedBase,NativeRef+TypedFrom,"from",1
  builtin NativeRef+BufferMarker,NativeRef+BufferView,"isView",1
  builtin 999,NativeRef+TypedSet,"set",1
  builtin 999,NativeRef+TypedSubarray,"subarray",2
  builtin 999,NativeRef+ArrayNext,"next",0
  builtin 999,NativeRef+TypedTag,"get [Symbol.toStringTag]",0
  builtin 999,NativeRef+TypedLocale,"toLocaleString",0
  builtin 999,NativeRef+361,"get byteLength",0
  builtin 999,NativeRef+362,"get byteOffset",0
  builtin 999,NativeRef+363,"get buffer",0
  builtin 999,NativeRef+364,"get length",0
  builtin 0,Error,"Error",1
  builtin 0,TypeErr,"TypeError",1
  builtin 0,RangeErr,"RangeError",1
  builtin 0,RefErr,"ReferenceError",1
  builtin 0,SyntaxErr,"SyntaxError",1
  builtin 0,UriErr,"URIError",1
  builtin 0,NativeRef+UriEncode,"encodeURI",1
  builtin 0,NativeRef+UriEncodePart,"encodeURIComponent",1
  builtin 0,NativeRef+UriDecode,"decodeURI",1
  builtin 0,NativeRef+UriDecodePart,"decodeURIComponent",1
  builtin 0,NativeRef+UriEscape,"escape",1
  builtin 0,NativeRef+UriUnescape,"unescape",1
  builtin 0,EvalErr,"EvalError",1
  builtin Error,NativeRef+ErrorIs,"isError",1
  builtin 999,NativeRef+ErrorString,"toString",0
  builtin 999,NativeRef+ErrorStackGet,"get stack",0
  builtin 999,NativeRef+ErrorStackSet,"set stack",1
  builtin 0,NativeCall,"call",1
  builtin 0,NativeApply,"apply",2
  builtin 0,NativeBind,"bind",1
  builtin 0,NativeOwn,"hasOwnProperty",1
  builtin 0,NativeEnumerable,"propertyIsEnumerable",1
  builtin 0,NativeProto,"isPrototypeOf",1
  builtin 0,NativeObjectText,"toString",0
  builtin 999,NativeObjectLocale,"toLocaleString",0
  builtin 999,LegacyGetProto,"get __proto__",0
  builtin 999,LegacySetProto,"set __proto__",1
  builtin 999,LegacyDefGetter,"__defineGetter__",2
  builtin 999,LegacyDefSetter,"__defineSetter__",2
  builtin 999,LegacyGetGetter,"__lookupGetter__",1
  builtin 999,LegacyGetSetter,"__lookupSetter__",1
  builtin 0,NativeString,"toString",0
  builtin 0,NativeDateText,"toString",0
  builtin 0,NativeDateValue,"valueOf",0
  builtin 0,NativeDateTime,"getTime",0
  builtin 0,NativeValue,"valueOf",0
  builtin 0,NativeRef+ToNumber,"Number",1
  builtin 0,NativeRef+ToString,"String",1
  builtin 0,NativeRef+ToBool,"Boolean",1
  builtin 0,NativeRef+Big,"BigInt",1
  builtin NativeRef+Big,BigIntN,"asIntN",2
  builtin NativeRef+Big,BigUintN,"asUintN",2
  builtin 0,NativeRef+DateCtor,"Date",7
  builtin NativeRef+DateCtor,NativeRef+DateNow,"now",0
  builtin NativeRef+DateCtor,NativeRef+DateParse,"parse",1
  builtin NativeRef+DateCtor,NativeRef+DateUTC,"UTC",7
Ldate_methods:
  builtin DateCtor,NativeRef+DateGet+0,"getFullYear",0
  builtin DateCtor,NativeRef+DateGet+1,"getUTCFullYear",0
  builtin DateCtor,NativeRef+DateGet+2,"getMonth",0
  builtin DateCtor,NativeRef+DateGet+3,"getUTCMonth",0
  builtin DateCtor,NativeRef+DateGet+4,"getDate",0
  builtin DateCtor,NativeRef+DateGet+5,"getUTCDate",0
  builtin DateCtor,NativeRef+DateGet+6,"getHours",0
  builtin DateCtor,NativeRef+DateGet+7,"getUTCHours",0
  builtin DateCtor,NativeRef+DateGet+8,"getMinutes",0
  builtin DateCtor,NativeRef+DateGet+9,"getUTCMinutes",0
  builtin DateCtor,NativeRef+DateGet+10,"getSeconds",0
  builtin DateCtor,NativeRef+DateGet+11,"getUTCSeconds",0
  builtin DateCtor,NativeRef+DateGet+12,"getMilliseconds",0
  builtin DateCtor,NativeRef+DateGet+13,"getUTCMilliseconds",0
  builtin DateCtor,NativeRef+DateGet+14,"getDay",0
  builtin DateCtor,NativeRef+DateGet+15,"getUTCDay",0
  builtin DateCtor,NativeRef+DateOffset,"getTimezoneOffset",0
  builtin DateCtor,NativeRef+DateSet+0,"setFullYear",3
  builtin DateCtor,NativeRef+DateSet+1,"setUTCFullYear",3
  builtin DateCtor,NativeRef+DateSet+2,"setMonth",2
  builtin DateCtor,NativeRef+DateSet+3,"setUTCMonth",2
  builtin DateCtor,NativeRef+DateSet+4,"setDate",1
  builtin DateCtor,NativeRef+DateSet+5,"setUTCDate",1
  builtin DateCtor,NativeRef+DateSet+6,"setHours",4
  builtin DateCtor,NativeRef+DateSet+7,"setUTCHours",4
  builtin DateCtor,NativeRef+DateSet+8,"setMinutes",3
  builtin DateCtor,NativeRef+DateSet+9,"setUTCMinutes",3
  builtin DateCtor,NativeRef+DateSet+10,"setSeconds",2
  builtin DateCtor,NativeRef+DateSet+11,"setUTCSeconds",2
  builtin DateCtor,NativeRef+DateSet+12,"setMilliseconds",1
  builtin DateCtor,NativeRef+DateSet+13,"setUTCMilliseconds",1
  builtin DateCtor,NativeRef+DateSetTime,"setTime",1
  builtin DateCtor,NativeRef+DateGetYear,"getYear",0
  builtin DateCtor,NativeRef+DateSetYear,"setYear",1
  builtin DateCtor,NativeRef+DateISO,"toISOString",0
  builtin DateCtor,NativeRef+DateRFC,"toUTCString",0
  builtin DateCtor,NativeRef+DateDayString,"toDateString",0
  builtin DateCtor,NativeRef+DateTimeString,"toTimeString",0
  builtin DateCtor,NativeRef+DateLocale,"toLocaleString",0
  builtin DateCtor,NativeRef+DateLocale+1,"toLocaleDateString",0
  builtin DateCtor,NativeRef+DateLocale+2,"toLocaleTimeString",0
  builtin DateCtor,NativeRef+DateJSON,"toJSON",1
  builtin DateCtor,NativeRef+DateInstant,"toTemporalInstant",0
Ldate_methods_end:
  builtin DateCtor,NativeRef+DatePrimitive,"[Symbol.toPrimitive]",1
  builtin 0,NativeNumberValue,"valueOf",0
  builtin 0,NativeBoolValue,"valueOf",0
  builtin 0,NativeBigValue,"valueOf",0
  builtin 0,NativeNumberText,"toString",1
  builtin 999,NativeNumberLocale,"toLocaleString",0
  builtin 999,NumberFixed,"toFixed",1
  builtin 999,NumberExponential,"toExponential",1
  builtin 999,NumberPrecision,"toPrecision",1
  builtin MathObject,MathRandom,"random",0
  builtin MathObject,MathHalf,"f16round",1
  builtin MathObject,MathSum,"sumPrecise",1
  builtin 999,NativeBigLocale,"toLocaleString",0
  builtin 0,NativeBoolText,"toString",0
  builtin 0,NativeBigText,"toString",0
  builtin 0,NativeNext,"next",1
  builtin 0,NativeReturn,"return",1
  builtin 0,NativeThrow,"throw",1
  builtin 0,AsyncNext,"next",1
  builtin 0,AsyncReturn,"return",1
  builtin 0,AsyncThrow,"throw",1
  builtin 0,NativeIterator,"[Symbol.iterator]",0
  builtin 0,NativeTypeThrow,"",0
  builtin 0,NativeRef+SymbolFn,"Symbol",0
  builtin NativeRef+SymbolFn,NativeSymbolFor,"for",1
  builtin NativeRef+SymbolFn,NativeSymbolKey,"keyFor",1
  builtin 0,NativeSymbolValue,"valueOf",0
  builtin 0,NativeSymbolText,"toString",0
  builtin 0,NativeSymbolPrimitive,"[Symbol.toPrimitive]",1
  builtin 0,NativeDescription,"get description",0
  builtin 0,NativeRef+GlobalNaN,"isNaN",1
  builtin 0,NativeRef+GlobalFinite,"isFinite",1
  builtin 0,NativeRef+ProxyCtor,"Proxy",2
  builtin 0,NativeRef+RegExpCtor,"RegExp",2
  builtin NativeRef+RegExpCtor,NativeRef+437,"escape",1
  builtin 65535,NativeRef+438,"get [Symbol.species]",0
  builtin 65535,NativeRef+420,"exec",1
  builtin 65535,NativeRef+421,"test",1
  builtin 65535,NativeRef+422,"toString",0
  builtin 65535,NativeRef+423,"get source",0
  builtin 65535,NativeRef+424,"get flags",0
  builtin 65535,NativeRef+425,"get hasIndices",0
  builtin 65535,NativeRef+426,"get global",0
  builtin 65535,NativeRef+427,"get ignoreCase",0
  builtin 65535,NativeRef+428,"get multiline",0
  builtin 65535,NativeRef+429,"get dotAll",0
  builtin 65535,NativeRef+430,"get unicode",0
  builtin 65535,NativeRef+431,"get unicodeSets",0
  builtin 65535,NativeRef+432,"get sticky",0
  builtin 65535,NativeRef+433,"[Symbol.match]",1
  builtin 65535,NativeRef+434,"[Symbol.search]",1
  builtin 65535,NativeRef+435,"[Symbol.split]",2
  builtin 65535,NativeRef+436,"[Symbol.replace]",2
  builtin 65535,NativeRef+439,"compile",2
  builtin 65535,NativeRef+440,"[Symbol.matchAll]",1
  builtin 65535,NativeRef+441,"next",0
  builtin 65535,NativeRef+442,"set input",1
  builtin 65535,NativeRef+443,"get input",0
  builtin 65535,NativeRef+444,"get lastMatch",0
  builtin 65535,NativeRef+445,"get lastParen",0
  builtin 65535,NativeRef+446,"get leftContext",0
  builtin 65535,NativeRef+447,"get rightContext",0
  builtin 65535,NativeRef+448,"get $1",0
  builtin 65535,NativeRef+449,"get $2",0
  builtin 65535,NativeRef+450,"get $3",0
  builtin 65535,NativeRef+451,"get $4",0
  builtin 65535,NativeRef+452,"get $5",0
  builtin 65535,NativeRef+453,"get $6",0
  builtin 65535,NativeRef+454,"get $7",0
  builtin 65535,NativeRef+455,"get $8",0
  builtin 65535,NativeRef+456,"get $9",0
  builtin NativeRef+ProxyCtor,NativeRef+ProxyRevocable,"revocable",2
  builtin Object,NativeRef+GetProto,"getPrototypeOf",1
  builtin Object,NativeRef+IsExtensible,"isExtensible",1
  builtin Object,NativeRef+Prevent,"preventExtensions",1
  builtin Object,NativeRef+Seal,"seal",1
  builtin Object,NativeRef+Freeze,"freeze",1
  builtin Object,NativeRef+IsSealed,"isSealed",1
  builtin Object,NativeRef+IsFrozen,"isFrozen",1
  builtin Object,NativeRef+Keys,"keys",1
  builtin Object,NativeRef+ObjectAssign,"assign",2
  builtin Object,NativeRef+ObjectValues,"values",1
  builtin Object,NativeRef+ObjectEntries,"entries",1
  builtin Object,NativeRef+ObjectFromEntries,"fromEntries",1
  builtin Object,NativeRef+ObjectDescriptors,"getOwnPropertyDescriptors",1
  builtin 999,NativeRef+JsonParse,"parse",2
  builtin 999,NativeRef+JsonStringify,"stringify",3
  builtin 999,NativeRef+JsonRaw,"rawJSON",1
  builtin 999,NativeRef+JsonIsRaw,"isRawJSON",1
  builtin Object,NativeRef+OwnNames,"getOwnPropertyNames",1
  builtin Object,NativeRef+OwnSymbols,"getOwnPropertySymbols",1
  builtin Object,NativeRef+Create,"create",2
  builtin Object,NativeRef+SetProto,"setPrototypeOf",2
  builtin Object,NativeRef+Descriptor,"getOwnPropertyDescriptor",2
  builtin Object,NativeRef+HasOwn,"hasOwn",2
  builtin Object,NativeRef+DefineMany,"defineProperties",2
  builtin Object,NativeRef+Define,"defineProperty",3
  builtin Object,NativeRef+Is,"is",2
  builtin ArrayCtor,NativeRef+ArrayIs,"isArray",1
  builtin ArrayCtor,NativeRef+ArrayOf,"of",0
  builtin ArrayCtor,NativeRef+ArrayFrom,"from",1
  builtin ArrayCtor,ArrayFromAsync,"fromAsync",1
  builtin 999,BufferImmutable,"get immutable",0
  builtin 999,BufferSliceImmutable,"sliceToImmutable",2
  builtin 999,BufferTransferImmutable,"transferToImmutable",0
  builtin NativeRef+ToNumber,NativeRef+IsNaN,"isNaN",1
  builtin NativeRef+ToNumber,NativeRef+IsFinite,"isFinite",1
  builtin NativeRef+ToNumber,NativeRef+IsInteger,"isInteger",1
  builtin NativeRef+ToNumber,NativeRef+IsSafeInteger,"isSafeInteger",1
  builtin NativeRef+ToNumber,NativeRef+ParseInt,"parseInt",2
  builtin NativeRef+ToNumber,NativeRef+ParseFloat,"parseFloat",1
  builtin NativeRef+ToString,NativeRef+FromChar,"fromCharCode",1
  builtin NativeRef+ToString,NativeRef+FromPoint,"fromCodePoint",1
  builtin NativeRef+ToString,NativeRef+StringRaw,"raw",1
Lmath_methods:
  builtin MathObject,NativeRef+Abs,"abs",1
  builtin MathObject,NativeRef+Sqrt,"sqrt",1
  builtin MathObject,NativeRef+Floor,"floor",1
  builtin MathObject,NativeRef+Ceil,"ceil",1
  builtin MathObject,NativeRef+Trunc,"trunc",1
  builtin MathObject,NativeRef+Round,"round",1
  builtin MathObject,NativeRef+Sin,"sin",1
  builtin MathObject,NativeRef+Cos,"cos",1
  builtin MathObject,NativeRef+Log,"log",1
  builtin MathObject,NativeRef+Exp,"exp",1
  builtin MathObject,NativeRef+Min,"min",2
  builtin MathObject,NativeRef+Max,"max",2
  builtin MathObject,NativeRef+Pow,"pow",2
  builtin MathObject,NativeRef+MathBase+7,"acos",1
  builtin MathObject,NativeRef+MathBase+8,"acosh",1
  builtin MathObject,NativeRef+MathBase+9,"asin",1
  builtin MathObject,NativeRef+MathBase+10,"asinh",1
  builtin MathObject,NativeRef+MathBase+11,"atan",1
  builtin MathObject,NativeRef+MathBase+12,"atanh",1
  builtin MathObject,NativeRef+MathBase+13,"cbrt",1
  builtin MathObject,NativeRef+MathBase+14,"cosh",1
  builtin MathObject,NativeRef+MathBase+15,"expm1",1
  builtin MathObject,NativeRef+MathBase+16,"log10",1
  builtin MathObject,NativeRef+MathBase+17,"log1p",1
  builtin MathObject,NativeRef+MathBase+18,"log2",1
  builtin MathObject,NativeRef+MathBase+19,"sinh",1
  builtin MathObject,NativeRef+MathBase+20,"tan",1
  builtin MathObject,NativeRef+MathBase+21,"tanh",1
  builtin MathObject,NativeRef+Fround,"fround",1
  builtin MathObject,NativeRef+Sign,"sign",1
  builtin MathObject,NativeRef+Clz32,"clz32",1
  builtin MathObject,NativeRef+Atan2,"atan2",2
  builtin MathObject,NativeRef+Imul,"imul",2
  builtin MathObject,NativeRef+Hypot,"hypot",2
  .quad 0
Lreflect_arity:
  .byte 3,2,3,2,2,2,1,2,1,1,1,3,2
  js_text Lglobal_key,"globalThis"
  js_text Lconsole_key,"console"
  js_text Lperformance_key,"performance"
  js_text Lperformance_now,"now"
  js_text Llog_key,"log"
  js_text Lmath_key,"Math"
  js_text Lnan_key,"NaN"
Lnumber_names:
  .asciz "MAX_VALUE","MIN_VALUE","NEGATIVE_INFINITY","EPSILON"
  .asciz "MAX_SAFE_INTEGER","MIN_SAFE_INTEGER","POSITIVE_INFINITY","NaN",""
Lmath_names:
  .asciz "LN10","LN2","LOG10E","LOG2E","SQRT1_2","SQRT2","PI","E",""
.p2align 2
Lnumber_constants:
  .quad 0x7fefffffffffffff,1,0xfff0000000000000,0x3cb0000000000000
  .quad 0x433fffffffffffff,0xc33fffffffffffff,Inf,NaNValue
