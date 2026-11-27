# go to c++

this document describes `goc`, the go to c++ compiler that is written in virex
and runs on the virex vm. it is a separate program under `compiler/`, not a
virex backend. the compiler reads go source, checks it, and writes c++17 that
is built by the host c++ compiler.

the point of the project is twofold: go code gets a small, inspectable path to
native binaries, and the virex language gets a real large program that stresses
its modules, records, maps, exceptions, and text handling.

## goals

- a strict, documented subset of go that grows in milestones
- readable c++ output, not a bytecode dump disguised as c++
- one virex process per compilation, no generated c++ during parsing
- semantic checks before emission where the subset allows them
- differential tests against the real go toolchain for every supported feature
- clear diagnostics with go file positions
- no external dependencies outside c++17, the c++ standard library, and posix

## non goals

- full go compatibility, especially cgo, unsafe, reflection, plugins, and
  build tags
- matching go compiler error text or runtime stack traces byte for byte
- a go module proxy or a replacement for the go command
- optimizing to the level of a production go compiler
- supporting every operating system go supports
- a garbage collector that is as sophisticated as go's

the subset is chosen so that a feature is either supported honestly or rejected
with a diagnostic. silently miscompiling a program is the worst outcome.

## architecture

```
go source
   |
   v
lexer      compiler/lexer.vx      tokens, semicolon insertion
   |
   v
parser     compiler/parser.vx     syntax tree of records
   |
   v
checker    compiler/check.vx      scopes, types, call and assignment checks
   |
   v
emitter    compiler/emit.vx       c++17 text
   |
   v
g++        host compiler          native binary
```

the runtime support lives in `compiler/runtime/gocpp.hpp`. it is header only,
uses c++17, and is included by every emitted file. the runtime owns the pieces
that are awkward to spell in generated code: go style printing, rune and byte
conversions, bounds checks, panics, and later slices and maps.

the compiler itself is split into modules under `compiler/`. virex modules
export every top level function and keep globals private, so helper names carry
a module prefix to avoid collisions in the importer.

| file | role |
| --- | --- |
| `compiler/main.vx` | command line, pipeline, writing output, invoking g++ |
| `compiler/diag.vx` | diagnostic records and formatting |
| `compiler/token.vx` | token record and keyword helpers |
| `compiler/lexer.vx` | scanner with go semicolon insertion |
| `compiler/utf8.vx` | rune encoding and escape helpers |
| `compiler/ast.vx` | node records and constructors |
| `compiler/parser.vx` | recursive descent parser |
| `compiler/gtype.vx` | type records, keys, and c++ spelling |
| `compiler/check.vx` | scope and expression checking |
| `compiler/emit.vx` | c++17 emitter |
| `compiler/runtime/gocpp.hpp` | header only runtime support |

## command line

```sh
# write c++ to stdout
./build/virex compiler/main.vx -- hello.go

# write c++ to a file
./build/virex compiler/main.vx -- hello.go -o hello.cpp

# write c++, build it with g++, and keep the binary
./build/virex compiler/main.vx -- hello.go --build hello

# build and run, keeping the intermediate c++
./build/virex compiler/main.vx -- hello.go --build hello --run --keep
```

flags:

| flag | meaning |
| --- | --- |
| `-o PATH` | write c++ to `PATH` instead of stdout |
| `--build PATH` | compile the emitted c++ with g++ into `PATH` |
| `--run` | run the built binary after `--build` |
| `--keep` | keep the intermediate `.cpp` used by `--build` |
| `--runtime DIR` | directory holding `gocpp.hpp`, default `compiler/runtime` |
| `--dump-tokens` | print the token stream and stop |
| `--dump-ast` | print a short tree summary and stop |
| `--version` | print the compiler version |

without `-o`, `--build` writes `PATH.cpp` beside the binary and deletes it
after a successful build unless `--keep` is present. `--run` requires an
explicit `--build PATH` so the output path stays predictable.

the emitted file includes `"gocpp.hpp"`, so a manual build needs
`-I compiler/runtime`.

## representation decisions

the first versions are deliberately concrete.

| go | c++ |
| --- | --- |
| `int`, `int64` | `std::int64_t` |
| `int32`, `rune` | `std::int32_t` |
| `byte`, `uint8` | `std::uint8_t` |
| `string` | `std::string` |
| `bool` | `bool` |
| `float64` | `double` |
| `float32` | `float` |
| `nil` | `nullptr` |

- user code is emitted inside `namespace gopkg`; the global `main` is a small
  wrapper that calls `gopkg::main`. this keeps go names such as `printf` and
  `exit` away from the c library.
- go identifiers that collide with c++ keywords get a trailing underscore, and
  identifiers containing a double underscore are rewritten once through
  `gt_ident`; joined method names are rewritten as a whole so the join cannot
  introduce a reserved spelling.
- the build command uses `-fwrapv`, because go integer overflow wraps and
  signed overflow in c++ is undefined otherwise.
- the build command uses `-pthread`, because goroutines are host threads and
  the `sync` and channel runtimes use the standard threading primitives.
- call arguments are captured left to right in `auto` temporaries before the
  call, because c++ does not promise go's argument evaluation order.
- every supported function gets a forward declaration, so declaration order in
  go does not matter for calls.
- package globals are emitted before the function bodies in source order. a
  global initializer may call a function because of the forward declarations.
  across packages the linker emits dependencies first, so their globals are
  initialized before the importer's (see m5).
- the checker annotates expression nodes with their go types. the emitter uses
  those annotations for zero values, conversions, and printing.

## go subset by milestone

### m1: scalar core

- `package main`, one source file
- `import "fmt"`, `import "strconv"`, `import "math"`, `import "os"`
- functions with named or unnamed parameters and zero or one result
- `var`, `const`, `:=`, assignment, compound assignment, `++`, `--`
- `int`, `int64`, `int32`, `rune`, `byte`, `uint8`, `string`, `bool`,
  `float64`, `float32`
- decimal, hex, octal, binary, and underscore integer literals
- interpreted and raw string literals, rune literals
- arithmetic, comparison, logical, and bitwise operators
- `if`/`else`, three clause `for`, condition `for`, `for {}`, `break`,
  `continue`, blocks
- `return`
- calls, recursion, forward references
- conversions `int(...)`, `float64(...)`, `string(...)`, `byte(...)`,
  `rune(...)`, and friends
- `fmt.Print`, `fmt.Println`, `fmt.Printf`, `fmt.Sprint`, `fmt.Sprintf`, `fmt.Append`, `fmt.Appendf`, `fmt.Appendln`
- `len(string)`, `panic`
- `strconv.Itoa`
- `math.Sqrt`, `math.Abs`, `math.Floor`, `math.Ceil`, `math.Pow`, constants
  `math.Pi`
- two result calls such as `strconv.Atoi` are represented from m4b on, where
  `error` and multiple assignment exist together
- `os.Args` is not part of m1 because it needs slices

### m2: slices and arrays (implemented)

- `[]T`, `[N]T`, composite literals, indexing, slicing, `len`, `cap`
- a nested literal may elide its type: `[][]int{{1}}`, and for a map element
  `map[string]Point{"a": {1, 2}}`
- `append`, `copy`, `make`, including `append(s, other...)`
- `for ... range` over slices, arrays, strings, and integers (go 1.22+)
- `[]byte` and `[]rune` conversions in both directions
- bounds checks with go style panic messages
- slice headers share storage, so sub-slices and `append` follow go aliasing;
  slicing an array copies because the emitted array is a stack value, which is
  the one honest deviation in this milestone

### m3: structs, methods, interfaces

#### m3a: structs and methods (implemented)

- named struct declarations, including aliases of struct types
- named fields, keyed and positional literals, and zero values for omitted fields
- keyed elements are reordered by field name; mixing keyed and positional
  elements is rejected
- field reads and writes through values, pointers, slice elements, nested
  selectors, and array elements
- pointer receivers and value receivers emitted as free functions
  `Type_Method`, with implicit address or dereference at call sites
- explicit `&` on addressable operands and `*` on pointers, including
  assignment through a dereferenced pointer
- method calls on values, pointers, collection elements, and nested fields
- struct printing through generated `operator<<`; nested structs and
  collections follow go's spacing
- struct definitions are emitted in dependency order, and stream operators are
  declared before any definition body uses them
- diagnostics for undefined fields and methods, bad method arguments, duplicate
  fields, invalid receivers, bad literal keys, and non-addressable `&`

#### m3c: defined types and fmt methods (implemented)

- `type Name Base` for basic, slice, array, map, pointer, and struct base types,
  with conversions in both directions and go assignability rules
- defined types are nominal in the checker: `type A B` does not alias `B`, and
  methods attach to the declared name
- methods on defined basic, slice, array, and map types, including pointer
  receivers that mutate the value in place
- recursive defined types such as `type Tree map[string]Tree`,
  `type Path []Path`, and `type Link *Link`, plus mutual recursion between
  declarations; the emitter wraps them in a nominal c++ struct with a `v`
  member, conversion operators, and `operator<<`
- `fmt` honours `String() string` and `Error() string` with go's precedence
  (`Error` first, string verbs `v`, `s`, `q`, `x`, `X` only), for values,
  pointers, collection elements, and named basic types
- pointers print with go's shape: `<nil>`, `&` before struct/slice/array
  pointees, an address otherwise, and `%p` always prints the address

#### m3b: interfaces and advanced methods

- general interfaces, type assertions, and type switches: implemented in m11
- embedded fields with promoted fields and methods: implemented in m6b
- method values and method expressions (implemented): `x.M` forms a bound
  method value and `T.M` / `(*T).M` form a method expression for user-defined
  methods on named types, including promoted methods from embedded fields and
  pointer embedding. value and pointer receivers follow go addressability and
  method-set rules, and the receiver is evaluated/captured once. interface
  method values and expressions, `error.Error` method values and expressions,
  and method values/expressions for supported standard-library/runtime methods
  are implemented, including `time.Time`, `time.Duration`, `os.FileMode`,
  `sync` package types, and covered methods on types such as `strings.Builder`,
  `strings.Reader`, `bytes.Buffer`, `bytes.Reader`, and `log.Logger` (including
  variadic logging methods and supported `WriteTo` sinks). variadic
  function/method values use the existing slice-packed call convention. coverage
  follows the method signatures and receiver semantics modeled by the compiler;
  additional stdlib method forms may still need explicit handling.
- anonymous struct types used directly as variable or parameter types:
  implemented in m50

### m4: maps and the standard library bridge (implemented)

- `map[K]V` with key literals and `int`, `string`, `bool`, or pointer keys;
  keys must be hashable by the c++ bridge as well as comparable in go
- map composite literals, `make(map[K]V)`, reads, writes, compound writes,
  `++`/`--` on entries, `delete`, `len`, and `range` in sorted key order
- missing-key reads return the zero value without inserting, and `fmt` prints
  map entries in sorted key order, both matching go
- a map is a reference type: copies and value-receiver calls share one storage,
  and the zero map is nil until `make` or a literal allocates it
- `strings`: `Contains`, `HasPrefix`, `HasSuffix`, `Index`, `Compare`, `Join`,
  `Split`, `Fields`, `TrimSpace`, `ToUpper`, `ToLower`, `Repeat`, `Replace`
- `sort`: `Ints`, `Strings`, `Float64s`, `SearchInts`
- `bytes`: `Equal`, `Compare`, `Contains`, `Repeat`
- `path/filepath`: `Join` (variadic), `Clean`, `Base`, `Dir`, `Ext`
- `math/rand`: `Seed`, `Int`, `Intn`, `Float64`
- the bridge lives in `compiler/runtime/gocpp_std.hpp`; go-facing wrappers use
  `std::unordered_map`, `std::sort`, `std::string`, and `<random>` behind stable
  helper names, so emitted code never spells a c++ container directly
- a second wave of wrappers widens the surface without changing emitted names:
  `strings.Count`, `LastIndex`, `Trim`, `TrimLeft`, `TrimRight`, `SplitN`,
  `ReplaceAll`; `bytes.Count`, `LastIndex`; `strconv.FormatBool`, `FormatInt`;
  `path.Join`, `Clean`, `Base`, `Dir`, `Ext`; `unicode/utf8.RuneCountInString`,
  `ValidString`, `RuneLen`; `math/bits.OnesCount64`, `Len64`,
  `TrailingZeros64`, `LeadingZeros64`
- `strings.ToUpper`, `ToLower`, `Fields`, `TrimSpace`, and the `strings.Trim*`
  family are ascii-only; utf-8 case maps and unicode whitespace remain a
  documented gap

#### m4b: error handling and multiple results (implemented)

- multiple results on functions, including three or more values
- a single multiple-result call on the right side of `:=`, `=`, a `var`
  declaration, or `return`; the call runs once and each name takes one
  component, so `a, b := split(x)` and `return split(x)` both work
- `_` discards any component, and tuple results cannot be mixed with other
  operands or passed as one argument
- `error` as a built-in result and variable type, with the zero value `nil`
- `errors.New`, `fmt.Errorf`, `err.Error()`, and `err == nil` / `err != nil`
- a user type with an `Error() string` method, value or pointer receiver, is
  assignable to `error`; a pointer receiver type keeps its pointer identity
- `fmt` prints an error through its message, and `%w` formats like `%v`
- `strconv.Atoi` returns `(int, error)` with go's exact message text, including
  `value out of range` and saturation at `INT64_MAX` / `INT64_MIN`
- comma-ok map reads: `v, ok := m[k]` and `v, ok = m[k]`
- `fmt.Print`, `fmt.Println`, and `fmt.Printf` return `(int, error)` with the
  byte count actually written
- named results, bare `return`, `defer`, and `recover` arrive in m4c below

#### m4c: named results, defer, and recover (implemented)

- named results behave like parameters: they start at the zero value, may be
  assigned in the body, and are returned by a bare `return`
- a blank named result `(_ int)` still enables a bare `return` without
  introducing a variable
- `return` with values assigns the result variables before the deferred calls
  run, so a deferred pointer can still change what the caller sees
- `defer` accepts function, method, package, and builtin calls. the receiver and
  arguments are evaluated immediately; the call runs at function exit in last in
  first out order
- value receivers capture a copy and pointer receivers capture the address. a
  local whose address a deferred call keeps is heap allocated, so the pointer
  stays valid after its block and after the body lambda returns
- `panic` unwinds through deferred calls in every frame and exits with status 2
  and `panic: text` on standard error when nothing recovers
- `recover()` reports the active panic as an `error` and returns `nil` when no
  panic is being handled, when it is called outside a deferred call, or on a
  second call in the same panic
- `defer recover()` does not recover, matching go: recover must be called by the
  deferred function, not be the deferred function itself
- calls that are illegal in statement position, such as `len`, `cap`, `append`,
  `make`, `new`, `min`, `max`, `real`, `imag`, `complex`, conversions,
  parenthesized calls, and function values, are rejected in `defer` before
  emission

#### m5: packages and multiple files (implemented)

- the driver accepts several `.go` files, one or more package directories, or a
  mix of both. `--root DIR` names the module root; without it the driver walks
  up from the first input looking for `go.mod`
- import resolution: `./x` and `../x` always resolve relative to the importing
  package. a module path is resolved through the `module` line of `go.mod`, so
  `example.com/app/util` maps to `<root>/util`. without a `go.mod` an import is
  tried as `<root>/<path>` when that directory exists. anything else is treated
  as a standard library package
- the linker parses every reachable package, flattens the program into one
  synthetic file, and renames each dependency's package level declarations with
  a `p<idx>_<pkg>_` prefix. the entry package keeps its names, including
  `main`. methods keep their own names because the receiver type is already
  unique
- qualified selectors and type names are rewritten to the flat names:
  `util.Point` becomes `p0_util_Point`, and `util.New(1, 2)` becomes
  `p0_util_New(1, 2)`. lexical scopes are tracked, so a local variable that
  shadows an import alias wins
- composite literals of imported types work, including keyed struct literals
  and maps whose values are imported structs
- local imports disappear from the merged file. standard library imports are
  canonicalized to one alias per path, deduplicated, and sorted, so two files
  that import `fmt`, or import one path under two aliases, still produce one
  import
- `func init` is supported. every init function is renamed to a unique name and
  a per package guard variable, appended after that package's other globals,
  calls the package's init functions. c++ static initialization then runs them
  in dependency order, after the package's own variable initializers, which is
  the order go uses
- packages are merged in dependency order, computed by a depth first walk that
  reports `import cycle involving <pkg>`
- importing `package main` is rejected, as is a program without a `main`
  function
- a program with one package, one file, and no `init` bypasses linking
  entirely, so the single file behaviour is unchanged

deviations in this milestone:

- package level variable initialization inside one package follows declaration
  and file order rather than go's dependency analysis. cross package order is
  exact
- dot imports are supported for local packages and for supported standard
  library packages. unqualified exported names, types, constants, and calls are
  resolved with the usual shadowing rules; ambiguous unqualified names are
  rejected. a blank import of a local package is supported and still runs that
  package's initialization; a blank import of a standard library package is
  accepted as a no-op
- `_test.go` files and build constraints are ignored
- diagnostics for a merged program are labelled with the first input path, so a
  reported line number may belong to a different file

#### m6a: expression switch (implemented)

- `switch` with and without a tag, an optional init statement, and any number of
  `case` and `default` clauses
- a `case` may list several expressions; a tagless switch treats each case
  expression as a boolean condition
- `break` leaves the innermost `switch` or loop, so a `switch` nested in a loop
  does not accidentally leave the loop. `continue` always targets the enclosing
  loop
- `fallthrough` transfers control to the next clause, including the default
  clause. the checker rejects it outside a clause body, before the final
  statement of a clause, and in the final clause
- a `default` clause may appear anywhere. the case index is computed first, so
  a case after the default still wins when it matches
- the tag is evaluated exactly once and case expressions are tested left to
  right, stopping at the first match
- a switch whose clauses all terminate and that has a default counts as a
  terminating statement, so it can end a function with results
- lowering is a case index plus guarded blocks rather than a c++ `switch`, so
  go's `break` and `fallthrough` semantics survive nesting

deviations in this milestone:

- a switch tag must be a scalar, string, or pointer. struct and array tags are
  accepted by the checker only when the rest of the subset can compare them,
  which today means they are rejected at the comparison, as with `==`
- `goto` and labeled `break`/`continue` are supported, including labeled `break`/`continue` on `for`, `switch`, and `select`. `goc` does not yet enforce all of go's compile-time restrictions on `goto` jumps (for example jumping over variable declarations or into scopes), so some invalid jump patterns may be rejected later by the c++ compiler rather than with a `goc` diagnostic.

#### m6b: embedded fields (implemented)

- a struct field written without a name embeds its type. the type name becomes
  the field name, so `User{Base: Base{...}}` still works as a keyed literal
- fields of an embedded struct are promoted: `u.ID` reaches `u.Base.ID`, and a
  pointer embedded field is dereferenced exactly where go would dereference it
- promotion is transitive, so `C{B{A{42}}}` exposes `c.N` and `c.Get()`
- methods of embedded types are promoted too, including pointer receiver
  methods on an addressable outer value and on an embedded pointer
- the shallowest match wins. two fields or methods with the same name at the
  same depth are rejected as an ambiguous selector
- embedded fields print as nested braces, which is what go's `%v` does
- the emitted c++ uses the elaborated `struct Base Base;` form when a field name
  equals its type name, so `-Wchanges-meaning` stays clean under `-Werror`

deviations in this milestone:

- promoted methods are found for field promotion, including through embedded
  pointers, which is what lets an embedded pointer contribute pointer-receiver
  methods to the outer value's method set. embedded interfaces are supported in
  m11
- a promoted selector on a nil embedded pointer panics at the field access,
  matching go's fault, but the panic text is goc's own

