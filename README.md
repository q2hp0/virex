# virex

## a new language made from scratch, then used to build a compiler that turns go code into c++

virex is a programming language made from scratch: lexer, parser, bytecode vm, jit, and tools. then the language itself is used to write the compiler under `compiler/`, which turns golang source into c++17.

virex is a small bytecode vm and jit written in c++17 and c. it ships a `.vx` language, a bytecode assembler/disassembler, verifier, mark-sweep gc, mmap-backed heap allocator, binary module format, and a hand-written x86-64 jit.

the jit encodes real x86-64 bytes into executable pages, seals them read-execute, and runs them from the interpreter loop.

the documentation site lives in `site/` and is published to the `gh-pages` branch with github pages. its playground runs in the browser there and calls the real `build/virex` binary when served locally with `python3 tools/site_server.py`.

## build

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

linux/posix needs a c++17 compiler, cmake 3.16+, and `mmap`/`mprotect`. sources are globbed under `src/` and `tests/`, so dropping a file in is enough. `ctest` also runs a bind smoke test that scans a tiny header, generates glue, and compiles it with `-Wall -Wextra -Werror`.

## virex standard library

library code written in virex lives under `stdlib/`, one folder per module with
`src`, `tests`, `docs`, and `examples` inside. the first module is
`stdlib/strings`, `stdlib/lists`, `stdlib/maps`, `stdlib/sorting`,
`stdlib/numbers`, `stdlib/sets`, `stdlib/result`, `stdlib/queues`,
`stdlib/testing`, `stdlib/ranges`, `stdlib/paths`, `stdlib/time`,
`stdlib/text`, `stdlib/pairs`, `stdlib/stats`, `stdlib/validation`,
`stdlib/encoding`, `stdlib/bits`, `stdlib/json`, `stdlib/semver`,
`stdlib/crypto`, `stdlib/units`, `stdlib/geo`, `stdlib/color`, `stdlib/csv`,
`stdlib/toml`, `stdlib/uuid`, `stdlib/duration`, `stdlib/regex` and
`stdlib/glob`; see `stdlib/readme.md` for the layout and import convention.

sanitizer build (good for vm/gc work):

```sh
cmake -S . -B build-asan -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan -j
ASAN_OPTIONS=detect_leaks=1 ./build-asan/virex_tests
```

## quick start

```sh
# .vx source
./build/virex examples/fib.vx
./build/virex examples/loops.vx --no-jit --stats

# raw bytecode assembly
./build/virex examples/hot_loop.vxasm
./build/virex --hot 4 --trace examples/fib.vxasm

# compile to module, then run module
./build/virex examples/lists.vx --emit /tmp/lists.vxc
./build/virex /tmp/lists.vxc

# inspect
./build/virex examples/strings.vx --disasm
./build/virex examples/globals.vx --check
./build/virex examples/lists.vx --analyze
./build/virex examples/lists.vx --emit-asm /tmp/lists.vxasm
```

## cli

| option | meaning |
| --- | --- |
| `lsp` | run the language server over stdin and stdout |
| `bind <manifest>` | generate c++/virex bindings from a manifest |
| `pkg list\|check\|path <name>` | inspect pure-virex modules under `stdlib/` |
| `fmt [--check\|--write] file\|-` | format source or stdin with the same pass as the lsp |
| `--disasm` | print decoded bytecode and exit |
| `--check` | verify the program and exit |
| `--analyze` | print functions, reachability, dead bytes, peephole hints, opcode histogram |
| `--opt` | run peephole optimizer before executing |
| `--debug` | start interactive bytecode debugger |
| `--debug-script file` | run debugger commands from a file (forces interpreter) |
| `--break pc` | add breakpoint before debugger starts |
| `--emit file` | write a `.vxc` module and exit |
| `--emit-asm file` | write reassemblable assembly to a file and exit |
| `--hash` | print sha-256 of canonical module image and exit |
| `--verify file` | check paths against a sha-256 list, `-` reads stdin |
| `--diff a b` | compare two programs instruction by instruction and exit |
| `--patch file` | replace or add functions in target, then run it |
| `--no-jit` | interpreter only |
| `--no-process` | disable process spawning natives |
| `--no-fs-read` | disable filesystem read natives |
| `--no-fs-write` | disable filesystem mutation natives |
| `--no-net` | disable network natives |
| `--no-env` | disable environment mutation and env-reading natives covered by policy |
| `--sandbox` | disable process, fs read/write, net, and env mutation/access covered by policy |
| `--gc-stress` | collect on every allocation |
| `--hot n` | block hit threshold before jit compilation, default 32 |
| `--heap n` | initial heap size in bytes, default 4m |
| `--heap-max n` | maximum heap size in bytes, default 1g |
| `--gc n` | collection threshold in bytes, default 64k |
| `--fuel n` | run at most `n` bytecode instructions, 0 is unlimited |
| `--trace` | print jit compilation events |
| `--stats` | print result, op counts, jit stats, gc stats |
| `--version` | print version and exit |
| `--help` | usage |

