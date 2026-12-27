# Security

## Trust model

Run only scripts and Wasm modules that you trust. LightJS is not a sandbox: a bug in
the engine or its JIT can give a script access to the memory of the process. To run
code that you do not trust, put it in a separate process with OS limits.

Trusted scripts can handle untrusted data, such as JSON or HTTP headers. The rest of
this page is about that data.

## Hash collisions (HashDoS)

If hashes are predictable, an attacker can choose many keys that land in one bucket.
Each lookup then walks a long chain, and a small input can block the thread.

LightJS has a random 128-bit seed for hashes:

- **Large objects**, also those from `JSON.parse`, always use it for their string keys.
  So do the source spans that `JSON.parse` keeps for a reviver.
- **`Map` and `Set`** always use it for BigInts and fractions. Integers and strings start
  with a faster hash without the seed. When an insert makes a chain of more than about
  16 entries, that map or set changes to seeded hashes for good. So a lookup never walks
  a long chain.
- **Objects and symbols** as keys hash by their address, which input can't choose.

`ljs_compile*` reads the seed from `getentropy` for each main script, and returns
`LJS_LIMIT` if that fails. Realms of one script share the seed, because objects can
move between them. The order of keys does not depend on the seed.

The hash is a fast multiply and xor (`hash_mix` in `src/js_macros.inc`), not a
cryptographic hash. It stops keys that were chosen in advance. It does not promise to
stop an attacker who can learn the seed, for example from many precise timings.

## What the host must do

- **Time:** there is no execution timeout. Call `ljs_interrupt` from another thread.
  Loops, calls, waits and regular expressions test for it, but a long built-in ends first.
- **Regular expressions:** matching can backtrack for exponential time. Avoid patterns
  such as `/^(a+)+$/` on untrusted text.
- **Input size:** limit the size of untrusted data before you pass it to a script.
- **Random numbers:** `Math.random` is not for tokens, keys or passwords.

## Report a vulnerability

Do not open an issue with the details. Contact the maintainer in private. Add a small
script that shows the problem, the CPU and the commit.