#### m6c: package visibility (implemented)

- every selector that crosses a package boundary is checked before emission.
  an unexported function, variable, type, method, or keyed struct literal field
  is rejected with a diagnostic naming the declaring package
- a dotted type such as `util.point` is rejected the same way, so an
  unexported type can never appear in an imported signature
- the entry package keeps its unprefixed names, so `main`, `init`, and the
  program's own helpers are untouched
- the single file path is unaffected: visibility is only enforced when more
  than one package is linked

deviations in this milestone:

- embedded fields of an imported struct are promoted by name only when the
  field itself is exported, which matches go, but an unexported embedded type
  from another package cannot be constructed directly. go allows the literal
  through the promoted exported fields only, so the two agree on reads and
  writes while rejecting the direct spelling

### m7: function values and closures (implemented)

- function literals parse as expressions and emit as `std::function` values
- named functions convert to function values, and a declared function can be
  called through a variable of function type
- nil function values compare equal to `nil` and panic on call with a go-style
  message, rather than throwing `std::bad_function_call`
- closures capture by reference. every captured local is lifted into a
  `shared_ptr` cell, so a closure that outlives its declaring frame keeps live
  storage instead of dangling
- captured parameters, receivers, and named results are cell-ized through
  per-signature renames, so `func (p *t) m() func() int { return func() int {
  return p.n } }` is safe
- nested closures re-capture cells by value and alias the pointee inside the
  lambda body, so the inner closure sees the same storage the outer one does
- a literal body gets its own block, so `x := ...` may shadow an outer `x`
  without colliding with the capture alias
- struct fields of function type are callable as methods, including promoted
  fields. a real method with the same name shadows the field, as in go
- a function value prints as `<func>` or `<nil>`, because go prints a code
  address that cannot be reproduced

deviations in this milestone:

- two function values are only compared against `nil`. comparing two non-nil
  function values is rejected, which matches go's rule that function values are
  not comparable except to `nil`
- a closure that captures a variable which is later reassigned sees the new
  value, as go does, but the shared cell adds one indirection per access. that
  is invisible in output and only measurable in generated code size

#### m7b: go 1.22 loop semantics (implemented)

- `range` loops already bound a fresh variable per iteration, so a closure
  appended inside the loop captures that iteration's value
- classic `for i := ...; ...; ...` loops now do the same when `i` is captured:
  the loop variable becomes a per-iteration cell, the init value is copied into
  it, and the post statement copies the final value back before advancing
- `continue` and `break` preserve the per-iteration copy, and a multi-assignment
  post such as `i, j = i+1, j-1` evaluates every right side before any left
  side is written
- a loop variable that is not captured keeps the plain c++ loop form, so the
  common case does not pay for cells

deviations in this milestone:

- the copy-back step is observable only through a closure that mutates the loop
  variable. go's exact ordering of the post statement and the copy is matched
  for the forms the checker accepts

### m8: wider standard library (implemented)

the bridge keeps growing along the surface real programs use. every helper is
pure c++17 over the standard library, with no external dependency.

- `sort.Slice`, `sort.SliceStable`, `sort.SliceIsSorted`, and `sort.Search`
  take a function value. the sort path permutes indices and then moves elements
  through the slice header, so a `less` callback reads the original positions
  and slice views keep their offset
- `strings` adds `Map`, `IndexFunc`, `FieldsFunc`, `ContainsRune`, `IndexByte`,
  `IndexRune`, `LastIndexByte`, `TrimPrefix`, `TrimSuffix`, `ContainsAny`,
  `SplitAfter`, and `SplitAfterN`. the rune functions decode utf-8, so multi-byte
  input maps and indexes by rune, not by byte
- `strconv` adds `ParseInt`, `ParseUint`, `FormatUint`, `ParseBool`,
  `ParseFloat`, and `QuoteRune`. base inference for `0x`, `0b`, `0o`, and a
  leading zero follows go, including `_` separators and the exact
  `invalid syntax` and `value out of range` messages
- `math` adds `Round`, `Log10`, `Log2`, `Cbrt`, `Signbit`, `Copysign`,
  `Remainder`, and `Dim`. a constant `-0.0` folds to zero, as go's constant
  arithmetic requires, so `math.Copysign(2, -0.0)` returns positive two
- `bytes` adds `Split`, `Join`, `Fields`, `TrimSpace`, and `Index`
- `rand` adds `Perm` and `Shuffle`. `Shuffle` runs the caller's swap function
  for each fisher-yates step, so the observable swap sequence matches the go
  source
- slices of `bool` compile: `Slice::operator[]` uses `decltype(auto)` so it
  accepts `std::vector<bool>` proxies, and the sort path no longer depends on
  `data()`

deviations in this milestone:

- `rand` cannot reproduce go's generator. a case that seeds and then prints
  random numbers will differ; tests assert structural properties instead
- `strconv.ParseFloat` uses the host `strtod`, which rounds identically for the
  values the subset accepts but may differ on hexadecimal float syntax, which
  is rejected

#### m9: host i/o, time, and encoding (implemented)

- `os` gains `ReadFile`, `WriteFile`, `Mkdir`, `MkdirAll`, `Remove`,
  `RemoveAll`, `Rename`, `Getwd`, `Chdir`, `TempDir`, and `os.Args`. the
  generated `main` records `argc`/`argv` before `gopkg::main` runs
- syscall errors use go's lower case `op path: reason` text. `MkdirAll`
  creates missing parents and treats an existing directory as success, while
  `RemoveAll` returns success for a path that does not exist
- `time` gains `Sleep` and the duration constants `Nanosecond` through `Hour`.
  durations are nanoseconds, so `time.Sleep(100 * time.Millisecond)` works
- `unicode` gains `IsLetter`, `IsDigit`, `IsSpace`, `IsUpper`, `IsLower`,
  `IsPunct`, `IsControl`, `IsPrint`, `ToUpper`, `ToLower`, and `ToTitle`
- `encoding/hex` gains `EncodeToString`, `DecodeString`, `EncodedLen`, and
  `DecodedLen`, with go's `invalid byte` and `odd length` messages
- `encoding/base64` supports `StdEncoding`, `URLEncoding`, `RawStdEncoding`,
  and `RawURLEncoding` with `EncodeToString`, `DecodeString`, `EncodedLen`,
  and `DecodedLen`
- `crypto/sha256.Sum256` is a from-scratch fips 180-4 implementation and
  `hash/crc32.ChecksumIEEE` uses the reflected ieee polynomial. neither needs
  an external library
- `strings` gains `EqualFold`, `ToTitle`, `Cut`, `CutPrefix`, and `CutSuffix`
- `fmt` formats `[]byte` and `[N]byte` with `%x`, `%X`, `%s`, and `%q`, so a
  checksum prints the same way it does in go

deviations in this milestone:

- `os` covers the file and directory calls a command line tool needs, but not
  `File` handles, `Stat`/`FileInfo`, `WalkDir`, or file modes beyond the create
  permission passed to `WriteFile` and `Mkdir`
- `unicode` classifies ascii and latin-1 exactly. a rune outside those ranges
  is not reported as a letter or digit, where go consults the full unicode
  tables
- `time.Now` and a `time.Time` value are not implemented, so only durations
  and sleeping are in the subset. `time.Duration` is represented as `int64`
- `encoding/base64` rejects newlines like go's decoder does not: go skips
  `\r` and `\n`, and so does this implementation, but other whitespace is an
  error in both

### m9b: the goc runner (implemented)

`tools/goc.vx` is a small runner written in virex. it builds the requested go
files through `compiler/main.vx`, runs the resulting binary with the caller's
arguments, forwards stdout, stderr, and the exit status, and removes the
temporary build directory unless `-o` or `--keep` asks to keep it.

```sh
./build/virex tools/goc.vx -- main.go -- arg1 arg2
./build/virex tools/goc.vx -- ./cmd/tool -o /tmp/tool
```

flags are `-o PATH`, `--root DIR`, `--runtime DIR`, `--keep`, `--virex PATH`,
and `--compiler PATH`. keeping the runner in virex means the toolchain has one
language to build and one place to change.

#### m9c: more host helpers (implemented)

- `os` adds `Hostname`, `UserHomeDir`, `UserCacheDir`, `UserConfigDir`,
  `Executable`, `Getpid`, `Getppid`, `Getuid`, `Geteuid`, `Getgid`, `Getegid`,
  `Getpagesize`, `Setenv`, `Unsetenv`, and `Environ`. an invalid environment key
  returns go's `setenv: invalid argument`
- `path/filepath` adds `Split`, `SplitList`, and `Abs`. `Split` keeps the
  trailing separator on the directory part, `SplitList` splits on the host
  path list separator, and `Abs` joins the working directory before cleaning
- `encoding/binary` supports `LittleEndian` and `BigEndian` with `Uint16`,
  `Uint32`, `Uint64`, `PutUint16`, `PutUint32`, and `PutUint64`. a short slice
  panics with an index error, as go does
- `sort` adds `IntsAreSorted`, `StringsAreSorted`, `Float64sAreSorted`,
  `SearchStrings`, and `SearchFloat64s`
- `crypto/md5.Sum` is a from-scratch rfc 1321 implementation returning
  `[16]byte`, alongside the existing `crypto/sha256.Sum256`

deviations in this milestone:

- `os.Executable` resolves `/proc/self/exe`, so it follows the linux path. a
  platform without that link would return the read error
- `filepath` remains lexical and slash-based. `SplitList` uses `:` as the
  separator, which is the unix convention
- `encoding/binary` covers the two standard byte orders and fixed-width
  integers. the `Read`/`Write` helpers over `io.Reader` and `io.Writer` wait
  for interfaces

#### m9d: the empty interface and dynamic values

- `any` (and `interface{}`) is a real dynamic value, `gocpp::Any`. it stores the
  concrete payload, a stable per-type tag, and a formatting hook, so a value
  keeps its dynamic type after it is boxed
- every concrete value is assignable to `any`. untyped constants take their go
  default type at the boxing boundary (`int`, `rune`, `float64`, `string`), so
  `var v any = 7` holds an `int` and matches `case int` in a type switch
- `x.(T)` asserts a concrete type and panics with go's message when the dynamic
  type differs or the interface is nil. `x.(any)` unwraps a non-nil interface
- `v, ok := x.(T)` returns the zero value and `false` instead of panicking
- `switch v := x.(type)` supports `nil`, single types, type lists, `default` in
  any position, and an optional init statement. the binding keeps the concrete
  type when a clause names exactly one type, and the interface type otherwise
- `any` compares with `nil`, with another interface, and with a concrete value
  of comparable type. the comparison checks the dynamic type before the value
- `fmt` prints an interface through its dynamic value for every verb, and
  `%v` of a nil interface prints `<nil>`
- composite literals, `append`, map values, struct fields, call arguments, and
  return values all box into `any` with the right default type

deviations in this milestone:

- a dynamic type is identified by its c++ spelling, so go types that collapse
  to one c++ type (`int` and `int64`, `byte` and `uint8`, a named type and its
  underlying type) cannot be told apart by an assertion or a type switch
- comparing an interface holding a struct value panics as "comparing
  uncomparable type", because generated structs do not define `operator==` yet.
  interface values holding strings, numbers, booleans, and pointers compare
  exactly as in go
- general interfaces with method sets arrived in m11; the empty interface keeps
  this dynamic-value path, and `error` remains its own concrete adapter value

#### m9e: variadic functions

- `func f(xs ...T)` and `func f(prefix string, xs ...T)` declare a variadic
  tail. inside the body the parameter is an ordinary `[]T`, so `len`, `range`,
  indexing, and passing it on all work as in go
- calls accept any number of trailing arguments: `f()`, `f(1)`, `f(1, 2, 3)`,
  and `f(xs...)` forwards an existing slice without copying it
- variadic methods, function literals, function values, and declared function
  types all follow the same rules. `func(...int) int` is a real go type, so a
  function value and a declared function with the same shape are assignable
- a variadic parameter of `any` boxes each trailing argument with its go
  default type, exactly like a fixed `any` parameter
- `append(dst, xs...)` and the variadic `fmt` calls keep working through the
  builtin path
- the checker rejects a variadic parameter that is not last, `xs...` on a
  non-variadic function, too few fixed arguments, and a bare slice passed
  where one element is expected

#### m10: concurrency (implemented)

- `chan T`, `chan<- T`, and `<-chan T` are first class. a channel value wraps a
  shared state object, so copies of a channel refer to the same channel, and a
  nil channel is a zero handle
- `make(chan T)` is unbuffered and `make(chan T, n)` is buffered. `len` reports
  buffered items, `cap` reports the declared capacity, and both accept a
  directional channel
- `send`, receive, the comma-ok receive, `close`, `range` over a channel, and
  the `v, ok := <-ch` form all work. receiving from a closed channel yields the
  zero value; sending on a closed channel, closing a closed channel, and
  closing a nil channel panic with go's text
- `select` supports send cases, receive cases with and without a binding, the
  comma-ok receive, a `default`, and `break` inside a case body. channel
  operands and send values are evaluated once, in source order, before any case
  is attempted
- `go f(args)` evaluates the callee and its arguments in the current goroutine
  and runs the call on a detached host thread. arguments are captured by value,
  so go's pass-by-value rules and the per-iteration loop variable semantics of
  go 1.22 both hold
- `sync.Mutex`, `sync.RWMutex`, `sync.WaitGroup`, and `sync.Once` map to
  runtime handles over `std::mutex`, `std::shared_mutex`, a condition variable,
  and `std::call_once`. the state lives behind a shared pointer, so a handle
  copied into a goroutine still guards the same lock
- `time.Duration` is a named `int64` count of nanoseconds. `time.Nanosecond`
  through `time.Hour` are typed `time.Duration` constants, so arithmetic such
  as `50 * time.Millisecond` keeps the type, and `time.Sleep` accepts it
- an uncaught panic in any goroutine reports the message and exits with status
  2, matching the main goroutine

deviations and limits in this milestone:

- every channel shares one mutex and one condition variable, with a version
  counter that `select` waits on. that keeps `select` simple and correct at the
  cost of contention between unrelated channels
- `select` tries its cases in source order rather than picking a ready case at
  random. programs that depend on go's random fairness will see a stable
  choice instead
- a `select` receive arm polls: it does not register itself as a waiting
  receiver. two `select` statements that must rendezvous on the same unbuffered
  channel can therefore deadlock. at least one side of such a rendezvous must
  be a plain send or receive
- there is no deadlock detector. a program that blocks every goroutine hangs
  instead of panicking with go's `all goroutines are asleep` message
- printing a channel shows its state address, so the value is not comparable
  with go's `0xc000...` form
- `time.Duration` prints as its nanosecond count instead of go's `50ms` form
- `os/signal` is not implemented; `time.Now`, `time.Time`, `time.After`, and
  `context` are implemented by later milestones
- a detached goroutine can still be blocked on the channel condition variable
  when the process exits. the runtime allocates its channel mutex, condition
  variable, and version counter once and never frees them, so static
  destructors cannot destroy a condition variable with live waiters. go ends
  the process without waiting for goroutines, and this reproduces that

### m11: interfaces (implemented)

- a non-empty interface is a real dynamic value. `gocpp::Iface` extends the
  empty interface with a method table pointer, so a nil interface and a typed
  nil pointer stay distinguishable
- every declared type gets a method table for its value form and its pointer
  form. the table lists the method names and an `invoke` thunk that unboxes the
  arguments, calls the concrete method, and boxes the results
- the method set follows go: value receivers are in both forms, pointer
  receivers only in the pointer form, and a pointer-receiver method promoted
  through an embedded pointer is in the value form too
- embedded interfaces merge their method sets; embedding `error` contributes
  `Error() string`, and embedding `any`/`interface{}` contributes nothing
- interface values are assignable from any type whose method set covers the
  interface, are comparable with `nil` and with each other, and print through
  their dynamic value
- `x.(T)` for a concrete `T` asserts the dynamic type, `x.(I)` asserts an
  interface by checking the dynamic method set, and both have `, ok` forms
- `switch v := x.(type)` accepts concrete types, interface types, `nil`, type
  lists, and `default`. an interface clause binds an interface value and a
  concrete clause binds the concrete type
- a nil receiver passed to a pointer-form interface method panics with go's
  nil-dereference text instead of dereferencing null on the host
- interfaces can appear in slices, arrays, maps, struct fields, parameters,
  results, and variadic tails, and can be boxed into `any` without losing the
  dynamic payload
- assertions from `any` to `error` and type switch cases on `error` work
  through the dynamic `Error() string` method

deviations in this milestone:

- an assertion panic names the dynamic value as `value` and the target by its
  short name, so the text is `interface conversion: interface {} is value, not
  closer` where go names both qualified types
- a dynamic type is still identified by its c++ spelling, so go types that
  collapse to one c++ type cannot be told apart by an interface assertion
- `error` is an adapter that captures the message when a value is assigned. a
  type assertion whose source is an `error` value is rejected, because the
  adapter does not keep the concrete payload
- `io`, `bufio`, `regexp`, and `encoding/*` wrappers that would build on
  interfaces are still planned

### m12: generics

#### m12a: generic functions (implemented)

- a generic function is emitted as a c++ template rather than monomorphized in
  the front end: `func Map[T any, R any](xs []T, f func(T) R) []R` becomes
  `template <typename goc_T_T, typename goc_T_R>` with the same body. every
  call site supplies the type arguments, so c++ instantiates the body for the
  concrete types and the existing `write_value`/`fmt` overloads resolve against
  them
- type inference unifies each parameter type against the argument type,
  descending through slices, arrays, maps, pointers, channels, and function
  types. an untyped constant takes its go default type before it is bound
- explicit instantiation `f[int](x)` and `f[int, string](x)` work, and the
  checker reports a wrong type-argument count
- constraints are resolved into semantic constraint nodes. `any` and
  `comparable` are predeclared; a union such as `int | int64 | string` keeps one
  entry per alternative; `~T` matches by underlying type, so a defined type
  such as `type Celsius float64` satisfies `~float64`
- the checker gates operations inside a generic body on the constraint:
  arithmetic needs a numeric core type, `+` also accepts strings, ordering needs
  a numeric or string core type, `==`/`!=` need comparability, conversions need
  a compatible core type, and a map key needs `comparable`. a type parameter may
  be passed to another generic function when its constraint implies the
  callee's
- type parameters may appear anywhere a type does: `[]T`, `[N]T`, `map[K]V`,
  `*T`, `func(T) R`, `chan T`, and the variadic tail `...T`
- generic functions can recurse, call other generic functions, and live in an
  imported package. the linker treats type parameter names as locals, renames
  the type arguments of an instantiation, and prefixes the declaration like any
  other package level name
- `new(T)` is available, which gives a generic body a way to allocate a zero
  value of a type parameter

deviations in this milestone:

- methods cannot declare their own type parameters; a method's type parameters
  come from its receiver type
- a constraint that names a concrete struct type is accepted, but its fields
  are not selectable, matching go's rule that a type parameter has no fields

#### m12b: generic types and methods (implemented)

- a generic type declaration becomes a c++ template. a struct body is a struct
  template, so `type Box[T any] struct { V T }` emits `template <typename
  goc_t_t> struct box { goc_t_t v; };` and `box[int]` emits `box<int64_t>`. a
  non-struct body is an alias template, so `type Vec[T any] []T` emits `using
  vec = gocpp::slice<goc_t_t>;` and needs no wrapper or conversion
- every instantiation is a distinct semantic type keyed by the declaration name
  and its type arguments. `Box[int]` and `Box[string]` have different identities
  and different c++ spellings, while field access, indexing, assignment, and
  printing reuse the ordinary paths through the substituted underlying type
