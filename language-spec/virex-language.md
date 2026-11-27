# virex language spec

this file describes the actual virex language as implemented by the compiler in `src/lang/lang.cpp` and `src/lang/module.cpp`. it is the source of truth for editor tooling. if grammar files disagree with this spec, fix the grammar files.

## file extension

- official extension: `.vx`

## comments

- line comment: `// ...` to end of line
- line comment: `# ...` to end of line

## identifiers

- start: `[A-Za-z_]`
- continue: `[A-Za-z0-9_]`

## keywords

```text
fn type interface var let import extern
if else for while do match case default
return break continue try catch throw defer
in implements assert print
```

## literals

### booleans and null

```text
true false null
```

### numbers

- decimal integer: `0`, `42`
- hex integer: `0xFF`, `0Xff`
- float: `3.14`, `0.5`
- scientific: `1e10`, `1E+10`, `3.14e-2`

### strings

- double quoted: `"hello"`
- escapes: `\n`, `\r`, `\t`, `\0`, `\\`, `\"`, `\'`, `\$`, `\xHH` (two hex digits)
- interpolation: `"hello ${name}"` inserts the value of an expression

interpolation accepts any expression, including nested strings, calls and map
literals. values are rendered with the same formatter as `println`. a literal
dollar sign is written `\$`; `$` without `{` is already literal. the pieces are
joined at compile time as ordinary string concatenations, so there is no
runtime template object.

### maps

```vx
{"a": 1, "b": 2,}
```

map literals use `key: value` pairs and may be empty as `{}`. keys and values
are expressions, and a trailing comma is allowed. `{}` is the same map as
`map()` followed by `set` calls. maps also support `m[key]` reads and writes:
a missing key reads as `null`, while a write inserts or replaces the entry.
keys may be any value that `set` accepts, including strings and ints.

## operators

### arithmetic

`+ - * / %`

### comparison

`== != < <= > >=`

### logical

`&& || !`

### bitwise

`& | ^ ~ << >>`

### assignment

`= += -= *= /= %= &= |= ^= <<= >>= ??= &&= ||=`

### increment and decrement

`++ --`

prefix `++x` and `--x` write the new value back and yield it; postfix `x++`
and `x--` also write the new value back but yield the old one. both forms work
on a variable or an assignable place chain such as `xs[i]`, `m[k]` and `p.x`.
every container and index in the chain is evaluated once. the update is the
same numeric add or subtract that `+= 1` and `-= 1` use, so a missing map key
reads `null` and cannot be updated.

### other

- ternary: `cond ? a : b`
- null coalescing: `a ?? b` returns `a` unless it is null; `b` is lazy
- null coalescing assignment: `a ??= b` only writes when `a` is null
- logical assignment: `a ||= b` evaluates `b` only when `a` is falsy, and `a &&= b` evaluates `b` only when `a` is truthy
- half open range: `a..b` is `range(a, b)`; `b` is excluded
- member access: `obj.field`
- index: `obj[index]` (lists use int positions; maps use keys and return `null` when absent)
- slice: `obj[start:end]`, `obj[:end]`, `obj[start:]`, `obj[:]` (half open; missing bounds default to `0` and `len(obj)`)
- call: `f(a, b)`
- grouping: `(expr)`
- array literal: `[a, b, c]`
- function literal: `fn(a, b) { ... }`
- match expression: `match (value) { case a, b: expr; default: expr; }`

a match expression compares the value with `==` in source order and evaluates
only the first matching branch. multiple patterns share one branch, and
`default` is mandatory and must come last. every branch body is a single
expression terminated by `;`, so a match expression can be nested, passed as an
argument or stored in a list. when a statement position starts with `match`, it
is parsed as the statement form below instead.

a slice works on strings and lists and returns a fresh value, so editing a list
slice leaves the source alone. the container and each supplied bound are
evaluated once. a ternary bound consumes its own `:`, so `xs[a ? b : c : d]` is
a slice whose start is the ternary and whose end is `d`. slices are only
expressions; assignment still uses the plain index form `obj[index] = value`.

## declarations

### function

```vx
fn name(a, b) {
    return a + b;
}
```

parameters may have type annotations: `fn add(a: int, b: int): int { ... }`

trailing parameters may have defaults: `fn greet(name = "world") { ... }`.
callers may omit them, and the expressions are evaluated at function entry in
source order, so a later default can use an earlier parameter. passing `null`
explicitly also asks for the default, which means a defaulted parameter cannot
distinguish an omitted argument from a null one. defaults are allowed on named
functions, methods, local functions, lambdas and closures; a non-trailing
parameter with no default is a compile error, and a call with too few required
arguments is rejected by the verifier.

### extern function

`extern fn` declares a native/host-provided function signature. no body, semicolon terminated. calls compile to `call_native`.

```vx
extern fn my_add(a: int, b: int): int;

fn main() {
    print(my_add(2, 3));
}
```

the native must be registered before runtime execution (for example through `virex bind` generated registration or `register_native_entries`). if not bound, runtime throws a clear error.

### type

```vx
type point {
    x,
    y,
}
```

fields may have type annotations and defaults as supported by parser. types may implement interfaces:

```vx
type point implements printable {
    x,
    y,
}
```

methods are declared at module level as `fn Type.method(self, ...) { ... }`.

### interface

```vx
interface printable {
    fn to_string(self);
}
```

### variables

```vx
var x = 1;
let y = 2;
```

`var` and `let` are supported. top-level `var` declares globals.

### trailing commas

list literals, call arguments, constructor arguments and parameter lists may end
with one trailing comma. it is ignored by the parser and does not change the
generated bytecode.

### import

```vx
import "path/to/module.vx";
```

## statements

- block: `{ ... }`
- if/else: `if (cond) { ... } else { ... }`
- while: `while (cond) { ... }`
- do/while: `do { ... } while (cond);`
- for (c-style): `for (init; cond; step) { ... }`
- for-in: `for (x in expr) { ... }`
- for-in pair: `for (k, v in expr) { ... }`
- match: `match (value) { case a, b: statement default: statement }`
- return: `return expr;`
- break/continue: `break;`, `continue;`, optional label supported by parser
- try/catch: `try { ... } catch (e) { ... }`
- throw: `throw expr;`
- defer: `defer f(args);`
- assert: `assert expr;`
- print: `print(expr);`
- expression statement: `expr;`

a defer calls `f(args)` when the enclosing function exits, in reverse order of
registration. the callee and arguments are captured when the defer statement
runs, so a defer in a skipped branch never fires. defers also run while an
exception unwinds the frame, before any outer catch sees it. loops are not
supported because the compiler registers one cleanup per syntactic defer, and
a deferred call that throws skips the remaining defers.

## builtins

language-level builtins (also available as values): `print`, `len`, `push`, `pop`, `insert`, `remove`, `map`, `get`, `set`, `has`, `del`, `maplen`, `keys`, `values`, `clear`, `getor`, `upper`, `lower`, `trim`, `starts`, `ends`, `contains`, `replace`, `repeat`, `chr`, `ord`, `str`, `int`, `float`, `sqrt`, `pow`, `abs`, `min`, `max`, `floor`, `ceil`, `round`, `slice`, `find`, `assert`, `gc`.

native functions registered in the runtime are also callable and may be completed/hovered by the lsp.

## notes for tooling

- do not invent syntax not supported by `src/lang/lang.cpp`.
- when the parser evolves, update this spec and all grammars/editor integrations in the same change.
- tree-sitter and textmate grammars should stay token-compatible where possible.
