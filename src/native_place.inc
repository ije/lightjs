// Calls that machine code runs in place: first id, last id, the count of arguments of that form on ARM64
// (NO_PLACE if its tiers call the function) and 1 if the object tier of x64 knows them. Ljit_native_place and
// Lflow_is_native test these rows. Each tier has the code for an id: Ljit_call_direct, Lopt_intrinsic and
// Lflow_native. A call with a callback has its own test (Lflow_is_each).
#define NO_PLACE 9
.macro native_place_list row
  \row ArrayCtor,ArrayCtor,0,0
  \row ArrayMethods,ArrayMethods,1,1
  \row ArrayMethods+2,ArrayMethods+2,0,1
  \row ARRAY_METHOD_at,ARRAY_METHOD_at,1,0
  \row ArrayMethods+11,ArrayMethods+11,1,0
  \row StringMethods,StringMethods+STRING_METHOD_at,1,1
  \row CollectionMethods,CollectionMethods+2,NO_PLACE,1
  \row CollectionMethods+8,CollectionMethods+8,NO_PLACE,1
  \row CollectionMethods+16,CollectionMethods+18,NO_PLACE,1
  \row CollectionMethods+24,CollectionMethods+24,NO_PLACE,1
  \row NativeRef+Abs,NativeRef+Exp,1,1
  \row NativeRef+Pow,NativeRef+Pow,2,0
  \row NativeRef+Min,NativeRef+Max,2,1
  \row NativeRef+FromChar,NativeRef+FromChar,1,0
  \row NativeRef+ViewMethods+4,NativeRef+ViewMethods+25,NO_PLACE,1
  \row NativeRef+MathBase+7,NativeRef+Fround-1,NO_PLACE,1
  \row NativeRef+Fround,NativeRef+Fround,1,1
  \row NativeRef+Fround+1,NativeRef+Clz32-1,NO_PLACE,1
  \row NativeRef+Clz32,NativeRef+Clz32,1,1
  \row NativeRef+Imul,NativeRef+Imul,2,1
  \row NativeRef+ParseInt,NativeRef+ParseInt,1,0
.endm