- type arguments are checked against the declaration's constraints, and the
  checker reports an uninstantiated use, a wrong type-argument count, and an
  argument that does not satisfy its bound
- instantiations nest: `Box[Box[int]]`, `Pair[T]` holding `Box[T]`, slices,
  maps, pointers, channels, function types, and variadic tails of a generic
  type all work. a recursive generic struct such as `type node[t any] struct {
  next *node[t] }` is emitted as a template and works
- a method on a generic type is a free function template whose template
  parameters come from the receiver, so `func (b Box[T]) Get() T` becomes
  `template <typename goc_T_T> goc_T_T Box_Get(Box<goc_T_T>)`. calls through an
  instantiated receiver pass the concrete template arguments explicitly, which
  keeps untyped constant arguments from making c++ deduction ambiguous
- a generic type may hold another by value in either direction. ordinary
  structs and generic declarations are emitted in one dependency order, so an
  embedded plain struct inside a generic type and a generic instantiation
  inside a plain struct both see a complete type
- a generic alias over another generic type, such as `type wrapped[t any]
  box[t]`, keeps its own identity and template spelling while operations run on
  the underlying record
- generic types and their methods cross package boundaries: the linker keeps a
  declaration's type parameters local to its body, prefixes the declaration,
  and rewrites the type arguments of imported instantiations

#### m12c: closing the generic gaps (implemented)

- interface constraints: a bound may name an interface with methods, use an
  inline `interface{ ... }` literal, or be `error`. calling a method on the
  type parameter boxes the value into `gocpp::Iface` and dispatches through the
  instantiation's method table, so one template serves every concrete type that
  implements the bound. `fmt` formats such a value through the interface method
- `~` over composite types: a single approximate term such as `~[]int`,
  `~map[string]int`, or `~string` gives the body that composite's operations:
  range, index, `len`, `cap`, `append`, `copy`, map reads and writes, and byte
  indexing of a string. a union with more than one term keeps the type
  parameter and allows only the operations every term shares
- per-instantiation `String`/`Error`: a generic struct's `String` or `Error`
  method becomes a template overload of `virex_go_string` or the error adapter,
  so `fmt` prints each instantiation through its method and assigning a generic
  value to `error` works. a generic struct instantiation also satisfies a
  non-empty interface through a lazily registered template method table
- a generic alias over a container (`type ErrList[T any] []T`) can carry
  `Error`, adapted at the assignment site, but cannot satisfy a non-empty
  interface because it has no distinct c++ type to hang a method table on; that
  case is rejected with a diagnostic
- recursive non-struct generic types (`type L[T any] []L[T]`) become a nominal
  template wrapper around the underlying container, so they can refer to
  themselves. composite literals, conversions, `make`, `append`, `len`, range,
  and printing work
- conversion between a named generic container and its underlying type, as in
  `Vec[int](xs)` or `[]int(v)`, and between generic struct types, is supported
- `make` and `new` accept an instantiated generic type, including a recursive
  one: `make(Vec[int], 2)`, `make(L[int], 2)`, and `new(Box[int])`
- a generic function value (`f := Max[int]`, `var g func(int, int) int =
  max[int]`, `pair[int, string]`, `zero[[3]int]`) is a concrete function
  specialization that converts to `std::function` where a value is expected
- field selection on a type parameter is still rejected, matching go: a
  `~struct{...}` bound does not expose its fields, only its interface methods

remaining generic limits:

- a direct value cycle such as `type T[X any] struct { t T[X] }` is rejected as
  an invalid recursive type, matching go
- anonymous struct types in a type argument are emittable now that they have a
  structural c++ name, and an array length that is not a constant cannot appear
  in a type argument
- a generic alias over a container cannot satisfy a non-empty interface, as
  described above; use a struct body or an `Error` method instead

#### m13: standard library depth (implemented)

from here on the compiler and runtime pick up a ton of stdlib and host behavior, and keeping all the edge cases straight is some seriously fiddly shit.

- `errors.Is` walks the `%w` chain, so a wrapped sentinel still matches. two
  non-nil errors match when they are the same `errors.New`/`fmt.Errorf` value
  or when both carry the same `errno`; a custom `Is` method is not consulted
- `errors.As` walks the same chain and fills a `*T` target when an error in the
  chain has dynamic type `T`. the checker requires the first argument to be an
  error and the second to be the address of a declared variable, matching the
  go signature
- `errors.Unwrap` returns the single error a `%w` call wrapped and `nil` for an
  error without a cause or with several causes. the chain is the one `%w`
  builds, so a user defined `Unwrap` method is not followed
- `fmt.Errorf` keeps every `%w` operand as a cause while formatting the message
  exactly as go does, including indexed and repeated verbs. one operand gives
  an `Unwrap() error` chain, several give an `Unwrap() []error` list
- `os.ErrNotExist`, `os.ErrExist`, and `os.ErrPermission` carry the posix errno
  they name, so `errors.Is(err, os.ErrNotExist)` recognises a failed `os.Stat`.
  `os.IsNotExist`, `os.IsExist`, and `os.IsPermission` inspect only the error
  they are handed and do not follow a `%w` chain, which is what go documents
- `io.EOF` is a stable sentinel compared by identity, so `err == io.EOF` and
  `errors.Is(err, io.EOF)` both report end of file after the last read
- `os` files over posix: `Open`, `Create`, `OpenFile`, `Read`, `Write`,
  `WriteString`, `Seek`, `Sync`, `Truncate`, `Stat`, `Chmod`, `Close`, and
  `Name`. `Close` on the standard streams is ignored so printing keeps working
- `os` paths and directories: `ReadFile`, `WriteFile`, `Mkdir`, `MkdirAll`,
  `Remove`, `RemoveAll`, `Rename`, `Getwd`, `Chdir`, `TempDir`, `MkdirTemp`,
  `CreateTemp`, `Stat`, `Lstat`, and a sorted `ReadDir`
- `os.FileMode` keeps go's bit layout: `IsDir`, `IsRegular`, `Perm`, and
  `String` produce the same nine permission characters and type flags, and
  `ModeDir | 0o755` prints as `drwxr-xr-x`
- `os.FileInfo` exposes `Name`, `Size`, `Mode`, `ModTime`, and `IsDir`;
  `os.DirEntry` exposes `Name`, `IsDir`, `Type`, and `Info`. `DirEntry.Type`
  returns only the type bits, and `Info` lstats the stored path, so a symlink
  reports the link itself rather than its target, matching go
- the `time` package gained `Now`, `Unix`, `UnixMilli`, `UnixMicro`, `Since`,
  and `Until`; `time.Time` gained `Date`, `Clock`, `Year`, `YearDay`, `Month`,
  `Day`, `Weekday`, `Hour`, `Minute`, `Second`, `Nanosecond`, `Unix`,
  `UnixMilli`, `UnixMicro`, `UnixNano`, `Add`, `Sub`, `Equal`, `Before`,
  `After`, `Compare`, `IsZero`, `Round`, `Truncate`, `Format`, `String`,
  `UTC`, and `Local`
- `time.Date` takes the eight go arguments, including a `time.Month` and a
  `time.Location`. the runtime models `time.UTC` and `time.Local`; any other
  location is not available
- `time.Format` understands the reference layout, so `time.RFC3339`,
  `time.RFC3339Nano`, `time.DateTime`, `time.DateOnly`, `time.TimeOnly`,
  `time.ANSIC`, `time.RFC1123`, `time.Kitchen`, and the rest of the exported
  layouts print exactly as go does
- `time.Duration` keeps its methods: `Hours`, `Minutes`, and `Seconds` return
  `float64`, the smaller units return `int64`, and `Round`, `Truncate`, `Abs`,
  and `String` follow go's rounding and formatting rules. `ParseDuration`
  reports `invalid duration`, `missing unit in duration`, and `unknown unit ...
  in duration` with go's text
- `time.Duration` and `os.FileMode` now print through `String` in `fmt`, so
  `fmt.Println(90*time.Minute)` shows `1h30m0s` and a file mode shows
  `-rw-r--r--`

m13 adds these checks on top of m12c:

- `errors.As` rejects a non-pointer target and a first argument that is not an
  error
- `os.Stat`, `os.Open`, and the other `os` calls check their arity before
  emission
- an unknown method on `time.Time`, `time.Duration`, or `os.File` is a
  diagnostic that names the receiver type
- a duration whose rounding crosses the zero time still formats and rounds
  correctly, because the intermediate arithmetic uses a 128-bit nanosecond
  count
- `os.IsNotExist` on a wrapped error stays `false` while `errors.Is` on the
  same value is `true`, matching the documented split between the two apis

#### m14: stream i/o, traversal, and os extras (implemented)

- `bufio.Reader` over an `*os.File`: `ReadString`, `ReadBytes`, `ReadByte`,
  `ReadRune`, `ReadLine`, `ReadSlice`, `Read`, `Discard`, `Peek`, `Buffered`,
  `Size`, `UnreadByte`, and `UnreadRune`. the default buffer is the same 4096
  bytes go uses, while `NewReaderSize` picks a different size, so `Buffered`
  and `Size` report the same numbers, and `Peek` past the buffer returns
  `bufio: buffer full`. `ReadSlice` returns a copy rather than a slice into the
  buffer, which is the stricter of the two behaviours
- `bufio.Scanner` with `Scan`, `Text`, `Bytes`, `Err`, `Split`, and `Buffer`.
  the four built-in split functions are modelled as constants, so
  `bufio.ScanLines`, `ScanWords`, `ScanRunes`, and `ScanBytes` select the same
  tokens as go, including the trailing-carriage-return rule for lines. a token
  past the 64 kib default fails with `bufio.Scanner: token too long`
- `bufio.Writer` over an `*os.File`: `Write`, `WriteString`, `Flush`,
  `Buffered`, `Available`, and `Size`. a failed write is reported through
  `Flush`, and `Buffered` counts the bytes waiting in the chosen buffer, which
  is 4096 bytes unless `NewWriterSize` says otherwise
- `bufio.ErrBufferFull`, `ErrNegativeCount`, `ErrInvalidUnreadByte`, and
  `ErrInvalidUnreadRune` are exported sentinels, so a returned error compares
  equal to the package value, matching go
- `fmt.Fprint`, `fmt.Fprintln`, and `fmt.Fprintf` write to an `*os.File` or a
  `*bufio.Writer` and return the byte count and error, matching go
- `io.ReadAll`, `io.Copy`, and `io.WriteString` dispatch on the static type of
  the source and destination, so they accept any combination of `*os.File`,
  `*bufio.Reader`, and `*bufio.Writer`. `io.Copy` reads straight into a large
  destination once the buffer is drained, so `Buffered` stays zero for a bulk
  copy as it does in go
- `filepath.WalkDir` and `filepath.Walk` walk a tree in lexical order and hand
  each entry to the callback. `WalkDir` passes an `os.DirEntry`; `Walk` passes
  an `os.FileInfo` through an adapter over the same traversal. a failed `lstat`
  calls the callback with the error, and `os.WalkDir` is intentionally absent
  because go does not define it
- `filepath.SkipDir` prunes the current subtree and `filepath.SkipAll` stops the
  whole walk without being reported as an error. returning `SkipDir` for a file
  ends the parent directory's remaining siblings, as go documents
- `os` gained `Chmod`, `Chtimes`, `Truncate`, `Symlink`, `Readlink`, and `Link`.
  a failed call reports the same `op path: reason` text and errno that `os.Stat`
  and `os.Open` use, so `os.IsNotExist` recognises a missing link target
- `error == error` is now supported. two error interfaces compare by dynamic
  identity, so a sentinel such as `io.EOF`, a `bufio` package error, or an
  exported `os` error compares equal to itself and to a copy while a separately
  built error with the same text or errno does not, exactly as go compares
  interface values

m14 adds these checks on top of m13:

- `bufio.NewReader`, `NewWriter`, and `NewScanner` reject sources outside the
  supported io handles; later milestones widen the accepted set
- `io.ReadAll` rejects a source that is not an `*os.File` or `*bufio.Reader`,
  and `io.Copy`/`io.WriteString` reject a destination that is not an
  `*os.File` or a `*bufio.Writer`
- a `filepath.WalkDir` callback must have the `func(string, os.direntry,
  error) error` shape, and `filepath.walk` requires the `os.fileinfo` variant
- an unknown method on `bufio.Reader`, `bufio.Scanner`, or `bufio.Writer` is a
  diagnostic that names the receiver type
- comparing two `os.DirEntry` values is rejected because the runtime models the
  entry as a plain record with no identity, which mirrors go's uncomparable
  `DirEntry` interface

m14 deviations:

- `bufio.NewReaderSize` and `bufio.NewWriterSize` are implemented; wrapping an
  already buffered reader or writer allocates a new buffer instead of reusing
  it, so `Size` can differ from go in that corner
- `Scanner.Buffer` records only the maximum token size and ignores the initial
  buffer, which is a hint in go anyway
- `ScanWords` splits on ascii whitespace plus the latin-1 no-break space and
  next-line character. the wider unicode space categories are not classified
- `ReadSlice` returns a fresh copy, so it stays valid after the next read
- a failed `lstat` during a walk passes a zero `os.DirEntry` rather than go's
  `nil`, because the runtime models the entry as a value. the error argument is
  still non-nil and is what a callback tests
- `io` is not a general `Reader`/`Writer` interface. only the concrete
  `*os.File`, `*bufio.Reader`, and `*bufio.Writer` handles are accepted

#### m15: strings and bytes builders, readers, and replacers (implemented)

- `strings.Builder` with `Write`, `WriteString`, `WriteByte`, `WriteRune`,
  `String`, `Len`, `Cap`, `Reset`, and `Grow`. the builder appends into a
  `std::string`, so `String` returns the accumulated text and `Len` counts its
  bytes; `Grow` reserves capacity and rejects a negative count with go's
  `strings: negative Builder.Grow count`
- `strings.Reader` with `Read`, `ReadAt`, `ReadByte`, `ReadRune`, `UnreadByte`,
  `UnreadRune`, `Seek`, `Len`, `Size`, `Reset`, and `WriteTo`. `Len` reports
  the unread bytes and `Size` the original length; `ReadAt` leaves the cursor
  alone; `UnreadByte` and `UnreadRune` step back exactly one byte or rune and
  fail with the matching `bufio` sentinel otherwise
- `bytes.Reader` is the same reader over a byte slice, sharing the runtime
  implementation while its `Reset` takes `[]byte`
- `strings.Replacer` built by `strings.NewReplacer`, with `Replace` and
  `WriteString`. the first matching old string in argument order wins and
  matches never overlap, and an odd argument count panics with go's
  `strings.NewReplacer: odd argument count`. a replacer with no pairs copies
  its input unchanged
- `bytes.Buffer` with `Write`, `WriteString`, `WriteByte`, `WriteRune`, `Read`,
  `ReadByte`, `ReadRune`, `ReadString`, `ReadBytes`, `Next`, `Bytes`, `String`,
  `Len`, `Cap`, `Available`, `Reset`, `Grow`, `Truncate`, `UnreadByte`,
  `UnreadRune`, and `WriteTo`. the buffer keeps a read offset and compacts only
  when a write needs the space, so a byte read that drains the buffer can still
  be unread, exactly as in go
- `strings.NewReader`, `strings.NewReplacer`, `strings.IndexAny`,
  `strings.LastIndexAny`, `strings.LastIndexFunc`, `strings.ContainsFunc`,
  `strings.TrimFunc`, `strings.TrimLeftFunc`, `strings.TrimRightFunc`,
  `strings.ToValidUTF8`, and `strings.Clone`
- `bytes.NewBuffer`, `bytes.NewBufferString`, `bytes.NewReader`,
  `bytes.HasPrefix`, `HasSuffix`, `ContainsAny`, `ContainsRune`, `EqualFold`,
  `IndexByte`, `LastIndexByte`, `IndexRune`, `IndexAny`, `SplitN`,
  `SplitAfter`, `SplitAfterN`, `Replace`, `ReplaceAll`, `Trim`, `TrimLeft`,
  `TrimRight`, `TrimPrefix`, `TrimSuffix`, `ToLower`, `ToUpper`, `Title`,
  `Map`, `FieldsFunc`, `IndexFunc`, `Cut`, `CutPrefix`, `CutSuffix`, and
  `Runes`
- `io.ReadAll`, `io.Copy`, and `io.WriteString` also accept the new readers and
  writers: `*strings.Reader`, `*bytes.Reader`, and `*bytes.Buffer` as sources,
  and `*strings.Builder` and `*bytes.Buffer` as destinations
- `fmt.Fprint`, `fmt.Fprintln`, and `fmt.Fprintf` also write to a
  `*strings.Builder` or a `*bytes.Buffer`

m15 adds these checks on top of m14:

- `strings.NewReplacer` rejects an odd number of arguments
- `strings.Builder.WriteString`, `strings.Reader.Reset`, `bytes.Reader.Reset`,
  and `bytes.Buffer.Truncate` reject the wrong argument types
- an unknown method on `strings.Builder` or `bytes.Buffer` names the receiver
  in the diagnostic
- `io.Copy` and `strings.Replacer.WriteString` reject a destination that is not
  one of the accepted writers

m15 deviations:

- `bytes.Buffer.Cap` reports the current storage size rather than go's
  allocation class, because `std::string` does not expose its capacity classes.
  the invariant `Cap >= Len` still holds
- `strings.Reader.WriteTo` and `bytes.Buffer.WriteTo` dispatch on the concrete
  sink (`*os.File` or `*bufio.Writer`) rather than an `io.Writer` interface,
  since the subset has no general writer interface
- `strings.ToValidUTF8` follows the standard library's one-replacement-per-run
  rule but uses the same restricted utf-8 decoder as the rest of the runtime

#### m16: sync/atomic, logging, io extras, lists, and flags (in progress)

`sync/atomic` now covers both spellings of the package:

- the package functions `Add`, `CompareAndSwap`, `Load`, `Store`, and `Swap`
  for `Int32`, `Int64`, `Uint32`, `Uint64`, and `Uintptr`, each taking a
  pointer to the scalar it updates
- the typed values `atomic.Int32`, `atomic.Int64`, `atomic.Uint32`,
  `atomic.Uint64`, `atomic.Uintptr`, and `atomic.Bool`, each with `Add` where
  the type supports it, `CompareAndSwap`, `Load`, `Store`, and `Swap`
- `atomic.Value` with `Load`, `Store`, `Swap`, and `CompareAndSwap`. the first
  store fixes the dynamic type, a nil store panics with go's message, and an
  inconsistent later store panics the same way go does

the typed values are plain copyable records backed by the gcc `__atomic_*`
builtins with sequential consistency, so they can live in ordinary structs and
be copied along with them. every operation has a reference and a pointer
overload, so a value receiver and a `*atomic.Int32` receiver reach the same
code.

m16 atomic deviations:

- printing an atomic record shows its single value field (`{5}`) rather than
  go's internal `noCopy` and alignment fields (`{{} {} 5}`)
- `atomic.Pointer[T]` is not supported yet

`log` now covers the standard logger and `log.New`:

- `log.Print`, `Println`, `Printf`, `Fatal`, `Fatalln`, `Fatalf`, `Panic`,
  `Panicln`, and `Panicf`, with the same `fmt` formatting rules as go
- `log.SetOutput`, `SetFlags`, `SetPrefix`, `Flags`, `Prefix`, and `Output`
- `log.New(out, prefix, flag)` returning a `*log.Logger`, with `Print*`,
  `Fatal*`, `Panic*`, `Output`, `Flags`, `Prefix`, `SetFlags`, and
  `SetPrefix` methods
- the `Ldate`, `Ltime`, `Lmicroseconds`, `Llongfile`, `Lshortfile`, `LUTC`,
  `Lmsgprefix`, and `LstdFlags` flag constants, and a header layout that
  matches go's prefix/date/time/prefix ordering
