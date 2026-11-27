# c++ interop (vision and phase 1)

this doc describes the c++ interop direction for virex. virex is meant to be a helper/side language for c++, so c++ interop is a core feature, not an afterthought.

## vision

the long-term goal is zero-glue c++ interop:

- import c++ headers/types/functions directly from virex with minimal ceremony
- generate safe bindings automatically (no hand-written wrapper boilerplate for common cases)
- compile-time checks for binding signatures and type mapping
- same behavior in vm mode and when virex is compiled/emitted to clean c++17
- no runtime dependencies beyond c++17/c stdlib/posix for generated runtime paths

yeah, that is ambitious. we are building it in real slices, not pretending magic already exists.

## phase 1 (practical slice, real now)

phase 1 does **not** magically parse arbitrary c++ headers. it gives a real, explicit binding workflow:

1. describe c++ functions in a binding manifest (`*.vxbind.json`), or scan a simple header annotated with `VIREX_BIND`.
2. `virex bind` generates:
   - c++ native glue that validates args/types and calls your c++ functions through the virex native abi
   - a `.vx` module with `extern fn` declarations you can import/use from virex code
3. generated c++ compiles against virex headers and c++17.

### cli

```bash
# from manifest
./build/virex bind path/to/module.vxbind.json --out-dir out/

# explicit outputs
./build/virex bind path/to/module.vxbind.json --emit-cpp out/mod_vxbind.cpp --emit-vx out/mod_vxbind.vx

# scan a simple annotated header
./build/virex bind --scan-header mymath.hpp --module mymath --out-dir out/ --scan-out out/mymath.vxbind.json
```

generated c++ exposes:

- `std::vector<virex::native_entry> <module>_vxbind_entries()`
- `void register_<module>_vxbind()` (calls `virex::register_native_entries(...)`)

registration example:

```cpp
#include "mymath_vxbind.cpp" // or compile/link it as normal c++

int main() {
    virex::generated::register_mymath_vxbind();
    // ... run virex normally ...
}
```

> note: `.vxc` version 7 stores a native name table, and the loader/vm re-resolve `call_native` slots by name before verification. that survives different registration order, and a binding registered after compilation replaces its unbound stub cleanly. the host still has to register the same native names before running; an unbound extern stays an honest runtime error. older artifacts without the name table keep using their stored ids. version 8 also stores each function's minimum arity so calls with omitted defaults verify correctly; older artifacts treat the minimum as the full arity.

## phase 2 (next, partially started)

- scan simple c++ headers for annotated declarations (`VIREX_BIND`) - basic scanner exists now
- generate manifest/bindings automatically for simple signatures
- better type mapping and struct/opaque handle support
- `.vxc` native name relocation for extern/dynamic bindings (basic version 7/8 support now)
- cleaner integration so users don't wire glue manually

## phase 3 (vision)

- direct header import for constrained c++ subset
- compile-time binding validation and richer type interop
- emit-to-c++ path that inlines/binds without vm-native overhead where possible

## manifest format (phase 1)

```json
{
  "module": "mylib",
  "header": "mylib.hpp",
  "namespace": "mylib",
  "functions": [
    {
      "name": "add",
      "cpp": "mylib::add",
      "virex": "mylib_add",
      "params": [
        { "name": "a", "type": "int" },
        { "name": "b", "type": "int" }
      ],
      "return": "int"
    },
    {
      "name": "download",
      "cpp": "mylib::download",
      "virex": "mylib_download",
      "params": ["string"],
      "return": "bytes",
      "caps": ["net"]
    }
  ]
}
```

`params` accepts plain type strings (names become `arg0`, `arg1`, ...) or objects with `name` and `type`. `caps` / `capabilities` / `cap` may declare one or more of `fs_read`, `fs_write`, `net`, `process`, `env`; generated glue checks the matching runtime capability gate before calling c++.

## supported phase 1 types

- `int` (virex int / c++ `std::int64_t`; the scan also accepts common signed/unsigned int aliases, `size_t`, `short`, and `long` spellings)
- `float` (virex real / c++ `double`)
- `bool` (virex int 0/1 / c++ `bool`)
- `string` (virex string / c++ `std::string`)
- `bytes` (virex string-backed bytes / c++ `std::string` for now; explicit byte-buffer abi can come later)
- `handle` (virex int / c++ `std::int64_t` opaque handle id)
- `void`

## `VIREX_BIND` header scan (simple subset)

the scanner is intentionally dumb but useful. it looks for lines/declarations containing `VIREX_BIND` and tries to parse simple function signatures.

good/simple cases:

```cpp
namespace mymath {

// VIREX_BIND
int64_t add(int64_t a, int64_t b);

// VIREX_BIND caps: net
std::string download(const std::string& url);

}
```

the scanner keeps param names from the header, tracks simple `namespace foo {` blocks, and reads `caps:` / `cap=` from the annotation. generated `.vx` declarations use those names, and generated glue checks the declared capability gates.

current limits:

- no templates, overload resolution, member methods, lambdas, macros hell, or weird preprocessor tricks
- no structs/classes/refs/pointers ownership model yet (except `handle` as an explicit id)
- namespace handling is basic (one plain namespace per line); verify generated manifest/cpp
- if scan skips something, it is being conservative, not clever

`tests/bind/smoke.sh` checks the whole path: scan a header, generate `.vx`/c++ glue, check names/caps, then compile the glue with `-Wall -Wextra -Werror`. it also runs a manifest case covering every supported abi type, so float/handle/bool/bytes/void codegen has to compile clean too.

## `extern fn` (language side)

virex now supports `extern fn` declarations for host/native-provided functions:

```vx
extern fn my_add(a: int, b: int): int;
```

- no body, semicolon terminated
- calls compile to `call_native`
- a wrapper function is also emitted so extern fns can be used as values/imports
- if the native is not registered at runtime, you get a clear runtime error

this is the language-side bridge for bind-generated or hand-registered natives.

## safety notes

- generated bindings validate argument count and types.
- generated bindings do not invent ownership semantics; opaque pointers/struct lifetimes need explicit design.
- sandbox/capability integration should be considered for bindings that touch fs/net/process/env.
- dynamic native registration should happen before compiling/loading code that depends on stable native ids.
- this is phase 1: practical and real, not full c++ interop nirvana.