args after the source file are passed to the program and available through `args()`. everything after `--` is passed through.

## sandbox and security

sandbox flags are capability gates, not a full os-level sandbox. `--sandbox` disables process spawning, filesystem reads/writes, network access, and env mutation/access covered by policy, but it does not create a jail.

limits and hardening in the current tree include bounded native reads, compressed/decompressed output caps, http body/header caps, verifier stack/code limits, vxc loader caps, vm frame/handler caps, policy gates on many fs/net/env/process natives, and env-gated host info in sys/term natives where covered. still, sandbox is not full isolation: some host info reads, cpu/regex/resource exhaustion, and ungated surfaces may remain depending on program and natives. defaults keep existing behavior.

regex uses posix regex with size caps; there is no hard execution time/step budget yet, so nasty patterns can still be expensive. treat untrusted regex as risky.

## .vx language

`.vx` is a small statically-slotted language that compiles to virex bytecode. it has functions, closures, globals/locals, lists, maps, strings, ints/reals, records with methods, optional type annotations, interfaces, bitwise ops, and normal control flow.

features include: `if/while/do-while/for/match`, `try/catch/throw`, `defer` cleanup on return and unwind, `++`/`--` on variables and place chains, `??=`/`||=`/`&&=` assignment, destructuring, ranges and `obj[start:end]` slices, string/list/map operations, map index reads and writes with `m[k]` (missing keys read as `null`), imports, a fixed native stdlib, and 103 pure-virex stdlib modules under `stdlib/`.

for language details and examples, check `examples/` and tests under `tests/lang`.

## go to c++

virex includes a go-to-c++ compiler under `compiler/` with a header-only runtime. it targets a practical, tested subset of go, with differential tests against the go toolchain.

run from `virex/`:

```sh
./build/virex compiler/main.vx -- <input.go|dir> [-o out.cpp] [--build bin] [--run] [--keep] [--runtime dir]
./build/virex tests/gocpp/check.vx
./build/virex tests/gocpp/pkg.vx
./build/virex tests/gocpp/run.vx -- [case.go]
```

wrapper: `virex/goc`.

supported behavior, deviations, and unsupported areas are documented in `docs/go-to-cpp.md`. don't assume full go compatibility; this is a growing subset with honest gaps.

## module format

`.vxc` and `.vxbc` use the same container (versioned, little-endian). the format carries code, globals, functions, files/lines, member names, struct/type metadata, methods, strings, native names (version 7+), function minimum arity for default parameters (version 8+), and module name. older versions are still readable. see `src/module/` and tests for exact layout details.

## layout

```text
src/
  common/       values, errors, arena, hashmap, bitset, checksum, json
  bytecode/     opcodes, asm/disasm, verifier, cfg, optimizer, stats
  interpreter/  vm loop, profiler, jit state, exceptions/frames
  jit/          x86-64 emitter, hot block compiler, disasm, regalloc
  gc/           object kinds, mark-sweep heap, map/list storage
  memory/       mmap, block allocator, exec pages
  stdlib/       core/strings/containers and native modules
  lang/         .vx lexer/parser/compiler/module loader
  module/       vxc container, encoder, linker, manifest
  diagnostics/  call trace and stack rendering
  debugger/     breakpoints, watchpoints, repl, hexdump
  lsp/          language server
  concurrency/  spinlock, channel, thread pool, scheduler
compiler/       go-to-c++ compiler (.vx) + runtime headers
tests/          c++ tests and gocpp differential/check/pkg suites
examples/       .vx and .vxasm programs
docs/           extra docs
```

## limitations

- x86-64 posix target for jit/exec pages.
- no dynamic native loading.
- gc is stop-the-world and non-moving.
- concurrency is cooperative (one os thread, yield/sleep/channel switch points).
- jit covers supported integer/control-flow/call-return blocks; many dynamic paths stay interpreted.
- sandbox is capability gating, not complete isolation.
- go-to-c++ is a tested subset, not full go; unsupported/unsafe/runtime-magic-heavy areas are documented as unsupported.

## tests

```sh
./build/virex_tests
ctest --test-dir build --output-on-failure
./build/virex tests/gocpp/check.vx
./build/virex tests/gocpp/pkg.vx
```

for full gocpp differential cases:

```sh
./build/virex tests/gocpp/run.vx
```