- output sinks are the concrete writers the subset already models:
  `*os.File`, `*bufio.Writer`, `*strings.Builder`, and `*bytes.Buffer`

m16 log deviations:

- `Lshortfile` and `Llongfile` print `???:0: ` because generated code cannot
  recover the original go source position at run time
- `log.Writer` is not supported, since the subset has no `io.Writer` interface

`io` gained the copy and fill helpers:

- `io.CopyN`, `io.ReadFull`, and `io.ReadAtLeast` over the concrete readers and
  writers the runtime models, plus the `io.ErrUnexpectedEOF` and
  `io.ErrShortBuffer` sentinels
- `io.Discard` as a writer that drops every byte

`io.CopyN` copies exactly `n` bytes unless the source ends first. reaching the
limit exactly reports success; a short copy reports `io.EOF`, matching go.
`io.ReadAtLeast` reports `io.ErrShortBuffer` before touching the source when
the buffer is smaller than `min`, and `io.ErrUnexpectedEOF` when the source
ends after a partial read. `io.ReadFull` is `io.ReadAtLeast` against the whole
buffer. `io.Discard` is a lazily opened `/dev/null` handle, so every existing
writer overload accepts it.

`container/list` covers the whole standard list surface:

- `list.New`, and the `Init`, `Len`, `Front`, `Back`, `PushFront`, `PushBack`,
  `InsertBefore`, `InsertAfter`, `Remove`, `MoveToFront`, `MoveToBack`,
  `MoveBefore`, `MoveAfter`, `PushFrontList`, and `PushBackList` methods
- `list.Element` with `Next`, `Prev`, and the exported `Value` field, which is
  readable and assignable
- the list keeps a sentinel root and stable element addresses, so the
  `*list.Element` handles passed around by generated code stay valid until
  they are removed

m16 list deviations:

- `l.Remove(nil)` and removing an element that belongs to another list return
  nil instead of panicking, a safe deviation from go

`flag` covers the package level api:

- `flag.String`, `Int`, `Int64`, `Bool`, `Float64`, and `Duration`, each
  returning a pointer to its storage, plus the matching `*Var` forms that
  write through a caller pointer
- `flag.Parse`, `Parsed`, `Args`, `NArg`, `Arg`, `NFlag`, `Set`,
  `PrintDefaults`, and `Usage`
- `flag.Set` returns go's `parse error` and `value out of range` sentinels,
  while a parse failure during `Parse` prints `invalid value ... for flag -x:
  ...` and the usage, then exits with status 2
- an undefined `-h` or `-help` prints the usage and exits successfully, and
  `--` terminates flag parsing, matching go's `CommandLine`

m16 flag deviations:

- `flag.Lookup`, `Visit`, `VisitAll`, `Var`, `Func`, and `NewFlagSet` are not
  supported yet, so only the package level `CommandLine` exists

streaming hashes:

- `hash.Hash` is modelled as a copyable value holding a shared core, so a copy
  of a hash shares the underlying state exactly like copying an interface value
  does. `Write`, `Sum`, `Reset`, `Size`, and `BlockSize` are supported
- `md5.New` and `md5.Sum`; `sha1.New` and `sha1.Sum`; `sha256.New`,
  `sha256.New224`, `sha256.Sum256`, and `sha256.Sum224`; `sha512.New`,
  `sha512.New384`, `sha512.New512_224`, `sha512.New512_256`, and the
  `Sum512`/`Sum384`/`Sum512_224`/`Sum512_256` one-shots; `crc32.New`,
  `crc32.NewIEEE`, `crc32.MakeTable`, `crc32.Checksum`, `crc32.ChecksumIEEE`,
  and `crc32.Update`
- `crc64.New`, `crc64.MakeTable`, `crc64.Checksum`, and `crc64.Update`, with
  `crc64.ECMA`, `crc64.ISO`, and `crc64.Size`. `crc64.New` returns a
  `hash.Hash64`, which adds `Sum64` and is assignable to `hash.Hash`
- `fnv.New32`, `fnv.New32a`, `fnv.New64`, `fnv.New64a`, `fnv.New128`, and
  `fnv.New128a`, covering both fnv-1 and fnv-1a at 32, 64, and 128 bits. the
  32 and 64 bit hashes are `hash.Hash32`/`hash.Hash64` and expose `Sum32` and
  `Sum64`; the 128 bit variants implement `hash.Hash` and emit 16 big-endian
  bytes from `Sum`
- `adler32.New` and `adler32.Checksum`, a `hash.Hash32` whose `Sum` emits the
  checksum big-endian and whose `Sum32` returns it directly
- the `md5.Size`, `md5.BlockSize`, `sha1.Size`, `sha1.BlockSize`, `sha256.Size`,
  `sha256.Size224`, `sha256.BlockSize`, the `sha512.Size`/`Size224`/`Size256`/
  `Size384`/`BlockSize`, `adler32.Size`, and `crc32.Size` constants, and the
  `crc32.IEEE`, `crc32.Castagnoli`, `crc32.Koopman`, and `crc32.IEEETable`
  values
- the md5, sha1, sha256, sha384, and sha512 compression functions are written
  from rfc 1321 and fips 180-4, crc32/crc64 use go's reflected table loop, and
  fnv follows the fowler-noll-vo reference, so every digest matches go byte for
  byte without any external crypto library

m16 hash deviations:

- `hash.Hash` is not an interface value, so `h != nil` and type assertions on a
  hash are not supported; the zero value has no core and panics like a nil hash
- `crc32.New` takes a `*crc32.Table`; passing nil panics instead of returning a
  zero hash

`encoding/base64` models the `Encoding` value rather than only the four package
level encodings:

- `base64.StdEncoding`, `URLEncoding`, `RawStdEncoding`, and `RawURLEncoding`
  are `*base64.Encoding`, and `base64.NewEncoding`, `WithPadding`, and `Strict`
  build new ones
- `Encode`, `EncodeToString`, `Decode`, `DecodeString`, `EncodedLen`, and
  `DecodedLen` on any encoding
- `base64.StdPadding` and `base64.NoPadding` as the padding rune constants
- decoding follows go's `decodeQuantum` step for step, including the byte
  position in `illegal base64 data at input byte N`, `\r` and `\n` tolerance
  anywhere in the input, the raw encodings rejecting padding, and strict mode
  rejecting non-zero trailing bits

m16 base64 deviations:

- `base64.NewEncoder` and `NewDecoder` are supported from m34 on, over the
  concrete io handles described below; the `io.Reader` and `io.Writer`
  interfaces themselves are still not modelled as named types
- `AppendEncode` and `AppendDecode` are supported for `base64.Encoding`
- `base64.CorruptInputError` is returned as an ordinary `error` with go's
  message, so `errors.As` to that concrete type is not available

`time.Parse` and `time.ParseInLocation` implement go's layout scanner:

- the layout is split into literal prefixes and standard chunks with the same
  `nextStdChunk` rules, including the `Jan`/`January`, `Mon`/`Monday`, `MST`,
  `002`, `__2`, and `-070000`/`Z07:00:00` forms
- every value chunk consumes what it describes: months by name or number,
  weekdays, day of year, 12 and 24 hour clocks, `AM`/`PM`, fractional seconds
  with `.000`/`.999`, and the numeric, iso, and colon zone shapes
- a missing field defaults to year 0, january, day 1, midnight; `Parse`
  returns utc while `ParseInLocation` uses the given `*time.Location`
- errors match go byte for byte, including `cannot parse ... as ...`,
  `extra text: "..."`, and the `month`/`day`/`hour`/`minute`/`second`/
  `day-of-year` out of range messages
- a numeric or fixed-offset zone keeps the correct instant but is stored as
  utc, so formatting shows `Z` instead of the original offset; this is the one
  accepted deviation from go

`encoding/csv` implements the full streaming reader and writer:

- `csv.NewReader` and `csv.NewWriter` accept the concrete readable and
  writable handles (`*os.File`, `*bufio.Reader`/`*bufio.Writer`,
  `*strings.Reader`, `*strings.Builder`, `*bytes.Buffer`); there is no
  `io.Reader` interface value
- `Reader.Read` and `ReadAll` follow go's `readRecord` step for step: quoted
  fields, doubled quotes, embedded newlines and commas, `
` normalisation,
  blank line and comment skipping, `Comma`, `Comment`, `LazyQuotes`,
  `TrimLeadingSpace`, and `FieldsPerRecord`
- `Reader.FieldPos` and `InputOffset` report the same line, column, and byte
  offset go does
- `Writer.Write` and `WriteAll` quote exactly the fields go quotes, honour
  `Comma` and `UseCRLF`, and buffer through `Flush`; `Writer.Error` returns the
  stored write error
- `csv.ErrBareQuote`, `ErrQuote`, `ErrFieldCount`, and `ErrTrailingComma` are
  sentinels, and a parse failure keeps its sentinel as the cause, so
  `errors.Is(err, csv.ErrFieldCount)` matches go
- `ParseError` is returned as an ordinary `error` carrying go's formatted text,
  so `errors.As` to `*csv.ParseError` is not available
- `ReuseRecord` and `TrailingComma` are accepted but do not change behaviour;
  records are always freshly allocated

`bufio` buffer sizes and `ReadWriter`:

- `bufio.NewReaderSize` clamps the requested size to go's `minReadBufferSize`
  of 16, and `Size`, `Buffered`, `Peek`, `Discard`, and `ReadSlice` all respect
  the chosen size instead of a fixed 4096
- `bufio.NewWriterSize` treats a non-positive size as the default 4096, and
  `Size`, `Buffered`, `Available`, `Flush`, and `Write` follow go's rule that a
  large write into an empty buffer goes straight to the destination
- `bufio.NewReadWriter` pairs one reader and one writer; every reader and
  writer method forwards to the matching half, and `Buffered`/`Size` are
  rejected as ambiguous selectors exactly as go rejects the promoted conflict

`os.File` gained positional and directory reads:

- `ReadAt` and `WriteAt` use `pread`/`pwrite`, leave the file offset alone, and
  report `readat <name>: negative offset` or `writeat <name>: negative offset`
- `Readdir(n)` keeps a persistent `DIR*` so successive calls continue where the
  previous one stopped; a positive `n` reports `io.EOF` when the directory ends
  first, and `n <= 0` returns everything remaining with a nil error
- `Readdirnames(n)` returns the same names as strings; both use `lstat`, so a
  symlink is reported as a symlink rather than its target
- reading a directory through `Read` and calling `Readdir` on a regular file
  fail with the same errors go produces

`slices` and `cmp` implement the go 1.21 generic helpers as c++ templates, and getting that generic plumbing to behave is fucking tricky:

- ordering and searching: `Sort`, `SortStable`, `SortFunc`, `SortStableFunc`,
  `IsSorted`, `IsSortedFunc`, `BinarySearch`, `BinarySearchFunc`, `Index`,
  `Contains`, `IndexFunc`, `ContainsFunc`, `Equal`, `EqualFunc`, `Compare`,
  `CompareFunc`, `Max`, `Min`, `MaxFunc`, and `MinFunc`
- editing: `Reverse`, `Clone`, `Compact`, `CompactFunc`, `Delete`,
  `DeleteFunc`, `Insert`, `Replace`, `Grow`, `Clip`, `Repeat`, and `Concat`
- the in-place helpers mirror go: `Compact`, `Delete`, and `DeleteFunc` zero
  the tail, `Insert` and `Replace` reuse the existing capacity when it fits,
  and the panic texts match go (`slices.Insert: index out of range`,
  `slices.Max: empty list`, and so on)
- `cmp.Compare` and `cmp.Less` work on the ordered basic types and named types
  with an ordered underlying type

m16 slices deviations:

- `Insert`, `Replace`, and `Grow` choose a simple doubling growth policy, so a
  resulting `cap` is not always the exact value go's allocator would report;
  the contents and `len` match

#### m17: maps, hex, binary varints, and file.readdir

`maps` provides the generic map helpers as c++ templates over `Map<K, V>`:

- `Clone` preserves nil, `Copy` writes through a nil destination as a panic,
  and `Equal` treats a nil map and an empty map as equal
- `EqualFunc` compares values with the supplied `func(V1, V2) bool`; keys are
  still compared with `==`, matching go's signature
- `Keys` and `Values` return sorted `Slice<K>` and `Slice<V>` snapshots
- `DeleteFunc` collects the matching keys first and then erases them, so the
  predicate never observes a half-mutated map

`encoding/hex` adds `Encode`, `Decode`, and `Dump`:

- `Encode` writes the lowercase form into the destination and returns the
  encoded length; a short destination panics through the usual bounds check
- `Decode` writes the decoded prefix and returns the byte count together with
  `InvalidByteError` or `ErrLength`; an odd-length source reports the bytes
  decoded so far and checks the lone trailing byte for validity first, exactly
  as go does
- `Dump` matches go's layout byte for byte: eight offset digits, sixteen byte
  columns with a gap after the eighth, padding, and the printable rendering

`encoding/binary` adds the varint family:

- `PutUvarint`, `PutVarint`, `Uvarint`, `Varint`, `AppendUvarint`, and
  `AppendVarint`
- `Uvarint` returns `(0, 0)` for truncated input and `(0, -(i+1))` for an
  overflowing tenth byte, and `Varint` applies go's zig-zag mapping
- `MaxVarintLen16`, `MaxVarintLen32`, and `MaxVarintLen64` are available

`os.File.ReadDir(n)` shares the persistent directory stream with `Readdir`
and returns `[]os.DirEntry`; like `Readdir`, it reports `io.EOF` only when a
call returns no entries, so a short non-empty result carries a nil error.

m17 deviations:

- `maps.Keys` and `maps.Values` return slices rather than go 1.24's
  `iter.Seq`, because the subset has no range-over-func. the contents match
- go has no `maps.Clear`; clearing is written as `m = map[K]V{}`

#### m18: math and math/bits

`math` now covers the numeric constants and the full common function set:

- constants: `Pi`, `E`, `Phi`, `Sqrt2`, `SqrtE`, `SqrtPi`, `SqrtPhi`, `Ln2`,
  `Log2E`, `Ln10`, `Log10E`, the four float limits, and every integer limit
  from `MaxInt` through `MaxUint64`
- rounding and roots: `Abs`, `Floor`, `Ceil`, `Trunc`, `Round`, `RoundToEven`,
  `Sqrt`, `Cbrt`, `Pow`, `Pow10`, `Hypot`, `Mod`, `Remainder`, `Dim`
- exponents and logs: `Exp`, `Exp2`, `Expm1`, `Log`, `Log2`, `Log10`, `Log1p`
- trigonometry and hyperbolics: `Sin`, `Cos`, `Tan`, `Asin`, `Acos`, `Atan`,
  `Atan2`, `Sinh`, `Cosh`, `Tanh`, `Asinh`, `Acosh`, `Atanh`
- special values: `Inf`, `NaN`, `IsNaN`, `IsInf`, `Signbit`, `Copysign`,
  `Max`, `Min`
- decomposition: `Modf`, `Frexp`, `Ldexp`
- bit access: `Float32bits`, `Float32frombits`, `Float64bits`,
  `Float64frombits`
- `Gamma`, `Erf`, `Erfc`, `J0`, `J1`, `Y0`, and `Y1`

`math/bits` covers every exported helper:

- `LeadingZeros`, `TrailingZeros`, `OnesCount`, `Len`, and `Reverse` in the
  unsuffixed `uint` form and in the `8`, `16`, `32`, and `64` widths
- `ReverseBytes16`, `ReverseBytes32`, `ReverseBytes64`, and the unsuffixed
  form, plus `RotateLeft` and its four widths
- `Add`, `Sub`, `Mul`, `Div`, and `Rem` with their `32` and `64` variants;
  `Div` panics with go's `integer divide by zero` and `integer overflow`
  texts, while `Rem` only panics on a zero divisor
- `UintSize` is 64

m18 deviations:

- transcendental functions delegate to the host libm. results can differ from
  go's pure-go implementations in the last unit in the last place, so the
  differential cases compare them at six decimals. exact operations such as
  `Modf`, `Frexp`, `Ldexp`, the bit accessors, and all of `math/bits` match
  bit for bit
- `math.Log2E` and `math.Log10E` use correctly rounded literals, matching go's
  arbitrary precision constant arithmetic rather than a runtime division

#### m19: sort.interface, container/heap, and dynamic type identity

`sort.Interface` and `heap.Interface` are modelled as ordinary interfaces, so
boxing, assertion, and method dispatch reuse the same dynamic layer a user
declared interface uses:

- `sort.Sort`, `sort.Stable`, and `sort.IsSorted` drive `Len`, `Less`, and
  `Swap` through the interface. `sort.Sort` is an introsort with insertion sort
  for short ranges and a heapsort fallback; `sort.Stable` is a bottom-up merge
  sort over an index array, so equal keys keep their original order
- `sort.Reverse` returns an adapter whose `Less` swaps its arguments, and the
  adapter itself satisfies `sort.Interface`
- `container/heap` implements `Init`, `Push`, `Pop`, `Fix`, and `Remove` on the
  `heap.Interface` method set (`Len`, `Less`, `Swap`, `Push`, `Pop`), including
  the standard sift-up and sift-down rules
- a defined type over a shared c++ spelling keeps its own go identity. `type
  byage []person` and `type byname []person` both lower to
  `gocpp::Slice<Person>`, so each declaration emits a distinct marker tag.
  boxing, interface dispatch, type assertions, and type switches all compare
  that tag, and `sort.Sort(ByAge(people))` runs `ByAge.Less` while
  `sort.Sort(ByName(people))` runs `ByName.Less`
- a generic function threads the concrete argument's tag through a trailing
  template parameter, so a value of a type parameter boxes with the go dynamic
  type. `Show[MyInt](x)` therefore dispatches `MyInt.String`, and a type
  parameter constrained by an interface still formats through that interface's
  method

m19 deviations:

- the sort implementations are not go's exact pdqsort sequence, so the
  intermediate swaps differ. the final ordering matches for every strict weak
  ordering, and `sort.Sort` leaves equal elements in an unspecified order just
  as go documents
- `sort.Reverse` is a runtime adapter rather than a generic wrapper type; its
  printed form is the wrapped value, matching go because the adapter has no
  `String` method of its own
- heap operations call `Push` and `Pop` through the interface, so a receiver
  that stores state behind a pointer sees the same mutations go performs

#### m20: encoding/json

go's package is reflection driven. the runtime keeps the same model but the
compiler supplies the layout: one descriptor per struct type, with a small
closure for every field it exports.

- `json.Marshal`, `json.MarshalIndent`, `json.Unmarshal`, and `json.Valid` are
  implemented, with the usual values: objects for structs and maps, arrays for
  slices and arrays, base64 strings for `[]byte`, `null` for nil pointers,
  slices, and maps, and the shortest round-tripping text for floats
- struct tags are parsed by the front end and carried on the field. the
  descriptor generator reads `json:"name"`, `json:"-"`, `omitempty`, and
  `,string`, applies go's embedded field flattening with its depth and
  conflict rules, and encodes fields in declaration order
- a json name matches a field case-insensitively, with an exact match winning
  over a folded one
- decoding saves the first type error and keeps going, so later fields still
  receive their values. a struct reports `json: cannot unmarshal <kind> into go
  struct field <inner>.<path> of type <type>`; a top-level value reports
  `json: cannot unmarshal <kind> into Go value of type <type>`
- `,string` wraps and unwraps scalar text exactly as go does, including the
  `invalid use of ,string struct tag` diagnostics
- the parser reproduces go's scanner diagnostics character for character,
  including the `invalid character ' ' in literal true (expecting 'e')` message
  for a truncated literal
- generic structs encode through a template descriptor, so `Box[Inner]`
  reports its instantiated name in diagnostics
- strings escape `<`, `>`, and `&` as `\u003c`, `\u003e`, and `\u0026`, and
  unsupported types report `json: unsupported type: <go type>`, including
  `chan T` and `func(...)`

m20 deviations:

- a named non-struct type reports its underlying type in the diagnostic (for
  example `int` rather than `main.ID`), because the c++ spelling is shared
- `time.Time`, `json.RawMessage`, `json.Number`, `json.Decoder`, and
  `json.Encoder` are not wired, and a custom `MarshalJSON`/`UnmarshalJSON` is
  not consulted
- map iteration for encoding is sorted by key so output is deterministic; go
  sorts map keys too, so this matches
- anonymous struct fields now emit as structural c++ records, but json support
  is still wired mainly through named declarations, so anonymous shapes are not
  a promise for custom marshal behavior

#### m21: os/exec

`os/exec` starts child processes without a shell. `exec.Command` resolves a
bare name against `PATH`, records the full path in `Cmd.Path`, and keeps the
requested argv in `Cmd.Args`, so `String` reports the resolved path while a
failed lookup keeps the original text.

- `Run`, `Start`, `Wait`, `Output`, and `CombinedOutput` follow go's state
  machine: `Wait` before `Start` reports `exec: not started`, a second `Start`
  reports `exec: already started`, and a second `Wait` reports
  `exec: Wait was already called`. `Output` and `CombinedOutput` reject a
  destination that is already set
- `Output` captures standard error and attaches it to the `*exec.ExitError`
  it returns, so `errors.As` plus `ExitError.ExitCode` and `ExitError.Stderr`
  recover the same values go produces. a process killed by a signal reports
  `signal: <name>` and exit code `-1`
- `Cmd.Dir`, `Cmd.Env`, `Cmd.Path`, and `Cmd.Args` are writable fields.
  setting `Env` replaces the environment; leaving it nil inherits the process
  environment
- the three streams are `any`, because go declares them as `io.Reader` and
  `io.Writer`. the runtime dispatches on the concrete value: `*os.File` is
  handed to the child as a descriptor, while `*bufio.Reader`,
  `*strings.Reader`, `*bytes.Buffer`, `*bufio.Writer`, `*strings.Builder`, and
  `*bytes.Buffer` are read or written in the parent. standard input from an
  in-memory reader is buffered before the child starts and then written through
  a pipe on a thread, so a child that interleaves reading and writing cannot
  deadlock the parent
- `exec.LookPath` returns the resolved path and wraps a missing executable in
  an error that `errors.Is(err, exec.ErrNotFound)` recognises

m21 deviations:

- `exec.CommandContext`, `Cmd.StdoutPipe`, `Cmd.StdinPipe`, `Cmd.Process`,
  `Cmd.Cancel`, and `Cmd.WaitDelay` are not implemented
- `LookPath` does not report `exec.ErrDot` for a relative path element; the
  resolved path is returned as if the caller accepted it
- `ExitError.ProcessState` is not exposed; `ExitCode` and `Stderr` are
- a captured stream is delivered after the child exits, so a program that
  expects streaming interleaving between the child's stdout and its own writes
  sees the child's output in one batch

#### m22: crypto/hmac, crypto/rand, path/filepath

`crypto/hmac` wraps any of the streaming hash constructors with a `HashState`
that carries an inner and an outer core, so `Write`, `Sum`, `Reset`, `Size`,
and `BlockSize` behave like go's `hash.Hash`. a key longer than the block size
is hashed first, `Reset` restores both pads, and `hmac.Equal` compares in
constant time. the implementation reuses the existing md5, sha-1, sha-256,
sha-384, sha-512, sha-512/224, and sha-512/256 cores, so every mac matches go
byte for byte.

`crypto/rand.Read` fills the slice from `/dev/urandom`, retrying on `EINTR`,
and always fills the whole buffer on success.

`path/filepath` gains the remaining lexical and filesystem helpers:

- `Match` implements go's glob grammar: `*` never crosses a separator, `?`
  consumes one rune, `[a-c]` and `[^a-c]` are rune classes, and `\` escapes the
  next byte. a malformed pattern returns `syntax error in pattern`, including
  when the match would otherwise fail early
- `Glob` expands a pattern one directory at a time, ignores i/o errors the way
  go does, returns matches in sorted order, and validates the pattern before
  touching the filesystem
- `Rel` cleans both operands and walks their common prefix, producing `..`
  segments for the base and appending the target tail. mixed absolute and
  relative operands report `Rel: can't make <targ> relative to <base>`
- `EvalSymlinks` is a port of go's `walkSymlinks`: it resolves one component at
  a time, honours absolute and relative link targets, caps the walk at 255
  links (`EvalSymlinks: too many links`), and reports `lstat <component>:
  <reason>` for the first missing component and `not a directory` for a
  non-directory in the middle of the path
- `IsAbs`, `VolumeName`, `ToSlash`, `FromSlash`, and `HasPrefix` follow the
  unix behaviour: no volume prefix and slash conversion is the identity

m22 deviations:

- `hmac.New` accepts only the hash constructors the runtime already
  implements; an arbitrary `func() hash.Hash` value is rejected with a
  diagnostic
- `filepath.Glob` uses the host `stat`/`readdir` order rules, so it matches go
  on unix; the windows volume and separator handling is not modelled

#### m23: compress/flate, compress/zlib, compress/gzip

the deflate decoder is a direct implementation of rfc 1951. it handles stored,
fixed-huffman, and dynamic-huffman blocks, builds canonical code tables the
same way the zlib `puff` reference does, and copies matches one byte at a time
so an overlapping distance repeats the pattern exactly as the format requires.
a truncated stream reports `unexpected EOF`; an invalid code or distance
reports a flate error; partial output is retained so a caller can still inspect
what decoded before the failure.

one `CompressReader` backs all three packages:

- `flate.NewReader` returns a reader directly; `zlib.NewReader` and
  `gzip.NewReader` return `(reader, error)` and validate their headers at
  construction time (`zlib: invalid header`, `gzip: invalid header`)
- zlib checks the cmf/flg checksum, rejects a preset dictionary, and verifies
  the big-endian adler32 trailer (`zlib: invalid checksum`)
- gzip parses fextra, fname, fcomment, and fhcrc, verifies each member's
  little-endian crc32 and isize (`gzip: invalid checksum`), and decodes
  concatenated members on demand, so `Multistream(false)` still stops after
  the first member
- `Read`, `Close`, `Reset`, and gzip's `Multistream` follow go's signatures,
  and `io.ReadAll`, `io.Copy`, `io.WriteString`, and `fmt.Fprint*` dispatch to
  the readers and writers by concrete type

the writers emit stored (uncompressed) deflate blocks. that is a valid deflate
stream for every decoder, including go's, and it keeps the encoder small and
dependency free. a `Flush` closes the current block without ending the stream,
and `Close` emits the final block plus the zlib adler32 or gzip crc32/isize
trailer. compression levels are accepted and validated but do not change the
encoding. writing or closing twice reports `flate: closed writer`, and `Reset`
retargets a writer at a new sink.

m23 deviations:

- the writers use stored blocks only, so their output is larger than go's and
  does not depend on the requested level
- `flate.NewReader` and the zlib/gzip readers are typed as `*Reader` rather
  than the `io.ReadCloser` interface, because the subset has no interface
  values for streams
- `zlib.Reader.Reset` accepts and evaluates its dictionary argument but the
  preset dictionary is not installed
- `gzip.Reader.Header` is not exposed as a struct; the header name, comment,
  modification time, and os byte are parsed and validated but not readable
  from go code
- `gzip.Writer.Header` is not writable, so `Name`, `Comment`, and `ModTime`
  are not emitted into the header
- corrupt-input errors omit go's `before offset N` suffix for huffman damage,
  and the differential case compares only that decoding failed

#### m24: strconv formatting, quoting, and unquoting

`strconv.FormatFloat` implements the `f`, `e`, `E`, `g`, and `G` formats for
both bit sizes. with a negative precision it reuses the shortest round-trip
digits and re-renders them in the requested notation, so `'f'` keeps fixed
notation for very large and very small values while `'g'` switches to an
exponent at go's `-4` and `6` thresholds. with a non-negative precision it uses
the host's correctly rounded `printf` conversions, which agree with go,
including negative zero and the `+Inf`, `-Inf`, and `NaN` spellings. a 32-bit
size narrows to `float32` before the digits are chosen, so
`FormatFloat(float64(float32(0.1)), 'g', -1, 32)` is `0.1`.

the same helpers back the `Append` family: `AppendInt`, `AppendUint`,
`AppendBool`, `AppendFloat`, `AppendQuote`, `AppendQuoteToASCII`,
`AppendQuoteRune`, and `AppendQuoteRuneToASCII` grow the destination slice once
and write into its backing array, like go's `append`.

`QuoteToASCII` and `QuoteRuneToASCII` escape every non-ascii rune as `\uXXXX`
or `\UXXXXXXXX`, while `Quote` leaves printable runes as utf-8. the printable
test is shared with `fmt`'s `%q`, so both now escape non-printable unicode
instead of writing it raw.

`Unquote` accepts interpreted strings, rune literals, and raw strings. `\x`
and octal escapes append a raw byte, `\u` and `\U` append utf-8, surrogate and
out-of-range escapes report `invalid syntax`, and carriage returns are removed
from raw strings as the go spec requires. `QuotedPrefix` returns the leading
literal, `CanBackquote` follows go's raw-string rules, and `IsPrint` and
`IsGraphic` cover the common unicode categories.

m24 deviations:

- `FormatFloat` does not implement the `'x'` and `'X'` hexadecimal formats and
  panics with go's illegal-format message if asked for one
- `IsPrint` and `IsGraphic` approximate unicode's category tables with a
  range-based test rather than the full generated tables, so unassigned code
  points and some format characters may be classified differently
- `UnquoteChar`, `FormatComplex`, `ParseComplex`, and the `Append*ToGraphic`
  helpers are not implemented

#### m25: encoding/binary

`binary.Size`, `binary.Read`, and `binary.Write` resolve the encoded shape
from the static type of the argument and build a small runtime descriptor once
per call site. the descriptor records go's packed byte size and the c++ object
size separately, so a struct whose c++ layout has alignment padding still
decodes into the right field offsets: the decode loop walks the packed go
bytes and writes each field through its `offsetof`, while slices and arrays
stride by the c++ element size. `int`, `uint`, and `uintptr` are rejected just
as go rejects them, because their width depends on the machine, and untyped
constants take their default type first, so `Size(0)` is `-1` while
`Size(1.5)` is `8` and `Size('a')` is `4`.

`ByteOrder` is a plain value with a `native` marker, so `BigEndian`,
`LittleEndian`, and `NativeEndian` can be stored in variables, passed to
functions, and compared, and `NativeEndian.String()` reports its own name
while encoding in the host's byte order. the `Uint16`, `Uint32`, `Uint64`,
`PutUint*`, `AppendUint*`, and `String` methods work on all three values.

the varint helpers — `PutUvarint`, `PutVarint`, `Uvarint`, `Varint`,
`AppendUvarint`, and `AppendVarint` — share the same runtime as the m17
implementation and report go's truncated (`0, 0`) and overflow (`0, -(i+1)`)
results.

reads use `io.ReadFull` semantics, so an empty source reports `EOF` and a
short source reports `unexpected EOF`. a nil scalar destination reads first
and panics only when bytes actually arrived, matching go's fast path, while a
nil struct or slice destination reports `binary.Read: invalid type ...` without
reading. unsupported shapes report `binary.Read: invalid type <T>` and
`binary.Write: some values are not fixed-sized in type <T>` with the go
spelling of the type.

m25 deviations:

- an argument whose static type is an interface or a type parameter is rejected
  at compile time instead of being resolved dynamically at run time
- reading into a struct with a non-blank unexported field does not panic like
  go's reflect-based decoder does
- blank (`_`) struct fields are rejected when the struct is declared, so
  binary padding written through a blank field is not available
- type names in error messages for linked packages use the linker prefix
  heuristic rather than the original import path

#### m26: crypto/aes and crypto/cipher

`aes.NewCipher` accepts 16, 24, or 32-byte keys and builds a fips-197 key
schedule. `cipher.Block.Encrypt` and `Decrypt` operate on one 16-byte block,
and `BlockSize` reports 16. a wrong key length returns go's
`crypto/aes: invalid key size N`, and a short input or output block panics with
`crypto/aes: input not full block` and `crypto/aes: output not full block`.
`aes.BlockSize` is available as a constant.

the four `crypto/cipher` interfaces are modelled as concrete handles because
aes is the only block cipher in the subset. `cipher.NewCBCEncrypter` and
`NewCBCDecrypter` produce a `BlockMode` whose `CryptBlocks` streams across
calls; `cipher.NewCTR`, `NewOFB`, `NewCFBEncrypter`, and `NewCFBDecrypter`
produce a `Stream` whose `XORKeyStream` also keeps its position between calls.
all of them match the go panic texts, including `cipher.newcbcencrypter: iv
length must equal block size`, `cipher.newofb: ...`, `cipher.newcfb: ...`, the
aes-specific `bad IV length` from `NewCTR`, and the two distinct short-output
messages (`crypto/aes: len(dst) < len(src)` for ctr and
`crypto/cipher: output smaller than input` for cbc, ofb, and cfb).

`cipher.NewGCM`, `NewGCMWithNonceSize`, and `NewGCMWithTagSize` build
galois/counter mode over the same block. `Seal` appends ciphertext and a tag to
its destination, `Open` authenticates before decrypting and returns go's
`cipher: message authentication failed`, and `NonceSize` and `Overhead`
report the configured sizes. non-standard nonces go through the ghash-derived
j0 path, and the payload counter wraps at 32 bits like the reference
implementation. construction rejects tag sizes outside 12–16 and non-positive
nonce sizes with go's messages.

because the go types are interfaces, a zero value compares equal to `nil` and
panics with the nil dereference message when a method is called. assigning
`nil` to a `cipher.Block`, `BlockMode`, `Stream`, or `AEAD` variable is
supported, and `== nil` / `!= nil` lower to a check of the handle's zero
state.

m26 deviations:

- only aes is supported; a user-defined `cipher.Block` implementation cannot be
  passed to the mode constructors
- `aes.KeySizeError` is not exposed, so `errors.As` cannot recover it from an
  invalid-key error
- buffer overlap panics (`invalid buffer overlap`) are not detected
- `cipher.StreamReader` and `cipher.StreamWriter` are implemented from m37 on
  as value structs built with literals; `cipher.NewGCMWithRandomNonce` is still
  not implemented
- printing a cipher handle formats as `{}` rather than the concrete pointer
  that go prints, and json marshaling a struct with a cipher field reports an
  unsupported type instead of `{}`
- on a gcm tag mismatch the destination tail is not cleared, though the
  returned slice is still nil

#### m27: unicode/utf8, unicode/utf16, and path

`unicode/utf8` is a direct port of the reference decoder: the 256-entry
first-byte table and the sixteen accept ranges are copied verbatim, so
`Valid`, `ValidString`, `DecodeRune`, `DecodeRuneInString`, `DecodeLastRune`,
`DecodeLastRuneInString`, `FullRune`, `FullRuneInString`, and `RuneCount`
agree with go on ascii, multi-byte runes, truncated sequences, stray
continuation bytes, overlong encodings, and surrogate code points. the
decoder reports `RuneError` with width 1 for an invalid byte and width 0 for an
empty input, exactly like the reference implementation.

`RuneLen`, `ValidRune`, `EncodeRune`, and `AppendRune` share the same rules:
negative runes, surrogates, and values above `MaxRune` are invalid, and
encoding an invalid rune writes the three-byte replacement character. the
`RuneError`, `RuneSelf`, `MaxRune`, and `UTFMax` constants are exported.

`unicode/utf16` implements `IsSurrogate`, `DecodeRune`, `EncodeRune`,
`RuneLen`, `Encode`, `AppendRune`, and `Decode`. surrogate pairs combine with
go's exact precedence (`((r1-surr1)<<10 | (r2-surr2)) + 0x10000`), unpaired
surrogates decode to `U+FFFD`, and `Encode` and `AppendRune` substitute the
replacement character for invalid runes.

`path` gains `Split`, `IsAbs`, `Match`, and `ErrBadPattern`. matching reuses
the same glob engine as `path/filepath`, so `*`, `?`, character classes,
negation, ranges, escapes, and the `syntax error in pattern` failure agree,
while `path.ErrBadPattern` and `filepath.ErrBadPattern` keep distinct
identities for `errors.Is`.

`filepath.Dir` and `filepath.Ext` were corrected while adding these: `Dir`
walks back to the separator that follows the last element and then cleans the
prefix through it, so `Dir("a//b/")` is `"a/b"`, and `Ext` scans backward from
the end of the raw path, so a trailing separator never contributes an
extension.

m27 deviations:

- `utf8.EncodeRune` requires a destination with room for four bytes and panics
  with a slice bounds message instead of go's runtime panic text
- `path` and `filepath` both assume a unix host; the windows volume and
  separator branches are not modelled
- `filepath.Match` and `path.Match` accept the same patterns, but the
  filesystem separator is always `/`

#### m28: math/rand

`math/rand` is a direct port of the reference generator rather than a
replacement. `NewSource` builds go's 607-word lagged fibonacci register, seeded
through the same multiplicative congruential step (`48271*x mod (2^31-1)`) and
the same 607-entry `rngCooked` table, so `NewSource(seed)` produces the exact
stream go produces for every seed, including the zero remap to `89482311` and
the wrap of negative seeds. `Int63`, `Uint32`, `Uint64`, `Int31`, `Int`,
`Int63n`, `Int31n`, `Intn`, `Float64`, `Float32`, `Perm`, `Shuffle`, and `Read`
are implemented over that source with go's own rejection loops, power-of-two
masking, inside-out permutation, and carried `readVal`/`readPos` byte
remainder.

`Shuffle` uses the internal lemire multiply-shift `int31n` for indices below
`2^31-1`, so the value stream matches go even though `Int31n` itself keeps the
older modulo algorithm. `NormFloat64` and `ExpFloat64` port the ziggurat
tables `kn`/`wn`/`fn` and `ke`/`we`/`fe` verbatim, and `NewZipf`/`Uint64`
reproduce go's rejection sampler over `h`, `hinv`, and the squeeze test.

`rand.Source` and `rand.Source64` are modelled as one source handle, so a nil
source compares equal to `nil` and panics with the nil dereference text when a
method is called through it. a zero `rand.Rand` has a nil source and behaves
the same way, while a nil `*rand.Zipf` panics `rand: nil Zipf`. the argument
range panics (`invalid argument to Intn`, `Int63n`, `Int31n`, and `Shuffle`)
and the `makeslice` panic for a negative `Perm` size match go.

m28 deviations:

- go 1.24 seeds the package-level generator from the runtime and makes
  `rand.Seed` a no-op; this port seeds the package-level generator with one
  and keeps `rand.Seed` meaningful, so top-level programs are deterministic
  but their values differ from a go 1.24 build
- only the built-in source is supported; a user type that implements
  `rand.Source` cannot be passed to `rand.New`
- `rand.Source64` is accepted by `rand.New` and offers `Uint64`, but the two
  interfaces share one handle type, so an assignment between them is not
  checked separately

#### m29: encoding/base32 and encoding/ascii85

`encoding/base32` is a full port of the reference encoding. `NewEncoding`
validates the alphabet with the same three panics (length, newline, duplicate
symbols), `WithPadding` validates the padding rune and returns a fresh copy so
the `StdEncoding` and `HexEncoding` singletons never change, and
`EncodedLen`/`DecodedLen` use the padded and unpadded formulas separately.
`Encode` reproduces the two-load five-byte quantum and the reverse-order
partial quantum, `Decode` walks the same eight-symbol quantum with the five
legal padding lengths, the rejection of the 1, 3, and 6 symbol partials, and
the exact `illegal base32 data at input byte N` position; `\r` and `\n` are
stripped before decoding just as `stripNewlines` does. `DecodeString`,
`AppendEncode`, and `AppendDecode` build on those, so the custom alphabet,
`NoPadding`, and non-default padding character cases all agree with go.

`encoding/ascii85` covers the one-shot api: `Encode` packs four bytes into
five base-85 digits with the `z` shortcut for an all-zero block, and `Decode`
reverses it, ignoring bytes at or below space, discarding the counters when it
returns a `CorruptInputError`, padding the final partial block with digit 84
when `flush` is set, and stopping silently when the destination has fewer than
four bytes of room. from m35 on the streaming handles wrap the same core.

m29 deviations:

- `base32.NewEncoder` and `base32.NewDecoder` are supported from m35 on over
  the concrete io handles; the `io.Writer`/`io.Reader` interfaces themselves
  are still not named types
- `ascii85.NewEncoder` and `ascii85.NewDecoder` are also supported from m35 on
- `AppendEncode` and `AppendDecode` always return a freshly allocated buffer,
  so the byte values match but the capacity of the result does not
- a destination shorter than the encoded output panics with a plain
  `index out of range` instead of go's `index out of range [N] with length M`

#### m30: net/url

`net/url` is a direct port of the reference package rather than a wrapper
around a host library. escaping reproduces go's character classes exactly:
unreserved bytes stay unescaped, a path keeps `$&+,/:;=@` and escapes `?`,
a path segment also escapes `/`, `;`, and `,`, userinfo keeps the
sub-delimiters but escapes `@`, `/`, `?`, and `:`, the query component escapes
every reserved byte and turns a space into `+`, and a fragment keeps `!()*`.
`QueryEscape`, `PathEscape`, `QueryUnescape`, and `PathUnescape` use those
modes, and the unescape error text (`invalid URL escape "%zz"` and
`invalid URL escape "%2"`) matches go.

`url.Parse` runs the same state machine as the reference: it strips the
fragment first, splits the scheme only when the colon is followed by a valid
remainder, parses the authority with `[::1]` brackets and an optional port,
validates the userinfo for unescaped reserved characters, rejects control
bytes, and preserves `RawPath`/`RawFragment` when the escaped form differs
from the decoded one. `ParseRequestURI` adds the request-uri restrictions, so
a relative path without a scheme is accepted but a fragment is rejected.
`url.Parse` returns `(*url.URL, error)` and `ParseRequestURI` the same pair.

`url.URL` exposes the eleven exported fields in declaration order (`Scheme`,
`Opaque`, `User`, `Host`, `Path`, `RawPath`, `OmitHost`, `ForceQuery`,
`RawQuery`, `Fragment`, `RawFragment`) for both selection and composite
literals. `String`, `Redacted`, `EscapedPath`, `EscapedFragment`,
`RequestURI`, `Hostname`, `Port`, `IsAbs`, `Query`, `Parse`, `ResolveReference`,
and `JoinPath` follow the reference implementations, including the
`host:port` split for ipv6, the empty-`Opaque` special case, the `?` that a
`ForceQuery` adds, and the `%2f` retention that `EscapedPath` uses when
`RawPath` is a valid encoding of `Path`. `ResolveReference` ports
`resolvePath` with its dot-segment removal and its trailing-slash rule, and
`JoinPath` cleans the joined path the same way.

`url.Values` is go's `map[string][]string`, so it keeps every ordinary map
operation: indexing, comma-ok reads, assignment, `len`, and `range`. on top of
that it provides `Get`, `Set`, `Add`, `Del`, `Has`, and `Encode`; `Encode`
sorts the keys and escapes both keys and values through the query component
rules, keeping each value list in insertion order. `url.ParseQuery` splits on `&`, decodes `+` as a space, and
returns the first unescape error alongside the values it already collected.
`url.User`, `url.UserPassword`, and `url.JoinPath` mirror their reference
signatures.

m30 deviations:

- `url.Error` is not modelled as a type, so `errors.As` cannot recover the
  wrapped operation, url, and cause; a parse failure is a plain error whose
  text matches `parse "raw": message`
- `url.Userinfo` has no exported fields, so a `url.Userinfo{...}` literal
  cannot set `Username` or `password`
- a write through a nil `url.Values` allocates a map instead of panicking, the
  same nil-map behaviour the rest of the map subset uses
- `%v` on a `*url.URL` or `url.Userinfo` prints `{}` or `<nil>` rather than
  go's struct form
- ranging over `url.Values` visits keys in sorted order instead of go's
  randomised map order

#### m31: math/rand/v2

`math/rand/v2` is a direct port of the reference generators. `rand.NewPCG`
keeps the 128-bit pcg-dxsm state and advances it with the exact
`state = state*mul + inc` step, including the `bits.Mul64`/`bits.Add64` carry
behaviour, then applies the dxsm double-xorshift-multiply output function.
`rand.NewChaCha8` ports the generic block function from
`internal/chacha8rand`: four chacha8 blocks are computed together with the
same column-interleaved quarter rounds the assembly uses, the counter
advances by four per refill, and the state reseeds from the last four
generated words before the sixteenth block for forward secrecy. `ChaCha8.Read`
interleaves with `Uint64` through the same eight-byte remainder buffer the
reference keeps.

`rand.Rand` wraps either source and implements the whole method set:
`Int64`, `Uint64`, `Uint32`, `Int32`, `Int`, `Uint`, `Int64N`, `Uint64N`,
`Int32N`, `Uint32N`, `IntN`, `UintN`, `Float64`, `Float32`, `Perm`,
`Shuffle`, `NormFloat64`, and `ExpFloat64`. bounded values use go's exact
lemire multiply-shift rejection step, with the power-of-two mask fast path.
`Perm` and `Shuffle` walk the slice from the end. the normal and exponential
samplers reuse the ziggurat tables from the `math/rand` port, so their
acceptance thresholds are bit-identical. `rand.NewZipf` reproduces the
reference rejection sampler and returns nil for `s <= 1` or `v < 1`; calling
`Uint64` on that nil panics with `rand: nil Zipf`.

the package-level helpers (`rand.Int64N`, `rand.Perm`, and so on) forward to
one global generator behind a mutex, the same shape as the v1 port. generic
`rand.N(5)` infers an integer type from its argument and uses go's bounded
draw on that global generator.

m31 deviations:

- the package-level generator is seeded with a fixed pcg(1, 2) stream instead
  of go's runtime-random seed, so a program using only the package helpers is
  reproducible rather than different on every run
- `rand.Source` is not modelled; `rand.New` accepts `*rand.PCG`,
  `*rand.ChaCha8`, or nil
- `rand.N` infers its type from the argument; explicit `rand.N[int](...)` is
  not supported yet
- `PCG` and `ChaCha8` do not provide `MarshalBinary`, `AppendBinary`, or
  `UnmarshalBinary`

#### m32: sync.map, sync.pool, and sync.cond

the remaining `sync` values are modelled with the same shared-state handles as
the locks. `sync.Map` keeps a flat vector of `any` key/value pairs behind one
mutex, so `Store`, `Load`, `LoadOrStore`, `LoadAndDelete`, `Delete`, `Swap`,
`CompareAndSwap`, `CompareAndDelete`, `Clear`, and `Range` all see one
consistent map. `Range` copies the entries under the lock and then invokes the
callback outside it, so the callback may call back into the map. equality is
the runtime's dynamic `any` comparison, which is what go uses for interface
keys. `sync.Pool` keeps a free list and an optional `New` constructor; the
exported `New` field is a proxy over shared state, so `p.New = f` through a
copied handle updates the one pool, and `Get` falls back to `New` when the list
is empty. `sync.Cond` waits on an internal condition variable and unlocks the
user `*sync.Mutex` or `*sync.RWMutex` around the wait, releasing the internal
lock before re-acquiring the user lock so a signaler that already holds the
user lock cannot deadlock against the waiter. `sync.NewCond` accepts either
locker, and a method call through a nil `*sync.Mutex`, `*sync.Map`, or
`*sync.Cond` panics with go's nil pointer text instead of crashing.

m32 deviations:

- `sync.Map.Range` visits entries in insertion order rather than go's
  randomised map order
- `sync.Map` is a flat vector, so lookups are linear instead of go's optimised
  read-mostly map
- `sync.Cond` only accepts `*sync.Mutex` or `*sync.RWMutex` as its `Locker`;
  a nil or user-defined locker is rejected at compile time

#### m33: io composition

the `io` adapters are modelled over the same concrete streams the runtime
already supports. `io.MultiWriter` fans a write out to every sink in order and
turns a short write into `io.ErrShortWrite`; `io.TeeReader` copies each
successful read into a sink before returning it; `io.LimitReader` caps a
source at n bytes and reports `io.EOF` afterwards, including for a zero or
negative limit; `io.MultiReader` concatenates sources and drops each one once
it reports `io.EOF`; and `io.NopCloser` adds a no-op `Close`. a wrapper holds
its underlying stream as a callable built by `io_reader_fn`/`io_writer_fn`,
which are overloaded for every concrete reader and writer, so the wrappers
compose freely with each other and with the existing helpers. `io.ReadAll`,
`io.Copy`, `io.CopyN`, `io.WriteString`, `io.ReadFull`, `io.ReadAtLeast`, and
`fmt.Fprint`/`Fprintln`/`Fprintf` all accept them.

m33 deviations:

- `io.Reader`, `io.Writer`, and the other io interfaces are not modelled as
  named types; a wrapper has the concrete handle type inferred from `:=`, and
  passing one through a user-defined interface is not supported
- `io.MultiWriter` has `Write` only, matching the `io.Writer` value go returns;
  `WriteString` is not available on the wrapper
- `io.Pipe`, `io.SectionReader`, `io.OffsetWriter`, and `io.ReadAll` on
  user-defined readers are not implemented

#### m34: streaming base64 encoders and decoders

`base64.NewEncoder` and `base64.NewDecoder` build handles over the concrete io
streams introduced in m33. the encoder buffers one or two source bytes until a
three-byte quantum is complete, writes each encoded quantum to its sink, and
flushes the remainder on `Close` using the encoding's padding mode, so the raw
encodings produce an unpadded tail instead of go's invalid-length error. the
decoder strips `\r` and `\n`, decodes one four-character quantum at a time with
the same `decodeQuantum` step as the one-shot helpers, and reports a short
final quantum as `io.ErrUnexpectedEOF` while a corrupt character in a complete
quantum keeps its byte position. errors are sticky: every later `Read` reports
the same error, as go's decoder does. the handles compose with `io.ReadAll`,
`io.Copy`, `io.WriteString`, and `fmt.Fprint`/`Fprintln`/`Fprintf`.

m34 deviations:

- the decoder reads its whole source once on the first `Read`; a writer that
  appends to the source after decoding starts is not seen
- an error is returned on a separate `Read` from the decoded bytes that precede
  it, where go may return both from the same call
- `base64.Encoder` and `base64.Decoder` are internal handle types, so passing
  them through a user-defined interface is not supported
- `AppendEncode` and `AppendDecode` remain unsupported
- `io.ReadAll` now returns bytes read before an error; the m33 wrappers and
  the streaming base64 decoder both follow go's partial-result behaviour

#### m35: streaming base32 and ascii85 encoders and decoders

`base32.NewEncoder`, `base32.NewDecoder`, `ascii85.NewEncoder`, and
`ascii85.NewDecoder` extend the streaming handle pattern to the remaining
encoding packages. a base32 encoder buffers five source bytes per quantum and
flushes the tail with the encoding's padding mode, so `StdEncoding`,
`HexEncoding`, and `WithPadding(NoPadding)` all stream correctly. its decoder
strips `\r` and `\n`, counts only non-newline symbols, and maps a short final
padded group to `io.ErrUnexpectedEOF` where the one-shot `DecodeString` reports
a corrupt byte, while a corrupt symbol in a complete group keeps its byte
position. an ascii85 encoder buffers four bytes and preserves the all-zero `z`
shortcut across write boundaries; its decoder runs the one-shot `Decode` with
`flush` set and serves the decoded bytes before its sticky error. all four
handles compose with `io.ReadAll`, `io.WriteString`, and the `fmt.Fprint`
family.

m35 deviations:

- both decoders read their entire source once on the first `Read`; a writer
  that appends after decoding starts is not seen
- an error is returned on a separate `Read` from the bytes that precede it,
  where go may return both from the same call
- `base32.Encoder`/`Decoder` and `ascii85.Encoder`/`Decoder` are internal handle
  types, so passing them through a user-defined interface is not supported
- `base32.Encoding.AppendEncode`/`AppendDecode` are supported on the encoding
  subset. `encoding/ascii85` has no `AppendEncode`/`AppendDecode` in go's
  stdlib, so none are exposed here
- the ascii85 streaming decoder does not stop at a `~>` end marker (go's
  `NewDecoder` rejects it as `illegal ascii85 data at input byte N` too)
- the base32 decoder's error position for a corrupt symbol after valid data is
  reported by the one-shot decoder, matching go's byte count for the cases in
  the differential suite

#### m36: joined errors and multiple `%w`

`errors.Join` collects its non-nil error arguments into one error whose message
is their messages separated by newlines, matching go's `joinError`. it returns
nil when every argument is nil, and even a single non-nil argument is wrapped
so the result is never identical to an argument. the result exposes
`Unwrap() []error`, so `errors.Is` and `errors.As` walk every cause while
`errors.Unwrap` reports nil, exactly as for go's multi-error shapes.

`fmt.Errorf` now records every `%w` operand. a single `%w` keeps the previous
`Unwrap() error` behaviour; two or more build an `Unwrap() []error` list whose
message is the full formatted text. explicit indices are sorted and repeated
operands deduplicated as go does. joins and wraps compose in either order, and
`errors.Is` still recognises os errno sentinels through the whole tree.

m36 deviations:

- a custom `Is`, `As`, or `Unwrap` method is still not consulted; the walk uses
  only the causes recorded by `%w` and `Join`
- a non-error `%w` operand formats like `%v` instead of go's
  `%!w(type=value)` marker, a pre-existing formatter limitation
- a typed nil pointer wrapped by `%w` or `Join` keeps its `<nil>` message rather
  than reproducing go's interface-nil distinction
- `errors.Join` validates each argument statically against `error`, so a value
  whose `Error` method is only visible through a non-empty interface may be
  rejected where go accepts it

#### m37: cipher.streamreader and cipher.streamwriter

go's stream adapters are exported value structs with value receiver methods,
not constructors, so this milestone models the literal api directly:

```go
r := cipher.StreamReader{R: src, S: cipher.NewCTR(block, iv)}
w := &cipher.StreamWriter{S: cipher.NewCTR(block, iv), W: &buf}
```

both keyed and unkeyed literals are checked field by field. `S` must be a
`cipher.Stream` (the shared state behind the ctr, ofb, cfb encrypter and cfb
decrypter modes), `R` must be a readable stream and `W` a writable one, and
`Err` must be assignable to `error`. `nil` is accepted for any field as it is
in go. a value literal emits a value factory call, while `&T{...}` heap
allocates it just like any other go composite, so a pointer to a value also
has the methods. the adapters work with `io.ReadAll`, `io.Copy`,
`io.WriteString`, the `fmt.Fprint` family, direct `Read`/`Write` calls and
`StreamWriter.Close`. a reader xors only the bytes the source actually
returned, preserving eof with data; a writer xors into a scratch buffer and
returns `io: short write` when the sink accepts fewer bytes without an error.

m37 deviations:

- the `S` field must be one of the built-in cipher streams; a user-defined
  implementation of `cipher.Stream` cannot be plugged in
- `R` and `W` are stored as erased callables, so their fields cannot be read
  back or reassigned after construction; `S` and the writer's `Err` can
- `StreamWriter.Close` is a no-op because the concrete sinks used here do not
  implement `io.Closer`; go closes the sink when it does
- a nil `R`, `W`, or `S` panics with the runtime nil dereference message rather
  than go's interface-nil panic text

#### m38: context, timers and tickers

m38 adds the cancellation tree and the timer family that feeds it:

```go
ctx, cancel := context.WithTimeout(context.Background(), 20*time.Millisecond)
defer cancel()
select {
case <-ctx.Done():
    fmt.Println(ctx.Err())
case <-time.After(time.Second):
}
```

`context.Context` is a value handle over shared state. `Background`, `TODO`,
`WithCancel`, `WithCancelCause`, `WithDeadline`, `WithDeadlineCause`,
`WithTimeout`, `WithValue`, `WithoutCancel`, `AfterFunc`, and `Cause` all work.
the four interface methods `Deadline`, `Done`, `Err`, and `Value` are checked
with go's signatures; `WithValue` children delegate the other three methods to
their parent, exactly like go's `valueCtx`. cancellation walks the child tree
and closes every descendant's `Done` channel. `context.Canceled` and
`context.DeadlineExceeded` are stable sentinel errors, and `Cause` follows the
unwrap chain so `WithCancelCause` and `WithDeadlineCause` can carry a custom
reason while `Err` keeps the sentinel identity.

`time.After`, `time.Tick`, `time.NewTimer`, `time.NewTicker`, and
`time.AfterFunc` return real channels or handles. `Timer.C` and `Ticker.C` are
typed `<-chan time.Time` fields, and `Stop`/`Reset` reproduce go's return
values. a bare receive statement `<-ch` is now accepted wherever go allows it.
each timer owns a thread and a generation counter, so `Stop` and `Reset`
discard stale wakeups instead of delivering an old tick.

m38 deviations:

- each timer and ticker uses one host thread; go multiplexes them onto the
  runtime scheduler. very large numbers of timers therefore cost more here.
- `select` still tries its cases in source order rather than choosing a ready
  case at random, so a cancelled context wins deterministically when it is
  listed first.
- a ticker's buffered channel drops a tick when nobody is receiving, which
  matches go, but the receive is polled by `select` rather than registered as a
  waiting receiver.
- `context.Context` is a concrete runtime value, so a user-defined type cannot
  implement it and be passed where a `context.Context` is expected.

#### m39: os/signal, process signals and security hardening

m39 adds process signal delivery and a repository-wide security audit pass:

```go
ch := make(chan os.Signal, 1)
signal.Notify(ch, syscall.SIGUSR1)
go func() {
    syscall.Kill(os.Getpid(), syscall.SIGUSR1)
}()
fmt.Println(<-ch)
signal.Stop(ch)
```

`signal.Notify`, `Stop`, `Ignore`, `Reset`, `Ignored`, and `NotifyContext` are
implemented, together with `os.Interrupt`, the `syscall.SIG*` constants,
`os.Getpid`, and `syscall.Kill`. `os.Signal` and `syscall.Signal` share one
runtime value type, so channels and constants compose naturally.

delivery uses an async-signal-safe self-pipe. the c signal handler only saves
`errno` and writes one byte to a nonblocking pipe; a detached dispatcher thread
reads the pipe and delivers to registered channels under the registry mutex.
no allocation, locking, or c++ object work happens in the handler. signal
sends to registered channels are nonblocking, so a full channel drops the
notification as go does. `NotifyContext` cancels with `context.Canceled`, and
its stop function unregisters the internal channel before cancelling.

m39 deviations:

- `SIGKILL` and `SIGSTOP` cannot be caught by posix and are rejected.
- signal delivery is coalesced by the self-pipe; multiple identical signals
  arriving before the dispatcher runs may be delivered once, matching go's
  nonblocking delivery.
- `select` still evaluates ready cases in source order, and receive arms poll
  channels instead of registering as waiting receivers.
- `syscall.Kill` reports a simplified `"kill <pid>"` error instead of libc's
  `strerror` text, because `strerror` is not thread-safe.
- `signal.Reset` restores the underlying handler but does not clear an
  explicit `signal.Ignore` decision, matching go's observed behavior.

#### m40: stdlib additions (container/ring, html, crypto/subtle, io/fs, encoding/pem, text/tabwriter)

this batch is a handy pile of stdlib bits that are easy to model on top of the
existing runtime and c++17/posix primitives.

`container/ring` is supported as a circular list handle. `ring.New(n)` returns a
ring with `n` elements, or `nil` when `n <= 0`. `Len`, `Next`, `Prev`, `Move`,
`Do`, `Link`, and `Unlink` work, and `Value` is exposed as a readable/writable
field of type `any`. the ring operations preserve go's linked-ring behavior for
the covered cases, including linking/unlinking subrings and iterating with
`Do`.

`html` supports `EscapeString` and `UnescapeString` for the common text
escaping/unescaping cases the tests rely on.

`crypto/subtle` supports the constant-time helpers `ConstantTimeCompare`,
`ConstantTimeByteEq`, `ConstantTimeEq`, `ConstantTimeLessOrEq`,
`ConstantTimeSelect`, and `ConstantTimeCopy`.

`io/fs` is still pretty damn partial, but it is not empty: `ValidPath`, the
sentinel errors `ErrInvalid`, `ErrPermission`, `ErrExist`, `ErrNotExist`, and
`ErrClosed`, and `fs.FileMode` are available. `fs.FileMode` is a named
`uint32_t` (same bit layout as `os.FileMode`) with the usual constants
(`ModeDir`, `ModeAppend`, `ModeExclusive`, `ModeTemporary`, `ModeSymlink`,
`ModeDevice`, `ModeNamedPipe`, `ModeSocket`, `ModeSetuid`, `ModeSetgid`,
`ModeCharDevice`, `ModeSticky`, `ModeIrregular`, `ModeType`, `ModePerm`),
conversions like `fs.FileMode(0755)`, and methods `IsDir`, `IsRegular`,
`Perm`, `Type`, and `String`. filesystem interfaces, `DirEntry`, `FileInfo`,
walkers, and richer `fs` behavior are not implemented yet.

`encoding/pem` supports the core block api: `pem.Block` with `Type`, `Headers`
(`map[string]string`), and `Bytes` (`[]byte`), plus `EncodeToMemory`,
`Decode`, and `Encode`. keyed and positional struct literals for `pem.Block`
work, including `&pem.Block{...}`. `Decode` returns `(nil, data)` when no
decodable pem block is found, including blocks whose base64 body is corrupt,
and `rest` is the remaining input after the decoded block when decoding
succeeds. headers are emitted in deterministic sorted order when encoding.

`text/tabwriter` is in for the common elastic tabstop stuff. `NewWriter`,
`Init`, `Write`, and `Flush` work, the flag constants (`FilterHTML`,
`StripEscape`, `AlignRight`, `DiscardEmptyColumns`, `TabIndent`, `Debug`,
`Escape`) are exposed, and you can write to a `*tabwriter.Writer` through
`fmt.Fprint`, `fmt.Fprintln`, and `fmt.Fprintf` like usual. buffered output
is formatted on `Flush` so columns can line up across lines.

m40 deviations and limitations:

- `container/ring` is covered for the core operations above; less common api
  corners may still be missing.
- `io/fs` now exposes `ValidPath`, the listed sentinel errors, and `fs.FileMode`
  (constants, conversions, and `IsDir`/`IsRegular`/`Perm`/`Type`/`String`), but
  most of `io/fs` is still unsupported (`DirEntry`, `FileInfo`, `FS` interfaces,
  glob/walk/read helpers, etc.).
- `encoding/pem` implements the common encode/decode path but not every obscure
  parsing edge case go accepts; malformed or unusual pem inputs outside the
  covered cases may differ.
- `text/tabwriter` covers the basic padding/alignment path (including debug
  bars and `FilterHTML` width handling) but not every corner of go's elastic
  tabstop behavior. `StripEscape`, `DiscardEmptyColumns`, and `TabIndent` are
  best-effort and can differ in spacing or layout from go in trickier cases.
  fancy writer setups beyond the usual `io.Writer` targets may not be wired.
- no external crypto or compression libraries are added; support stays within
  c++17, the c++ standard library, and posix.

#### m41: stdlib additions (io/ioutil)

`io/ioutil` is wired up for the common compatibility wrappers: `ReadFile`,
`WriteFile`, `ReadAll`, `ReadDir`, `TempDir`, `TempFile`, `NopCloser`, and
`Discard`. these map onto the existing `os`/`io` runtime helpers, so behavior
stays in line with the already supported pieces.

m41 deviations and limitations:

- `ioutil.ReadDir` returns `([]os.FileInfo, error)` in this subset. go returns
  `[]fs.FileInfo`; `io/fs` is still incomplete here, so `os.FileInfo` is the
  practical compatible type.

#### m42: stdlib additions (compress/lzw)

`compress/lzw` now supports `NewReader`, `NewWriter`, and the `LSB`/`MSB`
order constants. readers and writers provide the expected `Read`, `Write`, and
`Close` methods and work with the existing `io` helpers.

m42 deviations and limitations:

- only the standard go `compress/lzw` stream format is targeted (the same one
  go implements). it is a pure c++17 implementation with no external deps.

#### m43: stdlib additions (hash/maphash)

`hash/maphash` is wired up for the core seed and hash api: `MakeSeed`,
`Bytes`, `String`, `Hash`, and `Seed`. `Hash` supports `SetSeed`, `Seed`,
`Reset`, `Write`, `WriteString`, `WriteByte`, `Sum`, `Sum64`, `BlockSize`, and
`Size`, and you can use a `*maphash.Hash` as an `io.Writer` through the
existing helpers. zero values and empty composite literals like `maphash.Hash{}`
and `maphash.Seed{}` work, and seeds compare with `==`/`!=` the way you would
expect.

m43 deviations and limitations:

- this is a pure c++17 runtime hash, not go's aesenc/asm-backed `maphash`
  implementation. hash values are consistent within the program and match
  between `Bytes`/`String` and `Hash` for the same seed, but the actual numeric
  values do not match go's bytes. since `hash/maphash` does not promise stable
  values across processes or implementations, differential tests stick to
  behavior instead of hardcoding go's hash numbers.
- `BlockSize` reports 128 and `Size` reports 8 to match go1.24.4's interface
  behavior for this package.
- the seed representation and `MakeSeed` randomness come from the c++ runtime,
  so seed bit patterns are not go-compatible (again, not a stable contract).

#### m44: stdlib additions (path/filepath islocal and localize)

`path/filepath` now supports `IsLocal` and `Localize` with unix/path semantics
as implemented by this runtime: lexical locality checks for `IsLocal`, and
`Localize` accepts local lexical paths (including `.`) while rejecting absolute
paths, escapes, and non-lexical forms like empty/`.`/`..` elements and extra
separators (e.g. `a//b`, `a/`, `a/./b`).

m44 deviations and limitations:

- behavior is lexical and targeted at posix/linux paths; windows-specific
  rules (reserved names, drive/volume edge cases, separator conversion nuances)
  are not modeled.

#### m45: stdlib additions (mime/quotedprintable)

`mime/quotedprintable` is wired up with the core reader/writer bits:
`NewReader`, `NewWriter`, `Reader.Read`, `Writer.Write`, `Writer.Close`, and
the `Writer.Binary` field. readers and writers plug into the existing io
helpers (`io.ReadAll`, io copy paths, etc.) through the runtime io dispatch.

m45 deviations and limitations:

- this follows rfc 2045 quoted-printable behavior and matches go1.24.4 on the
  differential cases we cover (soft line breaks, hard breaks, `=XX` decoding,
  trailing whitespace handling in text mode, and binary mode output), but it's
  still a fresh runtime implementation so weird edge cases or exact error text
  outside tested paths may differ a bit from go.
- only the `mime/quotedprintable` package api listed above is supported for now.

#### m46: stdlib coverage confirmations (cmp, path, unicode, errors, slices, maps, math/rand/v2)

added differential coverage for a bunch of packages that are already wired up
and behaving like go on the tested bits:

- `cmp`: `Compare`, `Less`, and `Or` work for the basic ordered/comparable
  cases covered (including variadic `Or` calls). explicit generic type
  instantiation forms like `cmp.Or[T](...)` may still be limited.
- `path`: core slash-path helpers covered (`Clean`, `Base`, `Dir`, `Ext`,
  `IsAbs`, `Join`, `Split`, `Match`, and `ErrBadPattern` behavior in match).
- `unicode`: basic rune classification and case conversion helpers covered
  (`IsLetter`, `IsDigit`, `IsSpace`, `IsUpper`, `IsLower`, `IsPunct`,
  `IsControl`, `IsPrint`, `ToUpper`, `ToLower`, `ToTitle`) for the tested
  inputs.
- `errors`: `Join`, `Is`, and `Unwrap` behavior covered alongside existing
  `errors.New` support.
- `slices`: covered `Sort`, `IsSorted`, `Contains`, `Index`, `Clone`,
  `Equal`, and `Reverse` on simple slice cases.
- `maps`: covered `Clone` and `Equal` on simple map cases.
- `math/rand/v2`: covered basic pcg source usage with `rand.New`,
  `rand.NewPCG`, `IntN`, `Uint64`, and `Float64` producing deterministic
  results for the tested seed.
- `compress/flate`, `compress/gzip`, `compress/zlib`, and `compress/lzw`:
  covered basic writer/reader round-trips through the supported stream apis.
- `html`: covered `EscapeString` and `UnescapeString` on the tested cases.
- `encoding/csv`: covered basic `NewReader` + `ReadAll` on simple csv input.

m46 deviations and limitations:

- this milestone mostly locks in and documents existing behavior with
  differential tests; it does not claim full api coverage for these packages.
- `cmp.Or` with explicit type arguments and broader generic/constraint edge
  cases are not fully covered yet.
- `unicode` coverage is limited to the specific helpers/cases tested here, not
  the full unicode data/table surface.
- compress/html/csv coverage here is only the basic paths exercised by the new
  differential cases.

m47 adds core `mime` support, makes `bufio` less picky about readers and
writers, and locks in a bunch of already-working std bits with differential
cases:

- `mime` now supports `ParseMediaType`, `FormatMediaType`, `TypeByExtension`,
  `ExtensionsByType`, `AddExtensionType`, and the `ErrInvalidMediaParameter`
  sentinel. the runtime parses and formats rfc 2045/2231 style media types and
  parameters, and the extension registry is seeded with builtins then filled
  from the system mime database on unix (`/usr/local/share/mime/globs2`,
  `/usr/share/mime/globs2`, or `/etc/mime.types` and friends) so host results
  line up better with go. `text/*` types without an explicit charset get a
  `charset=utf-8` parameter like go does.
- `bufio.NewReader`, `NewReaderSize`, `NewScanner`, `NewWriter`, and
  `NewWriterSize` accept generic `io.Reader`/`io.Writer` values instead of only
  `*os.File`. the runtime `BufReader`, `Scanner`, and `BufWriter` now read and
  write through generic io function adapters (`io_read_raw`/`io_write_raw`)
  while keeping `*os.File` working the same way. diagnostics for bad argument
  types now say `want io.Reader` or `want io.Writer`.
- differential cases cover the new `mime` surface and basic but real uses of
  `encoding/ascii85`, `encoding/base32`, `encoding/binary` (tested scalar
  read/write paths), `hash/adler32`, `hash/crc32`, `hash/crc64`, `hash/fnv`,
  `math/bits`, `context` (background/cancel basics), `container/list` (basic
  push/insert/remove/iterate ops), and `log` (`New` writing to a buffer with
  flags 0).
- `os/user` now has posix-backed support for `Current`, `Lookup`, `LookupId`,
  `LookupGroup`, and `LookupGroupId`, returning `*user.User` / `*user.Group`
  with the usual string fields (`Uid`, `Gid`, `Username`, `Name`, `HomeDir` for
  users; `Gid`, `Name` for groups) plus `error`. the runtime uses the reentrant
  `getpw*`/`getgr*` lookups on unix.
- `index/suffixarray` now supports the basic `New`, `(*Index).Lookup`, and
  `(*Index).Bytes` calls, so simple substring search over `[]byte` works in the
  tested cases.
- `text/scanner` now has basic support: `Scanner.Init` (from `io.Reader`),
  `Scan`, `Next`, `Peek`, `TokenText`, `Pos`, package `TokenString`, token and
  mode constants, and `Position` fields/methods (`IsValid`, `String`) work in
  the tested cases, including embedded position fields like `s.Line`,
  `s.Column`, and `s.Position`.
- `expvar` now has basic support: `NewInt`, `NewFloat`, `NewString`, `NewMap`,
  `Get`, and `Publish`, plus methods on `*expvar.Int` (`Add`, `Set`, `Value`,
  `String`), `*expvar.Float` (`Add`, `Set`, `Value`, `String`),
  `*expvar.String` (`Set`, `Value`, `String`), `*expvar.Map` (`Init`, `Add`,
  `AddFloat`, `Set`, `Get`, `Delete`, `String`), and `expvar.Var` (`String`)
  work in the tested cases, including `Get` returning a nil-able var handle.

m47 deviations and limitations:

- `mime` support is the core media type/extension api above; `mime/multipart`
  and encoded-word helpers are still out of scope here.
- mime extension lookup depends on the host mime database when present, so
  environments with weird or missing mime files can differ; the tested cases
  stick to common, stable mappings.
- `bufio` is more compatible now, but only the apis already modeled by the
  compiler/runtime are covered; exotic reader/writer behaviors and untested
  methods may still be missing or rough around the edges.
- the new hash/encoding/container/context/log/math/bits coverage is
  differential on selected cases, not a promise of full package parity. shit
  like the rest of those apis still needs work.
- `os/user` is posix-only for now (uses `getpwuid_r`/`getpwnam_r`/
  `getgrgid_r`/`getgrnam_r`), no windows path, no group id listing, and error
  strings may not match go byte-for-byte outside the tested `err != nil` cases.
- `index/suffixarray` is a basic runtime implementation: it builds the suffix
  array by sorting suffixes (naive, not go's linear-time construction), and
  only `New`, `Lookup`, and `Bytes` are wired. `FindAllIndex`, `Read`, and
  `Write` are still missing, and behavior outside the tested cases might be a
  bit rough, but the lookup results/order match go in the cases we cover.
- `text/scanner` is basic: it scans identifiers, ints/floats, chars, strings,
  raw strings, and comments with the usual token/mode/whitespace setup in the
  tested cases, but custom `Error` handlers, `IsIdentRune`, full unicode ident
  classification beyond a rough fallback, and every weird edge case are not
  promised yet. file this under "works for the common shit, don't get cocky".
- `expvar` is basic: concrete `Int`, `Float`, `String`, `Map` and a simple `Var`
  handle are wired, but `Func`, `Do`, `Handler`, http/debug integration, full
  interface assignability/boxing semantics, duplicate `Publish` panics, and the
  rest of the package behavior are not covered. it gets the common counters-and-
  maps job done, but don't expect the whole damn package.
- `math/rand` v1 with an explicit `rand.New(rand.NewSource(seed))` matches the
  tested cases, but global `rand.Seed`/default-source sequence compatibility is
  not fully established.

## printing compatibility

the differential harness compares standard output byte for byte. that makes
formatting part of the contract, not an afterthought.

- `fmt.Println` puts one space between operands and a newline at the end.
- `fmt.Print` puts a space between two operands only when neither is a string.
- `fmt.Printf` implements `%v`, `%d`, `%s`, `%t`, `%q`, `%c`, `%x`, `%X`,
  `%o`, `%b`, `%f`, `%e`, `%g`, and `%%`, with width and precision where the
  verb has them.
- integers print in decimal with a leading `-` when negative.
- strings print raw with `%v`, `%s`, and `fmt.Print`; `%q` adds quotes and go
  style escapes.
- floats use the shortest representation that round trips. the runtime uses
  `std::to_chars` and normalizes exponents to go's two digit form.
- booleans print as `true` and `false`; nil prints as `<nil>` where it can
  reach the formatter.
- an `error` prints as its message. `fmt.Errorf` keeps every `%w` operand as a
  wrapped cause while the message formats like `%v`; `%s`, `%q`, and `%x` apply
  to the message text as if it were a string.
- `fmt.Print`, `fmt.Println`, and `fmt.Printf` return the number of bytes they
  wrote and a nil error, so `n, err := fmt.Println(...)` matches go.
- a panic writes `panic: value` to standard error and exits with status 2.
  stack traces are intentionally not byte compatible, so the harness compares
  only the status and standard output for panic cases.

## diagnostics

diagnostics use the go file position and a short message:

```
hello.go:4:9: undefined: count
hello.go:7:1: missing return at end of function
```

the parser reports the first syntax error and stops. the checker collects
errors and continues where it can. emission only starts when both phases are
clean, so a broken program never produces c++.

## goc deviations from go

- map iteration order is unspecified in go and randomized at run time. goc
  walks sorted keys so emitted programs stay deterministic; a case that depends
  on go's order cannot match byte for byte.
- `fmt` applies numeric verbs to structs field by field in go, so `%d` of a
  struct prints `{7}`. goc reports `%!d(struct={7})` instead; `%v` and the
  string verbs match.
- pointer addresses differ from go's heap addresses, so `%p` and `%v` of a
  plain pointer have the right shape but not the same digits.
- a nil pointer whose type has a `String` or `Error` method prints `<nil>`
  rather than calling the method, which avoids dereferencing null on the host.
- `error` is not a fully general interface. it can be embedded in a non-empty
  interface and asserted from `any`, but an assertion whose source is an
  `error` value is rejected because the adapter keeps the message rather than
  the concrete payload. `errors.Is`, `errors.As`, and `errors.Unwrap` walk the
  chain a `fmt.Errorf` `%w` builds and recognise an `os` errno sentinel; a
  custom `Is`/`As` method is not consulted. from m36 on every `%w` operand is
  kept and `errors.Join` builds a tree that the same walk visits.
- an error value stores its message when it is assigned, which is why a typed
  nil pointer keeps the `<nil>` text and compares non-nil, matching go.
- calling `Error()` on a nil `error` panics in go. goc panics too, but the
  message is a fixed nil-dereference text rather than the go stack trace.
- two error values compare with `==` and `!=` by dynamic identity: the same
  `errors.New`/`fmt.Errorf`/`os` error compares equal to itself and to a copy,
  while two separately constructed errors never compare equal. `io.EOF` and the
  `os` sentinels keep a fixed identity, so `err == io.EOF` behaves like go.
- a numeric verb on an `error` formats the message as a string, so `%d` yields
  `%!d(string=boom)` where go wraps the dynamic value as `&{%!d(string=boom)}`.
  the message verbs `%v`, `%s`, `%q`, and `%x` match exactly.
- `recover` returns `error` instead of `any`. the panic text becomes the
  message, and `nil` compares to `nil` exactly as in go. formatting a recovered
  value with `%v` or `fmt.Sprint` matches the go output for string panics.
  recovering into `any` waits for the runtime panic value to carry a dynamic
  type
- `defer` accepts named function, method, package, builtin, function value, and
  function literal calls. arguments are evaluated at the defer statement, so a
  deferred closure sees the values captured at that point while a deferred
  closure that captures a variable sees its later writes, exactly as go does.
- every local whose address is taken is heap allocated, the way go's escape
  analysis treats a local whose pointer can outlive its frame. this keeps the
  pointer valid whether it is handed to a deferred call, a goroutine, or a
  package level variable, but its numeric address differs from go and matches
  the existing pointer-address deviation. locals that are never address-taken
  keep ordinary value semantics. returning `&param` is still rejected by the
  host compiler, so a function that returns the address of its own parameter
  fails to build rather than producing a dangling pointer.
- package level variable initialization inside one package follows declaration
  and file order, while go orders it by dependency analysis. cross package order
  matches go exactly. a package that depends on a variable declared later in the
  same file for its initializer can therefore differ.
- package visibility is enforced. an unexported top level name, method, or
  struct field in another package is rejected with a diagnostic that names the
  declaring package. only a leading ascii upper case byte marks an exported
  name, so unicode identifiers follow the same rule as go's scanner.
- dot imports, `_test.go` files, and
  build constraints are not supported.
- diagnostics for a program that spans files are labelled with the first input
  path, so a reported line number may belong to another file.
- an uncaught panic writes `panic: text` to standard error and exits with
  status 2, but the go goroutine stack trace is not reproduced.
- a channel value prints as its state address, not as go's `0xc000...` pointer
  form. `fmt.Println(ch)` is therefore never byte identical.
- `time.Duration` prints through its `String` method, so `fmt.Println(time.Second)`
  shows `1s`; a `time.Time` prints as go's default `2006-01-02 15:04:05.999999999
  -0700 mst` form and `time.month`/`time.weekday` print their names.
- `select` tries its cases in source order instead of choosing uniformly at
  random among ready cases, and a receive arm polls rather than registering as a
  waiting receiver. two `select` statements that must rendezvous on the same
  unbuffered channel can deadlock; at least one side must be a plain send or
  receive.
- there is no deadlock detector. when every goroutine blocks, the program hangs
  instead of panicking with go's `all goroutines are asleep` text.
- `sync` values share their state when copied, which is safer than go's
  undefined behaviour but means a copy is not an independent lock.
- `os.DirEntry` is a value record in the runtime rather than an interface, so
  comparing one entry to `nil` or to another entry is rejected. `Name`, `Type`,
  and `IsDir` work on the value returned by `os.ReadDir`
- `os/signal` is implemented in m39 for `Notify`, `Stop`, `Ignore`, `Reset`,
  `Ignored`, and `NotifyContext`; uncatchable posix signals remain rejected.
  `time.Time` supports only the `UTC` and `Local` locations. `os.WalkDir`,
  `os.Symlink`, `os.Readlink`, and a package level `os.Chmod` are still missing.
  `time.Parse` of a numeric or fixed-offset zone keeps the instant but formats
  as utc.
- a goroutine that is still blocked at process exit is not joined, matching go's
  behaviour of ending the process when `main` returns. the channel runtime's
  mutex, condition variable, and version counter are intentionally never freed
  so static destructors cannot destroy a condition variable with live waiters.

## differential testing

`tests/gocpp/run.vx` walks `tests/gocpp/cases/*.go`. for each case it:

1. builds the case with `go build` and runs the resulting binary,
2. builds the same case through `./build/virex compiler/main.vx --build`,
3. compares the exit status and standard output exactly,
4. ignores standard error, because panic text and stack traces cannot match.

the harness reports one line per case and exits non zero on a mismatch. cases
are grouped by milestone so the supported surface stays visible:

```
tests/gocpp/cases/m1_hello.go
tests/gocpp/cases/m1_arith.go
...
```

a case must not read stdin, use the network, depend on the current time, or
print a pointer. those are the usual sources of flaky differential output.
run the harness from the repository root after building virex:

```sh
./build/virex tests/gocpp/run.vx
```

`tests/gocpp/check.vx` covers the reject path with the same shape. it writes
small invalid programs, runs the compiler, and checks the exit status and one
expected message per case:

```sh
./build/virex tests/gocpp/check.vx
```

`tests/gocpp/pkg.vx` covers programs that span files and packages. each
directory under `tests/gocpp/pkgs` is a small module with a `go.mod`; the
harness builds it with `go build` and with `./build/virex ... --root`, then
compares the exit status and standard output. directories under
`tests/gocpp/pkgfail` must be rejected, and the harness checks the diagnostic
text:

```sh
./build/virex tests/gocpp/pkg.vx
```

## known gaps in virex

these came up while building goc and are useful feedback for the language:

- `print` and `println` always add a newline; the compiler needs a plain write
  and a standard error write. `write`, `eprint`, and `eprintln` cover that.
- `try`/`catch` is a statement, not an expression, so helpers that wrap errors
  need a local result variable and a block.
- maps only accept string and integer keys, which is enough for scopes and
  diagnostics but not for a general symbol table keyed by records.
- there is no type introspection, so syntax trees are records with a `kind`
  field rather than a closed sum type.
- records are positional, so node constructors are the only safe way to build
  them; adding a field touches every constructor in one module.
- module globals are private, which is good, but exported constants have to
  become functions when another module needs them.
- there is no `match` expression, so small tag dispatches use `if` chains.

## acceptance criteria by milestone

- `./build/virex_tests` and `ctest` stay green.
- the compiler builds itself into a binary that runs on the virex vm.
- at least fifteen differential cases pass against go 1.24 for each milestone.
- emitted c++ builds with `g++ -std=c++17 -o2 -wall -wextra -werror -fwrapv
  -pthread` without warnings.
- diagnostics cover undefined names, wrong arity, wrong argument types, missing
  returns, and syntax errors.
- `--no-jit`, `--opt`, and default execution produce identical compiler output.

m2 adds these checks on top of m1:

- slice capacity after append follows go's size classes, not just a doubling
- `nil` slices print as `[]`, compare equal to `nil`, and can be appended to
- range variables are scoped to the loop and can use `=` or `:=`
- integer ranges iterate from 0 to n-1 and work with labeled `break`/`continue`
- arrays keep value semantics when passed to a function
- string ranges decode utf-8 and yield byte offsets with rune values

m3 adds these checks on top of m2:

- keyed literals print in field order even when written in another order
- pointer receiver calls mutate the original value, while value receiver calls
  see a copy
- a pointer receiver called on an addressable value takes its address
- structs print with go's brace and spacing form, including nested structs and
  slices of structs
- an argument mutated by a later argument keeps its original value at the call
- invalid fields, methods, receivers, and literal keys are rejected before
  emission
- defined types keep their identity across conversions, methods, and map keys
- recursive and mutually recursive defined types compile and print
- `String` and `Error` methods drive `fmt` for values, pointers, and elements

m4 adds these checks on top of m3:

- map literals print in sorted key order even when written in another order
- a map copy observes writes through the original variable, and the zero map
  is nil until allocated
- `range` over a map visits every key once in sorted order
- a map read of a missing key yields the zero value and does not grow the map
- `delete` on an existing key lowers `len`, and deleting a missing key is safe
- `sort.SearchInts` returns an insertion index in `0..len`, including `len`
- `filepath.Join` accepts a variadic list and cleans absolute paths to one slash
- wrong package-call arity, unsupported package functions, invalid map keys,
  bad map literal keys, and bad `delete` arguments are rejected before emission
- `strings.Count` over an empty separator returns `len(s)+1`, and `bytes.Count`
  follows the same rule
- `math/bits` results match go for zero, powers of two, and full-width values
- `strconv.FormatInt` prints lower-case digits for bases above ten

m4b adds these checks on top of m4:

- a multiple-result call assigns every component exactly once and evaluates
  side effects once, including `return f()` and `var a, b = f()`
- `_` drops a component without evaluating it twice
- a user error type with a value or pointer receiver is assignable to `error`,
  prints through its message, and a typed nil pointer stays non-nil
- `errors.New` and `fmt.Errorf` produce distinct values that compare unequal to
  `nil` and print their message
- `strconv.Atoi` matches go for valid input, invalid syntax, and both range
  errors, including the saturated value
- comma-ok map reads yield the zero value and `false` for a missing key without
  inserting it
- `fmt.Print`, `fmt.Println`, and `fmt.Printf` return the written byte count
- named results, bare `return`, `defer`, and `recover` are covered by m4c below

m4c adds these checks on top of m4b:

- named results start at zero, a bare return works, and `_` results are accepted
- deferred calls run in last in first out order after the result variables are
  assigned, so a deferred pointer can still change a named result
- a defer in a loop captures each argument value at the defer statement
- value receivers capture a copy while pointer receivers keep the address, and
  a local declared in an inner block survives until the deferred call runs
- a panic unwinds through deferred calls in every frame and reports once at the
  top level with status 2
- recover returns the panic text through `error`, a second recover in the same
  panic returns nil, and `defer recover()` does not stop the panic
- bare return without named results, mixed named and unnamed results, deferred
  non-calls, parenthesized calls, conversions, and blocked builtins are rejected
  with clear messages, while deferred function values and literals run

m5 adds these checks on top of m4c:

- several files of one package see each other's functions, types, and globals
  regardless of file order
- a package directory given on the command line is compiled as a whole, and its
  `main` becomes the program entry point
- importing a package through the `go.mod` module path, a relative path, and an
  alias all resolve to the same directory
- an imported struct type, its methods, and a pointer receiver call behave like
  local ones, including inside a map value
- assigning to an imported package variable is visible to the importing package
- package initialization runs dependencies first: a dependency's `init` sees its
  own variables initialized, and the importer's variable initializers observe
  the dependency's post-`init` values
- a blank import of a local package still runs that package's `init`
- an import cycle, importing `package main`, and a program without `main` are
  rejected with a clear diagnostic
- the single file path is untouched: every m1 to m4c case still compiles to the
  same c++ as before

m6a adds these checks on top of m5:

- tagged and tagless switches select the same clause as go, including several
  expressions in one case and a tag evaluated exactly once
- a default clause before a matching case does not steal the match
- `fallthrough` runs the next clause even when its case expression is false,
  including a default clause
- `break` leaves only the innermost switch when a switch is nested in a loop,
  and `continue` still targets the loop
- a switch with a default and only terminating clauses ends a function with
  results
- duplicate defaults, misplaced or final `fallthrough`, `break` outside a
  loop or switch, and incomparable tags are rejected with clear messages
- a switch that contains a defer still runs its deferred calls in go's order

m6b adds these checks on top of m6a:

- a promoted field read and write reach the same storage as the explicit path
- promoted methods dispatch to the embedded type, with value and pointer
  receivers behaving as go's method sets require
- transitive promotion through two embedded levels resolves the same field
- an ambiguous field or method at one depth is rejected, while a shallower
  match shadows a deeper one
- an embedded pointer field is dereferenced through `->` and prints its own
  fields, not the pointer address

m7 adds these checks on top of m6b:

- a counter returned by a function keeps incrementing after the declaring frame
  returns, so closures capture live storage rather than a copy
- two closures created by the same factory have independent state
- a closure can capture a parameter, a receiver, and a named result
- nested closures share the same cell, so a write through one is visible
  through the other
- a nil function value compares equal to `nil` and panics with status 2 when
  called, rather than throwing a host exception
- a struct field of function type is callable, reassignable, and promoted
  through embedding, and a real method shadows it
- `range` and classic `for` loops give each iteration its own captured
  variable, including `continue`, `break`, and a multi-assignment post
- a deferred function value and a deferred literal both run in lifo order and
  observe later writes to captured variables

m8 adds these checks on top of m7:

- `sort.Slice` and `sort.SliceStable` order numbers, strings, and structs by a
  caller-supplied `less`, and `sort.SliceIsSorted` agrees with the result
- `sort.Search` returns the first index where the predicate holds, or `n`
- `strings.Map` transforms runes, including a negative result that drops a rune,
  and `strings.IndexFunc` and `strings.FieldsFunc` decode utf-8
- `strconv.ParseInt` and `ParseUint` infer `0x`, `0b`, `0o`, and leading-zero
  bases and report invalid syntax and out-of-range with go's messages
- `strconv.ParseBool`, `ParseFloat`, `FormatUint`, and `QuoteRune` match go
- `math.Round`, `Log10`, `Log2`, `Cbrt`, `Signbit`, `Copysign`, `Remainder`,
  and `Dim` match go, including `Copysign(2, -0.0) == 2`
- `bytes.Split`, `Join`, `Fields`, `TrimSpace`, and `Index` round-trip through
  `[]byte`
- `rand.Perm` returns a permutation and `rand.Shuffle` visits every index
- a slice of `bool` compiles, ranges, indexes, and sorts

#### m48: std runtime tree cleanup and net/textproto basics (implemented in parts)

this batch focused on `compiler/runtime/std` and making the tree less of a mess.

- filled previously empty std package dirs with real content: extracted/organized runtime implementations into `std/cmp`, `std/context`, `std/errors`, `std/flag`, `std/maps`, `std/path`, `std/slices`, `std/sort`, `std/strings`, `std/bytes`, `std/strconv`, `std/time`, and `std/unicode/utf8` (wired through existing runtime headers and `std/all.hpp`), and added a real `net/textproto` runtime module.
- fixed important include/namespace hygiene for modular std headers: `std/errors/errors.hpp` and `std/path/path.hpp` now wrap definitions in `namespace gocpp`, and core runtime include sites were adjusted to avoid nested namespace/scope issues.
- added `net/textproto` basics in compiler and runtime: `CanonicalMIMEHeaderKey`, `TrimString`, and `TrimBytes`, plus `textproto.MIMEHeader` as a map-like std type (`map[string][]string` semantics with canonicalized keys) with methods `Get`, `Set`, `Add`, `Del`, `Values`, indexing/comma-ok, `len`, `make`, literals, and `range` support.
- added `net/textproto` reader basics (practical subset): `textproto.NewReader(*bufio.Reader) *textproto.Reader` and methods `ReadLine() (string, error)`, `ReadContinuedLine() (string, error)`, `ReadMIMEHeader() (textproto.MIMEHeader, error)` wired in compiler/runtime (`compiler/runtime/std/net/textproto/textproto.hpp`, `compiler/check.vx`, `compiler/emit.vx`, `compiler/gtype.vx`, `compiler/runtime/std/all.hpp`).
- added `net/textproto` writer basics (practical subset): `textproto.NewWriter(*bufio.Writer) *textproto.Writer`, field `W` (`*bufio.Writer`), and method `PrintfLine(format string, args ...any) error` (formats, writes `\r\n`, and flushes) wired in compiler/runtime.
- added differential coverage for textproto basics, reader behavior, and writer basics (`tests/gocpp/cases/m48_net_textproto_basic.go`, `tests/gocpp/cases/m48_net_textproto_mimeheader.go`, `tests/gocpp/cases/m48_net_textproto_reader.go`, `tests/gocpp/cases/m48_net_textproto_writer_basic.go`).
- added `crypto/rc4` practical subset: `rc4.NewCipher`, `(*Cipher).XORKeyStream`, and `(*Cipher).Reset` with differential coverage (`tests/gocpp/cases/m48_crypto_rc4.go`).
- added `net/netip` practical subset: core `Addr`/`AddrPort`/`Prefix` parsing, formatting, validation, zone/basic classification, comparison, masking/contains/overlaps, and covered helpers as implemented in runtime/compiler; differential coverage in `tests/gocpp/cases/m48_net_netip_basic.go` and `tests/gocpp/cases/m48_net_netip_prefix.go`.
- remaining empty dirs that belong to already-supported packages now contain `readme.md` notes explaining that implementation lives in core runtime headers (`compiler/runtime/gocpp*.hpp`) and the directory is reserved for clean modular organization.
- added `archive/tar` practical subset: `NewReader`, `NewWriter`, `Header` (basic fields), `Reader.Next/Read`, `Writer.WriteHeader/Write/Close/Flush`, common type flags, and common error sentinels. runtime lives in `compiler/runtime/std/archive/tar/tar.hpp` and is wired through check/emit/gtype/runtime includes; differential coverage in `tests/gocpp/cases/m49_tar_basic.go`.
- dirs for packages that are not feasible or not supported yet (for example `database`, `debug`, `go`, `plugin`, `reflect`, `regexp`, `runtime`, `unsafe`, `unique`, `encoding/xml`, `image`, `log/slog`, `math/cmplx`, `testing/quick`, `archive/zip`) now contain honest `readme.md` status notes instead of being empty. no fake stubs, because pretending support would be stupid and annoying as hell.

deviations/limits: `net/textproto` support is still a practical subset (basic header/reader/writer helpers only; no full conn/pipeline/protocol parsing behavior, no `DotReader`/`DotWriter`/response helpers, and not every api/message edge case). many std packages remain out of scope under current constraints (c++17, c/c++ stdlib, posix, no external deps, no reflection/generics-heavy runtime magic where not modeled).

#### m50: anonymous struct types (implemented)

- an anonymous struct used directly as a variable, parameter, result, field,
  slice element, or map value gets one structural c++ record per field shape,
  so two matching shapes assign to each other the way go requires
- the emitter collects nested shapes before their parents, so a by-value field
  never sees an incomplete c++ type, and prints them through the same
  `gocpp::write_value` path as named structs
- keyed and positional literals, field writes, function passing, generic type
  arguments, and `fmt` output all go through the same structural name; no fake
  adapter is involved
- differential coverage lives in `tests/gocpp/cases/m50_anon_struct.go` and
  compares stdout and exit status with the go toolchain

limits still worth saying out loud: json behavior for anonymous shapes is still
narrower than go's reflection driven encoder, and an array length that is not a
constant still cannot appear in a type argument.

#### m51: generic `rand.N` (implemented)

- package-level `rand.N(n)` now works for every integer type the subset models,
  including `int8` to `int64`, `uint8` to `uint64`, `uintptr`, `byte`, `rune`,
  and defined integer types
- the argument's type is inferred, so `rand.N(5)` is an `int` while
  `rand.N(int8(8))` is an `int8`; the runtime uses the same lemire
  multiply-shift bounded draw as `rand.IntN` and friends
- `rand.N(0)` and negative arguments panic with `invalid argument to N`, as go
  does, before any value is drawn
- differential coverage lives in `tests/gocpp/cases/m51_randv2_n.go` and
  `tests/gocpp/cases/m51_randv2_n_panic.go`; because the global generator has a
  different seed, only ranges and zero cases are compared byte-for-byte

limits still worth saying out loud: explicit instantiation such as
`rand.N[int64](100)` is not wired, and the `(*rand.Rand).N` method from newer
go releases is not part of this go 1.24 compatible subset.

#### m52: bufio size coverage (implemented)

- `bufio.NewReaderSize` and `bufio.NewWriterSize` were already wired in the
  compiler and runtime; the stale "not implemented" note in the m14 deviations
  is gone, and that section now points at the real implementation
- added diagnostics for a bad writer argument, bad arity, and a bad size type
  so the writer constructor gets the same checker coverage as the reader one
- added `tests/gocpp/cases/m52_bufio_size.go`, which compares size clamping,
  `Peek`/`ReadLine`/`Discard` boundaries, and writer buffering and bypass
  thresholds against go using only in-memory readers and writers

limits still worth saying out loud: the in-memory case stays away from error
strings and custom readers that return no progress, since those parts of the
runtime still differ from go.

#### m53: bufio wrapper reuse (implemented)

- `bufio.NewReaderSize` and `bufio.NewWriterSize` now return an existing
  `*bufio.Reader` or `*bufio.Writer` when its buffer is large enough for the
  request, including non-positive writer sizes and negative reader sizes
- `bufio.NewReader` and `bufio.NewWriter` use the same reuse rule with the
  default 4096 byte capacity, so wrapping a larger existing buffer no longer
  silently drops its buffered bytes
- differential coverage lives in `tests/gocpp/cases/m53_bufio_reuse.go` and
  compares pointer identity, `Size`, and `Buffered` against go

limits still worth saying out loud: go's type assertion is dynamic, while the
runtime decides from the static c++ pointer type; user types that merely wrap a
bufio handle are not detected as the same value.
