# virex

a small bytecode vm and jit written in C++17 and C. it ships with a high level
`.vx` language, a bytecode assembler, a disassembler, a verifier, a precise
mark-sweep collector, a mmap-backed heap allocator, a binary module format, and a
real x86-64 jit that emits machine code by hand.

the jit does not emulate instructions. it encodes x86-64 bytes into an executable
page, seals the page read-execute, and calls into it from the interpreter.

## build

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

<!-- the commands assume a clean build dir; an old cache with different flags is not repaired for you -->
on linux the only requirements are a C++17 compiler, cmake 3.16 or newer, and
posix `mmap`/`mprotect`. the build globs `src/**/*.cpp`, `src/**/*.c`, and
`tests/**/*.cpp` recursively, so dropping a new file into any subfolder is
enough; there is no central source list to edit.

a sanitizer build is useful while changing the vm or the collector:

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
# high level source
./build/virex examples/fib.vx
./build/virex examples/loops.vx --no-jit --stats

# raw bytecode assembly
./build/virex examples/hot_loop.vxasm
./build/virex --hot 4 --trace examples/fib.vxasm

# compile to a module file, then run the module
./build/virex examples/lists.vx --emit /tmp/lists.vxc
./build/virex /tmp/lists.vxc

# inspect
./build/virex examples/strings.vx --disasm
./build/virex examples/globals.vx --check
./build/virex examples/lists.vx --analyze
./build/virex examples/lists.vx --emit-asm /tmp/lists.vxasm
./build/virex /tmp/lists.vxasm
```

options:

| option | meaning |
| --- | --- |
| `--disasm` | print decoded bytecode and exit |
| `--check` | verify the program and exit |
| `--analyze` | print functions, block reachability, dead bytes, peephole hints, and an opcode histogram, then exit |
| `--opt` | run the peephole optimizer before executing |
| `--debug` | start the interactive bytecode debugger |
| `--debug-script file` | run debugger commands from a file (forces the interpreter) |
| `--break pc` | add a breakpoint before the debugger starts |
| `--emit file` | write a `.vxc` module and exit |
| `--emit-asm file` | write reassemblable assembly to a file and exit |
| `--hash` | print the sha-256 of the canonical module image and exit |
| `--verify file` | check paths against a sha-256 list, `-` reads stdin |
| `--diff a b` | compare two programs instruction by instruction and exit |
| `--patch file` | replace or add functions in the target, then run it |
| `--no-jit` | interpreter only |
| `--gc-stress` | collect on every allocation |
| `--hot n` | block hit threshold before jit compilation, default 32 |
| `--heap n` | initial heap size in bytes, default 4m |
| `--heap-max n` | maximum heap size in bytes, default 1g; the heap grows up to this |
| `--gc n` | collection threshold in bytes, default 64k |
| `--fuel n` | run at most `n` bytecode instructions, 0 is unlimited |
| `--trace` | print jit compilation events |
| `--stats` | print result, op counts, jit stats, and gc stats |
| `--version` | print the version and exit |
| `--help` | usage |

arguments after the source file are passed to the program and are available
through `args()`. everything after `--` is passed through even when it starts
with `-`.

integer literals accept decimal, `0x` hex, and `0` octal prefixes. real literals
use a dot or an exponent.

## the .vx language

`.vx` is a small statically slotted language that compiles straight to virex
bytecode. it has functions and function values, closures, globals, locals,
lists, maps, strings, integer and real arithmetic, records with methods,
optional type annotations, interfaces, bitwise operators, and normal control
flow.

```virex
var counter = 0;
var step = 3;

fn bump() {
    counter += step;
    return counter;
}

fn fib(n) {
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

fn main() {
    let xs = [1, 2, 3];
    push(xs, fib(10));

    let i = 0;
    while (i < len(xs)) {
        println(xs[i]);
        i += 1;
    }

    bump();
    return counter;
}
```

syntax notes:

- `fn name(a, b) { ... }` defines a function; `main` is the entry point
- `fn (a, b) { ... }` is a function literal. it becomes a closure when it
  captures names from surrounding frames. `f(args)` calls a function value, and
  any expression that yields one can be called: `(fn (x) { return x; })(1)`
- `fn name(a, b) { ... }` inside a function declares a named local closure; it
  captures surrounding locals, may call itself, and may call other local
  functions in the same block even when they are declared later
- `type Name { field, ... }` declares a record; `Name(args)` constructs one with
  positional fields, `x.field` reads or writes a field, and `x.method(args)`
  calls a method declared as `fn Name.method(self, ...)`
- a field may carry a type: `type Point { x: int, y: int, }`. parameters and
  returns may too: `fn add(a: int, b: int): int { ... }`. locals and globals
  accept the same form. see [types and interfaces](#types-and-interfaces)
- `interface Name { fn method(self, arg: T): R; }` names a method contract, and
  `type Name implements A, B { ... }` asks the compiler to check it
- `var name = expr;` at top level defines a global, initialised in source order
- `let name = expr;` and `var name = expr;` inside a function define a local
- `if (cond) { ... } else if (cond) { ... } else { ... }`
- `match (value) { case a, b: { ... } default: { ... } }` compares the value
  against case expressions in order; bodies do not fall through
- `while (cond) { ... }`, plus `break;` and `continue;`
- `name: for (...) { ... }`, `name: while (...)`, and `name: do { ... } while (...)`
  label a loop, so `break name;` and `continue name;` can reach an outer one
- `try { ... } catch (e) { ... }` and `try { ... } catch { ... }` catch thrown
  values; `throw expr;` raises one. see [exceptions](#exceptions)
- `do { ... } while (cond);` runs the body at least once
- `for (let i = 0; i < n; i += 1) { ... }` with optional init, condition, and step
- `for (x in list)` and `for (x in map)` walk values or keys; strings yield byte
  values, so use `chr(x)` for characters. parentheses are optional
- `for (i, v in list)` walks index and element, and `for (k, v in map)` walks
  key and value in insertion order; strings yield byte index and byte value
- `let [a, b] = xs;` and `let (a, b) = xs;` destructure a list or string into
  positional locals; `let {x, y} = p;` binds record fields by name
- `[a, b] = xs;` assigns list positions to existing names, and the right side
  is evaluated first, so `[a, b] = [b, a];` swaps
- `x in container` tests list elements, map keys, or a string substring; an int
  needle on a string tests one byte
- `cond ? a : b` is a conditional expression
- `{ ... }` blocks open a scope; inner declarations may shadow outer names
- `xs[i] = v;` and `xs[i] += v;` assign through a list index. field reads and
  index reads can be chained on either side, so `grid[i][j].point.x += 1;`
  updates the record the chain selects
- comments are `#` or `//`

operators, highest to lowest precedence:

| precedence | operators |
| --- | --- |
| 10 | `*`, `/`, `%` |
| 9 | `+`, `-` |
| 8 | `<<`, `>>` |
| 7 | `<`, `<=`, `>`, `>=`, `in` |
| 6 | `==`, `!=` |
| 5 | `&` |
| 4 | `^` |
| 3 | `\|` |
| 2 | `&&` |
| 1 | `\|\|` |

`&&` and `||` short circuit. unary operators are `-`, `+`, `!`, and `~`.
assignment supports `=` and the compound forms `+=`, `-=`, `*=`, `/=`, `%=`,
`&=`, `|=`, `^=`, `<<=`, `>>=`.

`in` is a membership test. `x in xs` compares each list element with `==`, and
`k in m` tests a map key. When both sides are strings it searches for a
substring; when the left side is an int it tests one byte of the string. it
returns a bool and sits with the relational operators, so
`x in xs && !(y in ys)` reads as expected.

```virex
if ("fox" in counts && 3 in [1, 2, 3]) {
    println("both present");
}
```

builtins:

| call | meaning |
| --- | --- |
| `print(x)` / `println(x)` | print a value followed by a newline |
| `len(x)` | length of a string or list |
| `push(list, v)` | append to a list, the list stays on the stack |
| `pop(list)` | remove and return the last item |
| `insert(list, i, v)` | insert before index `i` |
| `remove(list, i)` | remove and return the item at index `i` |
| `str(x)` | convert a value to a string |
| `int(x)` | parse a string, or convert null/int/real |
| `float(x)` | convert an int, null, or numeric string to a real |
| `sqrt(x)` / `abs(x)` | square root and absolute value |
| `pow(base, exp)` | real exponentiation |
| `min(a, b)` / `max(a, b)` | smaller or larger numeric value |
| `floor(x)` / `ceil(x)` / `round(x)` | nearest integer, returned as an int |
| `sin(x)` / `cos(x)` / `tan(x)` | trigonometric functions, real results |
| `atan2(y, x)` | angle of a vector, real result |
| `log(x)` / `exp(x)` | natural logarithm and exponential |
| `hypot(x, y)` | euclidean length |
| `pi()` | the constant pi as a real |
| `format(fmt, ...)` | fill `{}` and `{n}` placeholders |
| `slice(x, start, end)` | substring or list copy, end exclusive |
| `find(s, needle)` | byte index or -1 |
| `range(end)` / `range(start, end)` / `range(start, end, step)` | new list from a half open integer range |
| `map()` | create an empty map |
| `get(m, k)` / `set(m, k, v)` | read or write a map entry |
| `has(m, k)` / `del(m, k)` | test or remove a key |
| `keys(m)` / `values(m)` | fresh lists in insertion order |
| `getor(m, k, fallback)` | read a key or return the fallback |
| `maplen(m)` / `len(m)` / `clear(m)` | size or empty a map |
| `upper(s)` / `lower(s)` / `trim(s)` | case and whitespace helpers |
| `starts(s, p)` / `ends(s, p)` / `contains(s, p)` | prefix, suffix, substring tests |
| `replace(s, from, to)` / `repeat(s, n)` | string rewriting |
| `chr(n)` / `ord(s)` | byte to one character string and back |
| `gc()` | run a collection |
| `assert(x)` | fail unless `x` is truthy |
| `read_file(p)` / `write_file(p, s)` / `append_file(p, s)` | whole file io |
| `file_exists(p)` / `dir_exists(p)` / `file_size(p)` | filesystem queries |
| `path_join(part, ...)` | join path parts, an absolute part replaces the rest |
| `basename(p)` / `dirname(p)` | final component and parent directory |
| `extension(p)` / `stem(p)` | suffix such as `.txt`, and the name without it |
| `normalize_path(p)` | lexically collapse `.` and `..` |
| `cwd()` | current working directory |
| `mkdir(p)` / `remove_dir(p)` / `rename_file(a, b)` | create, remove, and rename |
| `remove_file(p)` / `list_dir(p)` | delete a file, list a directory sorted |
| `split(s, sep)` / `join(list, sep)` | split and join text |
| `sort(list)` / `reverse(list)` | in place list ordering |
| `index_of(list_or_string, needle)` | first index or -1 |
| `concat(a, b)` | new list holding both lists in order |
| `extend(a, b)` | append `b` into `a` and return `a` |
| `unique(xs)` | new list keeping first occurrences |
| `flatten(xs)` | new list with one level of nesting removed |
| `zip(a, b)` | pairs up to the shorter list |
| `sum(xs)` | add every number in a list |
| `deep_equal(a, b)` | structural comparison of lists, records, and maps |
| `json_decode(text)` / `json_encode(value)` | parse or write json text |
| `args()` | program arguments after the source path |
| `env(name)` | environment variable or null |
| `time_ms()` / `sleep_ms(n)` | monotonic milliseconds, sleep |
| `read_line()` | one line from stdin or null at eof |
| `exit(code)` | stop the vm with an exit status |
| anything else | call a user function with that name |

record fields and methods are not builtins. `p.x` and `p.method()` are
instructions, so a user type and a builtin may share a name without ambiguity.
builtin and native names win over user functions of the same name.

`range` returns a fresh list from a half open interval. `range(4)` is
`[0, 1, 2, 3]`, `range(2, 5)` is `[2, 3, 4]`, and `range(5, 0, -2)` walks down.
a zero step is an error. `slice` works on lists as well as strings and always
returns a fresh object, so writing through a list slice leaves the source alone.

```virex
for (i in range(len(xs))) {
    println(xs[i]);
}
let middle = slice(xs, 1, len(xs) - 1);
```

`format` fills a template left to right. `{}` takes the next argument and `{n}`
takes a specific one, counting from zero after the format string. `{{` and `}}`
are literal braces. strings are inserted raw and other values use the usual
formatter.

```virex
println(format("{} scored {}/{}", name, score, total));
```

`path_join` accepts one or more parts and inserts separators. a later absolute
part replaces everything before it, matching normal path joining. `normalize_path`
collapses `.` and `..` without touching the disk. `basename`, `dirname`,
`extension`, and `stem` only inspect the text of a path.

```virex
let report = path_join("build", "logs", "run.txt");
println(dirname(report));
println(extension(report));
```

`concat` returns a new list while `extend` appends into the first list and
returns it. `unique` keeps the first occurrence of each value using `==`,
`flatten` removes one level of list nesting, and `zip` stops at the shorter
input. `sum` folds a list of numbers and starts at int zero, promoting to a real
when it meets one.

`deep_equal` walks nested lists, records, and maps. records match only when they
share a type and every field matches; maps match by key and value without caring
about insertion order. cycles are treated as equal once the same pair is seen
again, and nesting beyond 256 levels is an error.

```virex
deep_equal([1, [2, 3]], [1, [2, 3]]);   // true
deep_equal([[1], [2]], [[2], [1]]);     // false
```

`json_decode` reads one json value from a string. objects become maps with
string keys, arrays become lists, and `true` and `false` become the ints `1` and
`0` because the language has no separate boolean heap value. text escapes,
including `\u` surrogate pairs, are decoded to utf-8.

`json_encode` writes lists, maps, records, strings, numbers, and null. map keys
must be strings and record fields are written in declaration order using their
field names. cycles, non-finite reals, and nesting deeper than 256 levels are
errors.

```virex
let who = json_decode("{\"name\": \"ada\", \"tags\": [\"math\"]}");
println(get(who, "name"));
println(json_encode(who));
```

`true`, `false`, and `null` are literals. list literals are `[a, b, c]` and
indexing is `xs[i]`. assignment through an index works for the plain and
compound forms, for example `xs[0] = 9;` or `xs[i] += 1;`. a place may mix
field reads and index reads to any depth, as in `rows[i].cells[j].count = 0;`
or `matrix[i][j] += 1;`. every container and index expression in the chain is
evaluated once, left to right, before the store.

## networking

`net` is a thin layer over posix tcp and udp sockets. handles are plain ints,
so they can be stored in lists and maps like any other value. the namespaced
spelling is sugar for the flat native name, so `net.connect(...)` compiles to
`net_connect(...)` and either form works.

| call | result |
| --- | --- |
| `net_listen(host, port)` | listening handle, port `0` asks the kernel |
| `net_accept(handle)` | connected handle for the next client |
| `net_connect(host, port)` | connected handle |
| `net_read(handle, n)` / `net_read_line(handle)` | text, or `null` at eof |
| `net_write(handle, text)` | number of bytes written |
| `net_close(handle)` | close the socket, `null` |
| `net_set_timeout(handle, ms)` | send and receive timeout, `null` |
| `net_port(handle)` / `net_local(handle)` / `net_peer(handle)` | port, `[host, port]`, `[host, port]` |
| `net_udp(host, port)` | bound udp handle |
| `net_send_to(handle, host, port, text)` | bytes sent |
| `net_recv_from(handle, n)` | `[text, host, port]` |
| `net_resolve(host)` | list of numeric addresses |
| `net_set_blocking(handle, on)` | switch `O_NONBLOCK`, `null` |
| `net_available(handle)` | bytes buffered by the kernel plus this module |
| `net_select(read_list, write_list, timeout_ms)` | `[readable, writable]` handles |

```virex
fn fetch(host, port) {
    let s = net.connect(host, port);
    net.set_timeout(s, 2000);
    net.write(s, "GET / HTTP/1.0\r\nHost: " + host + "\r\n\r\n");
    let status = net.read_line(s);
    net.close(s);
    return status;
}
```

eof returns `null`, while a timeout and a closed peer raise the usual vm error
with a stack trace. a handle that was closed, or a socket used as the wrong
kind, is rejected before the syscall. `net_connect` itself uses the operating
system's connect timeout; `net_set_timeout` governs later reads and writes.
handles live in a process wide registry, not in the heap, so they are not
collected and a `net_close` is the only way to release the descriptor.

`net_set_blocking(handle, 0)` turns a socket non-blocking. on such a socket
`net_accept`, `net_read`, `net_read_line`, and `net_recv_from` return `null`
when there is nothing to do, while `net_write` and `net_send_to` raise
`would block` if the kernel buffer is full. a blocking socket keeps its old
behaviour: a timeout is an error, not an empty result. `net_select` waits on
several handles at once and returns two lists, readable and writable. a
timeout of `-1` waits forever; hangup and error count as ready so a caller
cannot park on a dead socket.

a non-blocking `net_read_line` never throws away a partial line. bytes that
arrive without a newline stay in the socket's buffer, `net_available` reports
them, and the next line read resumes where the last one stopped.

```virex
fn pump(handle) {
    net.set_blocking(handle, 0);
    while (true) {
        let ready = net.select([handle], [], 500);
        if (len(ready[0]) == 0) {
            continue;
        }
        let line = net.read_line(handle);
        if (line == null) {
            break;
        }
        print(line);
    }
}
```

## http client

`http` is a small HTTP/1.0 client on top of the same tcp path. it has no tls;
`https` urls raise `https is not supported, this build has no tls`.

| call | result |
| --- | --- |
| `http_get(url)` | response map |
| `http_post(url, body)` | response map |
| `http_request(method, url, headers, body)` | response map |

the response map has `status`, `ok`, `headers`, `body`, and `url`. header
names are lowercased and repeated headers are joined with `", "`. `headers`
is itself a map, so reach into it with `get`:

```virex
let r = http.get("http://example.com/");
println(get(r, "status"));
println(get(get(r, "headers"), "content-type"));
println(get(r, "body"));
```

redirects are followed up to five times. chunked and content-length bodies
are decoded, a peer that closes the connection ends the body, and responses
are capped at 64 mb. a non-2xx status is a normal result, not an error.

## child processes

| call | result |
| --- | --- |
| `process_run(argv, input)` | `[status, stdout, stderr]` |
| `process_shell(command, input)` | `[status, stdout, stderr]` |

`process_run` takes an argument list and calls `execvp`; `process_shell` runs
`/bin/sh -c`. passing `null` as `input` gives the child `/dev/null`; passing a
string feeds it on stdin. stdin, stdout, and stderr are drained by one poll
loop, so large input cannot deadlock against a full output pipe. output is
capped at 64 mb, a missing program exits `127`, and a child killed by a signal
reports `128 + signal`. `SIGPIPE` is ignored process-wide on the first call so
a child that stops reading cannot kill the vm.

## encodings

| call | result |
| --- | --- |
| `base64_encode(text)` / `base64_decode(text)` | base64 text or bytes |
| `hex_encode(text)` / `hex_decode(text)` | lowercase hex or bytes |
| `url_encode(text)` / `url_decode(text)` | percent encoding or text |
| `base32_encode(text)` / `base32_decode(text)` | rfc 4648 uppercase base32 |
| `base64url_encode(text)` / `base64url_decode(text)` | `-` and `_` variant of base64 |
| `base85_encode(text)` / `base85_decode(text)` | ascii85, with `z` for four zero bytes |
| `z85_encode(text)` / `z85_decode(text)` | zero mq z85, four bytes in, five out |

the codecs work on bytes, not unicode scalar values, so a string holding
`\x00` or `\xff` survives a round trip. invalid input raises instead of
returning a partial result: bad base64 padding, odd hex digit counts, and
truncated percent escapes are all errors. `base64_decode` accepts missing
padding, and `url_decode` treats `+` as a space.

`base85_decode` skips whitespace and stops at a `~` terminator, so both the
plain and the framed ascii85 form decode. a short final group is padded the
standard way rather than rejected. `z85` is strict: the encoder needs a
multiple of four bytes and the decoder needs a multiple of five characters.

## files and the system

`fs` is the filesystem layer; `sys` answers questions about the host.

| call | result |
| --- | --- |
| `fs_stat(path)` / `fs_lstat(path)` | map with `size`, `mode`, `inode`, `mtime`, `atime`, `ctime`, `uid`, `gid`, and the `is_file`/`is_dir`/`is_link` flags |
| `fs_list(dir)` / `fs_walk(dir)` | names in one directory, or relative paths under a tree |
| `fs_mkdir`, `fs_mkdir_all`, `fs_remove`, `fs_remove_all` | create or delete, `null` |
| `fs_rename`, `fs_copy`, `fs_copy_all` | move, copy a file, copy a tree |
| `fs_read_bytes`, `fs_write_bytes`, `fs_append_bytes` | raw bytes, capped at 256 mb per read |
| `fs_realpath`, `fs_symlink`, `fs_readlink`, `fs_chmod`, `fs_touch` | path and metadata helpers |
| `fs_temp_dir`, `fs_temp_file` | fresh entries from `mkdtemp`/`mkstemp` |

`fs_remove_all` deletes a tree without following directory symlinks, and
`fs_copy_all` copies symlinks as links instead of chasing them. a directory
that does not exist is an error, not an empty list.

| call | result |
| --- | --- |
| `sys_uname()` | `sysname`, `nodename`, `release`, `version`, `machine` |
| `sys_hostname`, `sys_cwd`, `sys_chdir`, `sys_pid`, `sys_ppid` | host and process identity |
| `sys_environ`, `sys_setenv`, `sys_unsetenv` | the environment as a map |
| `sys_platform`, `sys_arch`, `sys_nproc`, `sys_which(name)` | build and lookup facts |
| `sys_uptime`, `sys_loadavg`, `sys_memory` | uptime in seconds, three load numbers, `total`/`free`/`available` |
| `sys_user`, `sys_home`, `sys_shell` | account fields |

memory and uptime read `/proc` and are only available on linux; the call
raises elsewhere instead of inventing a number.

## crypto, bits and math

`crypto` implements sha-256, sha-1, hmac-sha256, crc32, random bytes, uuid4,
and a constant time compare without linking a crypto library. hashes return
lowercase hex; the `*_bytes` variants return the raw digest.

| call | result |
| --- | --- |
| `crypto.sha256(text)` / `crypto.sha1(text)` | hex digest |
| `crypto.sha256_bytes(text)` / `crypto.sha1_bytes(text)` | raw digest bytes |
| `crypto.hmac_sha256(key, text)` / `crypto.hmac_sha256_bytes(key, text)` | hmac digest |
| `crypto.crc32(text)` | unsigned 32 bit value as an int |
| `crypto.random_bytes(n)`, `crypto.random_int(lo, hi)`, `crypto.uuid4()` | fresh random values |
| `crypto.constant_time_equal(a, b)` | compare without an early exit |

random bytes come from `getrandom` with a `/dev/urandom` fallback. the module
is a hash and randomness toolkit, not a tls stack: there is no certificate
parsing, no key exchange, and no constant time arithmetic beyond a byte compare.

`bits` treats a value as a 62 bit word, because the language stores signed
63 bit ints and a full 64 bit word would not fit. negative words are rejected,
bit indices run from `0` to `61`, and a result that would not fit raises.

| call | result |
| --- | --- |
| `bits_popcount`, `bits_clz`, `bits_ctz` | population count, leading zeros, trailing zeros |
| `bits_rotl`, `bits_rotr` | rotate inside the 62 bit width |
| `bits_bswap16`, `bits_bswap32`, `bits_bswap64` | byte swap |
| `bits_get`, `bits_set`, `bits_clear`, `bits_toggle` | one bit at a time |
| `bits_pack16/32/64(value)`, `bits_unpack16/32/64(bytes)` | big endian words |

`math` adds the pieces a plain arithmetic language leaves out: `gcd`, `lcm`,
`factorial` (0 to 20), `is_prime`, `next_prime`, inverse trig, `log2`, `log10`,
`deg`, `rad`, `clamp`, `lerp`, mean/median/variance/stddev over a list, and
`random`/`random_int`. statistics return reals; `next_prime(n)` is the smallest
prime strictly larger than `n`.

## text helpers

| call | result |
| --- | --- |
| `text_trim_start` / `text_trim_end` | drop leading or trailing whitespace |
| `text_lines` / `text_words` | split into lists, without inventing a trailing empty line |
| `text_pad_left` / `text_pad_right(text, width, fill)` | pad to a target byte width |
| `text_is_ascii` / `text_utf8_valid` | byte and sequence checks |
| `text_utf8_count` | code points, not bytes |
| `text_utf8_codepoints` / `text_utf8_from_codepoints` | list of scalar values and back |

utf-8 helpers reject overlong encodings, surrogate halves, and values above
`0x10ffff` instead of passing them through.

`base32_encode`/`base32_decode` use the rfc 4648 uppercase alphabet, and
`base64url_encode`/`base64url_decode` use `-` and `_` with optional padding.
`encoding_hexdump(text)` prints a classic offset, hex, and ascii block, one
16 byte row per line.

## csv and ini

| call | result |
| --- | --- |
| `csv_parse(text, delimiter?)` | list of rows, each a list of fields |
| `csv_build(rows, delimiter?)` | csv text, quoting only when a field needs it |
| `csv_records(rows)` | list of maps keyed by the first row |
| `csv_from_records(records, columns)` | csv text with a header row |
| `ini_parse(text)` | map of section name to map of key to value |
| `ini_build(sections)` | ini text |
| `ini_get(sections, section, key, fallback?)` | one value or the fallback |

csv follows rfc 4180 quoting: doubled quotes inside a quoted field, embedded
commas and newlines, and both `\n` and `\r\n` row endings. an unterminated
quote is an error. ini merges repeated sections, keeps the first position of a
repeated key but takes its last value, and stores keys before the first header
under the empty section name `""`. comments start with `;` or `#`, and matching
single or double quotes are stripped from values.

## toml configuration

`toml` reads and writes the subset of toml that configuration files use:
scalar keys, dotted keys, tables, arrays, arrays of tables, and inline tables.
booleans are returned as `1` and `0` because the language has no bool type,
dates and times are returned as the text they were written as, and an integer
above the signed 63 bit range raises.

| call | result |
| --- | --- |
| `toml_parse(text)` | map holding the whole document |
| `toml_get(document, path, fallback?)` | the value at a dotted path, or the fallback, or `null` |
| `toml_has(document, path)` | `1` or `0` |
| `toml_build(document)` | text for a map, ready to write to a file |

a path is either dotted text such as `"server.tls.enabled"` or a list of keys
such as `["quoted.key", "value"]`, which is the way to reach a key that itself
contains a dot. a number in a path indexes a list, so `"routes.0.path"` reads
the first route. a name after an array of tables selects the last row, matching
how `[users.extra]` attaches to the final `[[users]]` entry. base strings
support the usual escapes plus `\u` and `\U`, literal strings keep backslashes,
and both forms accept the triple quoted multi line variant.

`toml_build` keeps the insertion order of the map. inside each table it writes
scalar keys and ordinary arrays first, then a header for every nested map and
one `[[name]]` block for each record of a list whose entries are all maps. a
map inside an ordinary array becomes an inline table, so a mixed list such as
`[ {a = 1}, 5 ]` stays on one line. a key is bare only when it matches
`[A-Za-z0-9_-]+`; anything else, including an empty key or one with a dot, is
quoted. text escapes quotes, backslashes and control characters, with bytes
below space written as `\u00XX`. an integer prints as an integer, a real keeps
a `.0` when it would otherwise look integral, and `inf` and `nan` are written
as those words.

an empty map produces empty text, and a map whose only entry is an empty map
produces that map's header. `null` values, record values, and keys that are not
strings raise instead of being dropped. a map or list that contains itself, and
a document deeper than a hundred and twenty eight levels, raise as well. the
writer does not emit comments, and it does not preserve dates as dates: a date
that was parsed becomes quoted text, because the language has no calendar type.

## xml documents

`xml` reads a document into a tree of plain maps and writes a tree back. a node
map holds `name`, an `attrs` map of text to text, and a `content` list. content
keeps document order and contains text strings and child node maps, so mixed
text and elements survive a round trip.

| call | result |
| --- | --- |
| `xml_parse(text)` | root node map |
| `xml_element(name, attrs?, content?)` | a new node; omit an argument or pass `null` for empty attrs or content |
| `xml_name(node)` | tag name |
| `xml_attr(node, name, fallback?)` | attribute text, or the fallback, or `null` |
| `xml_text(node)` | direct text children joined together |
| `xml_children(node)` | direct element children in order |
| `xml_find(node, name)` | every descendant with that exact tag, in document order |
| `xml_build(node)` | compact markup text |

the parser accepts an xml declaration, comments, processing instructions, and a
doctype, all of which are skipped. elements may be written as `<a/>` or
`<a></a>`, attributes may use single or double quotes, and the five named
entities plus decimal and hexadecimal character references are expanded. CDATA
sections become text without entity expansion. carriage returns and carriage
return line feeds are folded to a newline, and attribute whitespace becomes a
space. a document must have one root element, names must start with a letter,
an underscore or a colon, attributes cannot repeat, and an unknown entity, a
mismatched closing tag, or trailing text raises. nesting is limited to one
hundred and twenty eight levels.

`xml_build` writes no indentation and no declaration, because added whitespace
would change the text content. an element with empty content becomes
`<name/>`; otherwise it writes `<name>` then each item of content in order and
`</name>`. text escapes `&`, `<` and `>`, and attribute values also escape both
quote characters plus tabs and line breaks. a node with missing fields, a
non-text attribute key or value, content that is not text or a node, a cycle,
or excessive depth raises. the tree is only structural: no namespace
resolution, doctype validation, or schema is performed.

## tar archives

`tar` reads and writes uncompressed ustar archives. reading returns plain maps,
so a program can inspect an archive without unpacking it, and extraction writes
regular files and directories under one destination.

| call | result |
| --- | --- |
| `tar_list(archive)` | one map per entry with `name`, `size`, `mode`, `mtime`, `type` and `link` |
| `tar_read(archive, name)` | bytes of a regular file entry |
| `tar_extract(archive, directory)` | list of the relative paths written |
| `tar_create(entries)` | archive bytes built from a list of entry maps |

an entry map for `tar_create` takes `name` and an optional `type`, `data`,
`mode`, `mtime` and `link`. the type is `file` by default; `dir`, `symlink` and
`hardlink` are also accepted. `data` is the file body, `mode` defaults to `0644`
for a file and `0755` for a directory, `mtime` defaults to the epoch, and a link
entry needs a target in `link`. names are made relative while writing: a leading
`./`, repeated slashes and `.` components disappear, while an absolute name or a
`..` component raises.

the reader accepts ustar and the older v7 header, joins the prefix and name
fields, and decodes both zero padded octal numbers and the big endian base 256
form that gnu tar uses for large values. the checksum is verified against both
the unsigned and the signed sum. listing names an entry as `file`, `dir`,
`symlink`, `link`, `chr`, `blk`, `fifo` or `other`, and keeps a trailing slash
that the archive stored on a directory name. `tar_read` returns the last entry
with that name, matching extraction, and raises when the name is missing or is
not a regular file.

extraction checks every name and type before the first write. it refuses
absolute names, `..` components, and entries that are not regular files or
directories, so symlinks, hard links, device nodes and fifos never land on
disk. normal entries are created relative to the destination, parent
directories are made as needed, and the returned list uses the normalized
names in archive order. file permissions keep only the `0777` bits, never
setuid or setgid, and the stored modification time is applied; a stored mode of
zero falls back to `0644` for a file and `0755` for a directory. directory
permissions are applied after all files are written, deepest first, so a
restrictive directory cannot block its own children.

the writer emits a fresh ustar header for each entry. a name up to a hundred
bytes fits the name field; a longer name is split at a slash into the prefix and
name fields, and a name that still does not fit raises. file data is padded to a
block boundary and the archive ends with two zero blocks. writing a link stores
its target but extraction will refuse it on the way back. pax and gnu long name
headers are not read, so archives that need them raise instead of being
silently misread. there is no compression, no sparse file support, and no
device number handling.

## compression

`compress` writes and reads raw deflate streams, plus the zlib and gzip
containers that wrap deflate with a checksum.

| call | result |
| --- | --- |
| `compress_deflate(text, level?)` | raw deflate bytes |
| `compress_inflate(data)` | text from a raw deflate stream |
| `zlib_compress(text, level?)` | zlib stream with an adler32 trailer |
| `zlib_decompress(data)` | text from a zlib stream |
| `gzip_compress(text, level?)` | one gzip member |
| `gzip_decompress(data)` | text from one or more gzip members |

level runs from `0` to `9` and defaults to `6`. zero stores the input in
uncompressed blocks; higher levels search a longer hash chain for matches. the
writer uses fixed huffman codes with greedy lz77 matches, so its output is valid
deflate that other zlib and gzip tools read, but it is usually larger than a
full encoder that builds dynamic trees.

the reader accepts stored, fixed and dynamic blocks. decompressed output stops
at 256 MiB, so a stream that expands without a declared size cannot exhaust
memory. gzip reading skips the optional extra field, stored name and comment,
verifies the header crc when present, and joins multiple members in order. zlib
preset dictionaries are refused because the dictionary is not carried here. the
trailer checksum is always verified, and bytes after the end of the stream
raise instead of being ignored.

gzip output uses the minimum header: no name, no comment, a zero modification
time, os byte `255`, and the xfl hint at levels `1` and `9`. writing emits one
member even though reading accepts several.

## geography

`geo` works on latitude and longitude in degrees and returns distances in
meters. the model is a sphere with the mean earth radius of `6371008.8`
meters; the distance, destination and box calls accept an optional final radius
when a different sphere is wanted.

| call | result |
| --- | --- |
| `geo_distance(lat1, lon1, lat2, lon2, radius?)` | haversine distance in meters |
| `geo_bearing(lat1, lon1, lat2, lon2)` | initial heading in degrees, `0` to `360` |
| `geo_destination(lat, lon, bearing, meters, radius?)` | map with `lat` and `lon` after travelling |
| `geo_midpoint(lat1, lon1, lat2, lon2)` | great circle midpoint |
| `geo_bounding_box(lat, lon, meters, radius?)` | `min_lat`, `max_lat`, `min_lon`, `max_lon`, `wrap` |
| `geo_valid(lat, lon)` | `1` or `0` |

a box that crosses the antimeridian wraps its longitude back into range and
sets `wrap` to `1`, so `min_lon` can be greater than `max_lon`. a box that
reaches a pole spans every longitude. coordinates outside the degree ranges
raise instead of being silently clamped.

geohash text is a compact cell address. the encoder starts at the longitude
bit, uses the standard base 32 alphabet, and accepts a precision from `1` to
`12`; the default is `12`.

| call | result |
| --- | --- |
| `geo_geohash_encode(lat, lon, precision?)` | geohash text |
| `geo_geohash_decode(text)` | `lat`, `lon`, `error_lat`, `error_lon`, `precision` of the cell center |
| `geo_geohash_bbox(text)` | `min_lat`, `max_lat`, `min_lon`, `max_lon`, `precision` |
| `geo_geohash_neighbors(text)` | `center` plus `n`, `s`, `e`, `w`, `ne`, `nw`, `se`, `sw` at the same precision |

decoding accepts upper and lower case characters. the error fields are half
the cell width and height, so the true point lies within them of the returned
center. neighbors are found by moving one cell in each direction, which keeps
the latitude inside the poles and wraps the longitude.

## units

`units` converts a value between named units in the same category. names are
case insensitive, and spaces, underscores and hyphens are ignored, so `"fl oz"`,
`"fl_oz"` and `"fluid ounce"` all work. common long forms are accepted as
aliases, and every result is a real even when both sides are the same unit.

| category | units |
| --- | --- |
| `length` | `mm cm m km in ft yd mi nmi au ly` |
| `mass` | `mg g kg t oz lb st` |
| `temperature` | `c f k` |
| `area` | `mm2 cm2 m2 km2 ha acre in2 ft2 mi2` |
| `volume` | `ml l m3 cm3 gal qt pt cup floz tbsp tsp` |
| `speed` | `mps kmh mph knot fps` |
| `time` | `ms s min h d week` |
| `data` | `bit byte kb mb gb tb kib mib gib tib` |
| `pressure` | `pa kpa mpa bar atm psi torr mmhg` |
| `energy` | `j kj cal kcal wh kwh btu ev` |
| `power` | `w kw hp ps` |
| `angle` | `deg rad grad turn` |
| `frequency` | `hz khz mhz ghz rpm` |

| call | result |
| --- | --- |
| `units_convert(value, from, to)` | converted real, raising across categories |
| `units_convert_all(value, from)` | map of every unit in the category to its value |
| `units_categories()` | list of category names |
| `units_names(category)` | list of canonical unit names |
| `units_category(unit)` | category name, or `null` for an unknown unit |
| `units_compatible(a, b)` | `1` when both resolve to the same category, else `0` |
| `units_describe(unit)` | `name`, `category`, `factor`, `offset` towards the base unit |

each category has one base unit: meter, kilogram, celsius, square meter, liter,
meter per second, second, byte, pascal, joule, watt, radian and hertz. a unit
is a scale factor towards that base, plus an offset for temperature, which is
why celsius, fahrenheit and kelvin convert correctly instead of only scaling.
`data` uses `kb` for one thousand bytes and `kib` for one thousand and twenty
four, following the decimal and binary prefixes. the customary volume units are
the us definitions.

## validate

`validate` answers a format question with `1` or `0` and never raises for a
malformed string. it checks the shape of a value, and for the numbered
identifiers it also checks the check digit, but it does not prove that an
address exists, a domain is registered, or a card is usable.

| call | accepts |
| --- | --- |
| `validate_email(text)` | one `@`, a local part up to 64 bytes, a valid domain |
| `validate_domain(text)` | dot separated labels, optional trailing dot, total up to 253 bytes |
| `validate_ipv4(text)` | four decimal octets `0` to `255`, no leading zeros |
| `validate_ipv6(text)` | eight hex groups, one `::` compression, optional trailing ipv4 |
| `validate_mac(text)` | six or eight colon or hyphen separated hex pairs |
| `validate_url(text)` | `http`, `https`, `ftp`, `ftps`, `ws`, `wss`, optional host and port |
| `validate_luhn(text)` | two to nineteen digits with a valid luhn checksum |
| `validate_iban(text)` | country code, two check digits, and a mod 97 checksum |
| `validate_isbn10(text)` | ten characters, last may be `x`, weighted mod 11 checksum |
| `validate_isbn13(text)` | thirteen digits with the alternating weight checksum |
| `validate_utf8(text)` | well formed utf-8 with no overlong or surrogate forms |

domain labels are limited to 63 bytes and cannot start or end with a hyphen.
the email local part allows the usual unquoted specials but not two dots in a
row. the url check rejects whitespace, userinfo, and a bare colon with no port
digits, and bounds a port to `1` through `65535`. ipv6 accepts an embedded ipv4
address only as the final group. the iban check folds case and ignores spaces
and hyphens before the checksum, and receives only the generic length range
because per country lengths are not built in.

## matrix

`matrix` stores a dense real matrix as a list of row lists. every call checks
that the input is rectangular and that each cell is a number, so a ragged list
raises instead of producing a partial answer. dimensions are limited to `1000`
per side and one million cells in total.

| call | result |
| --- | --- |
| `matrix_new(rows, cols, fill?)` | a `rows` by `cols` matrix, zero filled by default |
| `matrix_identity(n)` | the `n` by `n` identity |
| `matrix_shape(m)` | map with `rows` and `cols` |
| `matrix_rows(m)` / `matrix_cols(m)` | one dimension |
| `matrix_get(m, row, col)` | the stored cell |
| `matrix_set(m, row, col, value)` | stores a number and returns the matrix |
| `matrix_add(a, b)` / `matrix_sub(a, b)` | elementwise result, shapes must match |
| `matrix_scale(m, factor)` | every cell multiplied by a number |
| `matrix_mul(a, b)` | matrix product, inner dimensions must match |
| `matrix_transpose(m)` | rows and columns exchanged |
| `matrix_dot(a, b)` / `matrix_cross(a, b)` | vector dot product, and the three component cross product |
| `matrix_norm(m)` | frobenius norm of every cell |
| `matrix_trace(m)` / `matrix_determinant(m)` | square matrix invariants |
| `matrix_inverse(m)` | inverse through gauss-jordan elimination |
| `matrix_solve(a, b)` | solves `a * x = b` for a vector or a matrix right hand side |
| `matrix_pow(m, exponent)` | integer power, with `0` returning the identity |

determinant, inverse and solve use gaussian elimination with partial pivoting.
a pivot at or below `1e-12` is treated as singular: the determinant becomes
zero and inverse and solve raise. that tolerance is a deliberate choice for
small dense problems, not a claim about the conditioning of every matrix. the
determinant is computed from the product of the pivots, with one sign flip per
row swap.

## stats

`stats` describes a numeric list. every call rejects an empty list, a non list,
or a non numeric cell, and the paired calls also require equal lengths. variance
and standard deviation are population measures, matching `math_variance`.

| call | result |
| --- | --- |
| `stats_summary(values)` | map with `count`, `sum`, `mean`, `min`, `max`, `range`, `median`, `variance`, `stddev`, `q1`, `q3` |
| `stats_percentile(values, p)` | value at percentile `p` from `0` to `100` |
| `stats_quartiles(values)` | map with `q1`, `q2`, `q3`, `iqr` |
| `stats_mode(values)` | most frequent value, smallest on a tie |
| `stats_range(values)` | largest minus smallest |
| `stats_zscore(value, mean, stddev)` | `(value - mean) / stddev`, deviation must be positive |
| `stats_normalize(values)` | list of z scores, all zero when the spread is zero |
| `stats_covariance(xs, ys)` | population covariance |
| `stats_correlation(xs, ys)` | pearson correlation, raising when a series is flat |
| `stats_linear_fit(xs, ys)` | map with least squares `slope`, `intercept`, `r2` |
| `stats_histogram(values, bins, low?, high?)` | list of counts |
| `stats_moving_average(values, window)` | trailing means, length is `n - window + 1` |
| `stats_rank(values)` | one based ascending ranks, ties share their average rank |

percentiles place the rank at `(n - 1) * p / 100` and blend the two neighbouring
sorted samples, the r-7 rule used by spreadsheet `percentile.inc`, so the median
is `q2` and the quartiles are consistent with it. `stats_histogram` uses the
sample minimum and maximum when bounds are omitted, needs `low < high`, and
counts the top bound in the last bucket. values outside the bounds are ignored
rather than clamped. passing only one bound is an error instead of guessing the
other side. `stats_linear_fit` raises when the x values are flat, because a
slope would be undefined, but a flat y series is accepted and returns slope
zero with `r2` zero.

## time, glob and terminal

`time` turns unix seconds into calendar fields and back. formatting and
parsing use the libc `strftime` and `strptime` patterns. the optional third
argument to the formatting, parsing, and parts calls is a utc flag: it
defaults to `1`, and pass `0` for local time.

| call | result |
| --- | --- |
| `time_now()` / `time_now_ms()` | wall clock seconds or milliseconds since the epoch |
| `time_format(epoch, pattern, utc?)` | formatted text |
| `time_parse(text, pattern, utc?)` | epoch int, or `null` when the text does not match |
| `time_parts(epoch, utc?)` | `year`, `month`, `day`, `hour`, `minute`, `second`, `weekday` (0 is sunday), `yearday` (0 based) |
| `time_from_parts(parts, utc?)` | epoch int from at least `year`, `month` and `day` |
| `time_iso(epoch)` / `time_parse_iso(text)` | `2024-02-29T12:00:00Z` and back, or `null` |
| `time_days_in_month(year, month)` / `time_leap(year)` | calendar facts |
| `time_zone_offset()` | local offset from utc in seconds |
| `time_add_seconds(epoch, seconds)` | shifted epoch |

`time_parse_iso` accepts a bare `YYYY-MM-DD` date as midnight utc and rejects
impossible dates such as february 30. `time_from_parts` checks the month and
day against the real calendar instead of letting `mktime` normalize them.

`glob` is shell style matching without spawning a shell.

| call | result |
| --- | --- |
| `glob_match(pattern, text)` | `1` or `0` |
| `glob_filter(pattern, list)` | matching items, in input order |
| `glob_files(pattern)` | paths from libc `glob`, sorted, empty on no match |
| `glob_escape(text)` / `glob_has_magic(text)` | quote metacharacters, or detect them |

the matcher understands `*`, `?`, `[abc]`, `[a-z]`, `[!abc]` and backslash
escapes. a missing closing bracket is treated as a literal `[`, which keeps
paths like `notes[1` matchable. `glob_files` does not include hidden files
unless the pattern starts with a dot.

`term` bundles the ansi sequences a command line program keeps retyping.

| call | result |
| --- | --- |
| `term_is_tty()`, `term_width()`, `term_height()`, `term_supports_color()` | capability checks |
| `term_strip(text)` / `term_visible_len(text)` | remove csi and osc sequences, count code points |
| `term_color(text, code)` | wrap text in one sgr code and a reset |
| `term_style(text, attributes)` | named attributes such as `bold`, `red`, `bg_blue`, `fg:123`, `bg:123` |
| `term_cursor(row, column)` / `term_clear()` | cursor movement and a full clear |
| `term_link(text, url)` | an osc 8 hyperlink |

`term_supports_color` is false when stdout is not a tty, when `NO_COLOR` is
set, or when `TERM` is missing or `dumb`. `term_visible_len` counts code
points, not terminal cells, so a wide cjk glyph still counts as one. the
width and height calls fall back to `COLUMNS` and `LINES`, then to 80 by 24.

## regular expressions

`regex` wraps the posix extended regular expression engine, so patterns use
`+`, `?`, `{m,n}`, alternation, classes and anchors. matching is on bytes, and
`start` and `end` are byte offsets that can be used with string slices. the
optional flags argument is a bit mask: `1` ignores case, `2` makes `^` and `$`
match at line boundaries, and `3` combines them.

| call | result |
| --- | --- |
| `regex_match(pattern, text, flags?)` | `1` or `0` for an unanchored search |
| `regex_find(pattern, text, flags?)` | map with `match`, `start`, `end`, and a `groups` list, or `null` |
| `regex_find_all(pattern, text, flags?)` | list of match maps, capped at ten thousand |
| `regex_replace(pattern, text, replacement, flags?)` | text with every match replaced |
| `regex_split(pattern, text, flags?)` | list of the pieces between matches |
| `regex_valid(pattern, flags?)` / `regex_escape(text)` | pattern check, or literal quoting |

in a replacement, `$0` is the whole match, `$1` through `$9` are capture
groups, and `$$` is a literal dollar sign. an unmatched group expands to
nothing. empty matches advance by one byte, so `regex_find_all` and
`regex_replace` always terminate.

## randomness, colors and versions

`random` is a deterministic generator for simulations, games, and sampling. it
is separate from the operating system entropy behind `crypto`; the state is
thread local, and a fresh state is seeded from `crypto` unless `random_seed`
runs first. seeding the same value twice reproduces the same sequence.

| call | result |
| --- | --- |
| `random_seed(seed)` | reset the generator from an int |
| `random_int(low, high)` | uniform int, both ends inclusive |
| `random_real()` / `random_bool()` | uniform real in `[0, 1)`, or `0`/`1` |
| `random_shuffle(list)` | a shuffled copy, leaving the input alone |
| `random_choice(list)` | one item, or `null` for an empty list |
| `random_sample(list, count)` | `count` distinct items, in random order |
| `random_normal(mean?, deviation?)` | box-muller normal draw, default 0 and 1 |

`color` parses css style hex and a small set of names, then converts and
combines the result. every call accepts `#rgb`, `#rgba`, `#rrggbb`,
`#rrggbbaa`, a named colour, or a map with `r`, `g`, `b` and an optional `a`.

| call | result |
| --- | --- |
| `color_parse(value)` | map with `r`, `g`, `b`, `a`, each `0` to `255` |
| `color_hex(value, with_alpha?)` | `#rrggbb`, or `#rrggbbaa` when asked |
| `color_rgb(r, g, b)` | map from three channels |
| `color_hsl(value)` / `color_from_hsl(h, s, l, a?)` | hue `0..360`, saturation and lightness `0..100` |
| `color_blend(first, second, amount)` | linear mix, amount `0..1` |
| `color_lighten(value, amount)` / `color_darken(value, amount)` | mix towards white or black |
| `color_invert(value)` | channels flipped, alpha kept |
| `color_luminance(value)` / `color_contrast(a, b)` | wcag relative luminance and contrast ratio |

`semver` parses semantic versions, compares them by precedence, and bumps one
field at a time. a version is accepted as text, with an optional leading `v`,
or as the map `semver_parse` returns. build metadata is carried through parsing
and formatting but ignored when ordering.

| call | result |
| --- | --- |
| `semver_parse(text)` | map with `major`, `minor`, `patch`, `prerelease`, `build`, or `null` |
| `semver_is_valid(text)` | `1` or `0` |
| `semver_format(version)` | canonical text |
| `semver_compare(a, b)` | `-1`, `0` or `1` by semantic version precedence |
| `semver_bump(version, part)` | text with `major`, `minor` or `patch` raised, dropping pre-release and build |
| `semver_sort(list)` | versions in ascending precedence, stable for equal builds |

## durations, binary and identifiers

`duration` stores fixed lengths in milliseconds. calendar years and months are
not accepted, because their length depends on the starting date; use the
calendar calls in `time` for those. the iso form follows `P3DT4H5M6S`, and the
short form is the shape a command line usually shows: `3d 4h 5m 6s`.

| call | result |
| --- | --- |
| `duration_parse(text)` | milliseconds, accepting either the short or the iso form |
| `duration_parse_iso(text)` | milliseconds from the `P` form only |
| `duration_format(ms)` | short text such as `1h 30m` |
| `duration_iso(ms)` | `PT1H30M`, `P1D`, or `PT1.5S` |
| `duration_parts(ms)` | map with `days`, `hours`, `minutes`, `seconds`, `milliseconds`, `negative`, `total_ms` |

the short form needs a unit, so a bare number is an error rather than a guess.
fractions are accepted and rounded to the nearest millisecond. a fraction must
be the last component in the iso form, which matches the standard.

`binary` packs and unpacks a compact format string. the default byte order is
little endian, and a leading `<` or `>` selects either order; `!` also means
big endian. a count before a code repeats it, so `4i` is four signed 32 bit
words and `2s` is two length-prefixed strings.

| code | meaning |
| --- | --- |
| `b` / `B` | signed or unsigned byte |
| `h` / `H` | signed or unsigned 16 bit word |
| `i` / `I` | signed or unsigned 32 bit word |
| `q` / `Q` | signed or unsigned 64 bit word |
| `f` / `d` | 32 or 64 bit float |
| `s` | a string with a 32 bit length prefix |
| `x` | one padding byte, consuming no value |

| call | result |
| --- | --- |
| `binary_pack(format, values)` | bytes holding the encoded values |
| `binary_unpack(format, bytes)` | list of values, raising on a short or long input |
| `binary_size(format)` | fixed byte count, refused when a string field is present |

`Q` cannot represent a value above the signed 63 bit language maximum, and
`binary_unpack` raises instead of returning a corrupted int. strings carry a
32 bit byte length, not a character count.

`uuid` handles the text and raw forms of a 16 byte identifier; generating one
stays in `crypto.uuid4`. parsing accepts the canonical hyphenated form, the
same hex without hyphens, and braces around either.

| call | result |
| --- | --- |
| `uuid_parse(text)` | map with `text`, `version`, `variant`, `nil`, `bytes`, or `null` |
| `uuid_valid(text)` | `1` or `0` |
| `uuid_version(text)` / `uuid_variant(text)` | version nibble, or `ncs`, `rfc4122`, `microsoft`, `future` |
| `uuid_normalize(text)` | lowercase canonical text |
| `uuid_nil()` | the all-zero identifier |
| `uuid_to_bytes(text)` / `uuid_from_bytes(bytes)` | raw 16 bytes, or text from raw bytes |

## socket and http extras

the networking layer gained lifecycle, option, unix domain, and inventory calls:

| call | result |
| --- | --- |
| `net_shutdown`, `net_fd`, `net_socket_type`, `net_is_open` | state and teardown |
| `net_nodelay`, `net_keepalive`, `net_reuseaddr` | boolean socket options |
| `net_recv_timeout`, `net_send_timeout` | millisecond timeouts |
| `net_recv_buffer`, `net_send_buffer(handle, bytes?)` | read or set the kernel buffer |
| `net_error` | the pending `SO_ERROR` value |
| `net_unix_listen`, `net_unix_connect`, `net_unix_pair`, `net_unix_address` | unix domain sockets |
| `net_interfaces`, `net_service_port`, `net_service_name` | host inventory and `/etc/services` |

`net_interfaces` returns a sorted list of maps with `name`, flags, `mtu`,
`mac`, and an `addresses` list. mac extraction is linux only. service lookups
return `null` when `/etc/services` has no entry.

the http helpers expose the pieces the client already used, plus a minimal
server loop:

| call | result |
| --- | --- |
| `http_parse_url(url)` / `http_build_url(parts)` | url map and back |
| `http_parse_query(text)` / `http_build_query(map)` | decoded query map and back |
| `http_status_text(code)` | reason phrase, or `Unknown` |
| `http_parse_request(text)` / `http_parse_response(text)` | message map |
| `http_build_request(method, target, headers, body?)` | request text |
| `http_build_response(status, headers, body?)` | response text |
| `http_accept(listener)` | request map plus its `handle` |
| `http_respond(handle, status, headers, body)` | write a response and close |

`http_accept` reads the request head and a content-length body itself, caps
headers at 256 kb, caps bodies at 64 mb, and rejects chunked request bodies.
`http_respond` writes HTTP/1.0 with `Connection: close`, then closes the handle,
so the script does not have to remember to. this is a way to build a small test
server, not a production server: there is no keep-alive, no pipelining, and no
tls.

## numbers

integers are exact and 63-bit. reals are IEEE-754 doubles boxed on the heap so
the tagged value layout stays uniform. a literal containing a dot or an exponent
is a real: `1.5`, `0.25`, `1e3`, `2.5e-1`.

arithmetic promotes when either operand is a real. `1 + 2.5` is `3.5`,
`1 / 2` is `0`, and `1 / 2.0` is `0.5`. int/int keeps integer division and
modulo, while real `%` uses `fmod`. comparisons are numeric across types, so
`1 == 1.0` is true.

integral reals hash like their integer value, which means `m[1]` and `m[1.0]`
address the same map entry. `float(x)` converts an int, null, or numeric string;
`int(x)` truncates a real toward zero. `floor`, `ceil`, and `round` return ints,
while `sqrt`, `pow`, `abs`, `min`, and `max` keep real results.

`print` always shows a decimal point for integral reals (`2.0`) and formats
`inf`, `-inf`, and `nan`. zero ints, zero reals, and null are false; every other
object is true. division by zero raises an error for reals as well as ints, even
though the underlying type could represent infinity.

## modules and imports

<!-- exported names are mangled per module, which is why two files can both define clamp -->
a `.vx` file may import other `.vx` files. each file is compiled as its own
module and the loader links them into one program before verification.

```virex
// util.vx
var calls = 0;

fn track(x) {
    calls = calls + 1;
    return x;
}

fn call_count() {
    return calls;
}
```

```virex
// main.vx
import "util.vx";

fn main() {
    print(track(7));
    print(call_count());
    return 0;
}
```

rules:

- `import "path";` is a top level statement. a `.vx` suffix is added when the
  path has no extension
- paths are resolved relative to the importing file first, then through each
  `-I dir` / `--include dir` in command line order
- all top level functions of an imported module are visible to the importer
- top level globals are private to their module; they cannot be read or written
  from another file
- imports are not transitive. if `a` imports `b` and `b` imports `c`, then `a`
  must import `c` itself to call `c`'s functions
- the same file is loaded once even when several modules import it, so its
  globals are shared by every caller in the diamond
- import cycles are rejected with the path chain
- initialisers run dependency first. a module may call an imported function
  while setting up its own globals
- only the file passed on the command line needs a `main` function. imported
  files may contain just functions and globals
- two direct imports that export the same function name are an error

```sh
./build/virex examples/modules/main.vx
./build/virex -I examples/modules examples/modules/main.vx
```

## records and methods

`type` declares a record with a fixed, ordered field list. the constructor takes
exactly those fields, in order.

```virex
type Point {
    x,
    y,
}

fn Point.length(self) {
    return sqrt(float(self.x * self.x + self.y * self.y));
}

fn Point.shift(self, dx, dy) {
    self.x += dx;
    self.y += dy;
    return self;
}

fn main() {
    let p = Point(3, 4);
    println(p.length());
    p.x += 10;
    print(p);
}
```

rules:

- fields are read and written with `p.x`; both plain and compound assignment
  work, including nested paths such as `box.point.x += 1;`
- a method is `fn Type.name(self, ...)`. `self` is an ordinary first parameter
  and must be listed explicitly
- method calls dispatch on the runtime record type through a per-type member
  table, so two types may define the same method name independently
- a method may return `self`, which makes chaining work:
  `p.shift(1, 1).shift(2, 2)`
- record types and their methods are exported by imports just like functions.
  a constructor for an imported type uses the imported field list
- records are gc objects. fields are marked transitively, so linked lists,
  trees, and cycles are ordinary heap values
- `print` formats a record as `Type{field: value, ...}`
- unknown fields and methods are rejected before the program runs; a method
  call on the wrong type fails at runtime
- a constructor's argument count must match the declared field count

records are not classes: there is no inheritance, visibility, or per-instance
method table. that keeps the representation one header, one `value*` field
buffer, and a `type_id`.

## types and interfaces

annotations are optional everywhere, so a program starts untyped and grows
contracts where they matter. a written annotation is a runtime check: the value
crossing that boundary is validated once, and a mismatch raises a catchable
error instead of corrupting a later operation.

```virex
interface Shape {
    fn area(self): real;
    fn scale(self, by: real): Shape;
}

type Circle implements Shape {
    radius: real,
}

fn Circle.area(self): real {
    return 3.14159 * self.radius * self.radius;
}

fn Circle.scale(self, by: real): Shape {
    return Circle(self.radius * by);
}

fn grow(s: Shape): Shape {
    return s.scale(2.0);
}

fn main() {
    let c = Circle(2.0);
    let bigger = grow(c);
    println(bigger.area());
}
```

annotation names:

| name | accepts |
| --- | --- |
| `any` | every value |
| `null` | only `null` |
| `int` | integer values |
| `real`, `float` | reals, and ints promoted by the contract |
| `num` | ints and reals |
| `string` | strings |
| `list` | lists |
| `map` | maps |
| `fn`, `function` | closures and function values |
| a record name | a record of exactly that type |
| an interface name | any record carrying the promised methods |

`real` and `num` accept an integer value, but they do not rewrite it. integer
arithmetic stays integer until one operand is a real, so `start / 4` is integer
division while `start / 4.0` is real division. use `float(x)` when the value
itself must become a real.

the grammar for an annotation is a name with an optional `?` suffix. `string?`
accepts a string or `null`; `any?` is normalised to `any` because `any` already
covers null.

placement:

- parameters and returns: `fn scale(n: real, by: num): real { ... }`
- locals and globals: `let count: int = 0;` and `var limit: int = 10;`. a
  later assignment runs the same check, so a typed binding keeps its promise
- record fields: `type Point { x: int, y: int, }`. the constructor validates
  every field before the record exists, and every later field write repeats it
- lambda parameters and returns follow the function form:
  `let f = fn (n: int): int { return n * 2; };`
- a typed function that falls off the end returns `null`, which fails its
  return check. that turns a missing `return` into a clear error

a failed check reports `kind` `type` and the boundary in `name`
(`check_type`, `new_struct`, or `store_field`). because it is an ordinary
runtime error, `try`/`catch` can handle it like any other failure.

interfaces are contracts, not base types. a record satisfies an interface when
it has a method of that name with the promised arity, and separate checks apply
to the signatures:

- a method parameter may accept everything the interface promises. this is the
  usual contravariant rule, so `num` satisfies an `int` promise
- a method return may deliver no more than the interface promises. this is the
  usual covariant rule, so `int` satisfies a `real` promise
- an unannotated parameter or return is compatible in both directions, which
  keeps gradual code easy to adopt
- naming an interface in an `implements` clause makes these checks a compile
  error. omitting the clause is still allowed: the interface annotation on a
  parameter or return performs the same check at run time, which is what makes
  imported records usable without their source

interfaces may be declared before or after the types that implement them, and a
type may list several interfaces. interface definitions are compile time only;
they are not stored in the module container. an importer receives them from the
module graph, so an imported interface name can appear in a local `implements`
clause or annotation.

the language server compiles with lenient annotations: a name it has not
resolved yet, such as one exported by an import that is still loading, is left
unchecked instead of producing a false error. a real syntax error is still
reported.

limitations: there are no generics, unions, or function types with parameter
and return detail, so `list`, `map`, and `fn` do not describe their contents.
there is no flow based narrowing; `if (x != null)` does not retype `x`, it only
produces a checked value at the boundary. annotations never change how a value
is represented, which is why `real` accepts an int without converting it.

## functions and closures

functions are first class values. a top level function name used without
parentheses produces a callable value, and a function literal captures the names
it can see.

```virex
fn make_adder(by) {
    return fn (x) {
        return x + by;
    };
}

fn twice(f, x) {
    return f(f(x));
}

fn main() {
    let add2 = make_adder(2);
    println(add2(40));
    println(twice(add2, 0));
}
```

rules:

- captured locals live in heap cells. a closure captures the cell, so the
  closure and the outer function see the same variable. assigning through a
  closure updates the outer local, and two closures over one slot observe each
  other's writes
- capturing does not clone heap objects. a captured list still points at the
  same list, and the cell only adds a layer for the variable binding itself
- nested functions may capture from any enclosing frame; the cell is passed
  through each frame on the way to the closure that needs it
- a function that contains a function literal boxes its parameters and locals.
  plain functions keep values directly in stack slots and stay on the fast path
- `let f = fn (...) { ... };` may call `f` inside the literal. the compiler
  binds the cell before compiling the body, so direct local recursion works.
  mutually recursive literals can use a forward `let` slot
- `fn name(...) { ... }` inside a function is a named local closure. it is
  bound to its cell before the body compiles, so it may call itself, capture
  outer locals, and be passed around like any other function value. named local
  functions in one block are pre-scanned, so they may call each other or refer
  to one declared later; the calls still run after the declarations execute
- globals are not captured. a nested function reads and writes them directly
- a `for` loop variable and a local declared inside a loop body get a fresh
  cell each iteration, so a closure made in one pass keeps that pass's value
- a record field may hold a function value. `b.f(1)` uses a method of that name
  when the record type has one, otherwise it calls the function in field `f`
- builtins (`len`, `str`, `sqrt`, `push`, ...) and native library functions
  (`split`, `read_file`, ...) are values too. the compiler emits a tiny hidden
  thunk that forwards its arguments to the same opcode or native a direct call
  would use, so `let n = len; n(xs)` behaves like `len(xs)`. as with direct
  calls, a builtin or native name wins over a user function of the same name
- function values print as `<fn name>`, or `<fn lambda>` for a literal
- calling a non function value, a closure with the wrong argument count, or a
  non callable field is a runtime error
- closures are gc objects. captured values are marked transitively, so a
  closure may outlive the frame that made it
- the jit leaves blocks with closures and indirect calls to the interpreter

see `examples/functions.vx` for composition, currying, counters, and function
valued record fields.

## match

`match` compares one value against case expressions in source order. a case may
list several expressions separated by commas. the first match runs its body and
then leaves the match; there is no fallthrough and no automatic `break`.

```virex
fn name_of(n) {
    match (n) {
        case 0: { return "zero"; }
        case 1, 2, 3: { return "small"; }
        default: { return "other"; }
    }
    return "unreachable";
}
```

the subject expression is evaluated once and may be an int, real, string, null,
record, or any other comparable value. case expressions are ordinary
expressions evaluated during dispatch, so they may call functions. `default`
must be the last arm and runs only when nothing matched. `break` and `continue`
inside an arm still target the enclosing loop, since a match is not a loop.

## exceptions

`throw expr;` raises a value. `try { ... } catch (e) { ... }` runs the body
until it completes or throws. a named catch binds the thrown value to a fresh
local; a bare `catch { ... }` discards it.

```virex
fn check(n) {
    if (n < 0) {
        throw "negative";
    }
    return n;
}

fn main() {
    let total = 0;
    for (let i = -1; i < 3; i += 1) {
        try {
            total += check(i);
        } catch (e) {
            println("skip: " + e);
        }
    }
    return total;
}
```

runtime rules:

- a handler records its catch target, the owning call frame, and the operand
  stack height at `try_begin`. `try_end` pops it on the normal path
- `throw` walks the handler stack newest first. handlers owned by callee frames
  still above the catch frame are discarded, those frames are popped, the
  operand stack is rewound, and the thrown value is pushed at the catch label
- a throw inside a catch is caught by the enclosing `try`, so rethrowing is just
  `throw e;`
- any value can be thrown: ints, strings, lists, or maps. thrown heap values stay
  reachable through the operand stack until the catch consumes them
- `return`, `break`, and `continue` that leave a `try` body emit `try_end` first,
  so an abandoned handler never captures a later throw
- explicit `throw` and runtime errors both reach the handler. a failing builtin,
  native, assertion, index, field, or type check becomes a structured error
  value instead of stopping the machine
- faults in the machine itself stay fatal and bypass the handler stack: fuel
  exhaustion, a bad opcode, operand stack overflow or underflow, corrupt
  closures or records, broken bytecode invariants, and out of memory
- an uncaught throw becomes `uncaught exception: <value>`. an uncaught runtime
  error keeps its category, origin and errno, for example
  `uncaught os error: fs_read_bytes: No such file or directory [code 2]`
- blocks that contain `throw`, `try_begin`, or `try_end` run in the interpreter;
  the jit bails out for them and resumes on the surrounding integer code

a caught runtime error is a normal map with a marker and a fixed set of fields.
`error_is` is the test, because a user map may also contain `message`:

| field | meaning |
| --- | --- |
| `__error` | marker, `1` for a runtime error |
| `message` | the message the failing operation produced |
| `kind` | `runtime`, `type`, `field`, `key`, `os`, `format`, `range`, `assert`, `value`, or `user` |
| `name` | the native that raised it, or `runtime` for an opcode |
| `code` | errno or module number, `0` when there is none |
| `pc` | bytecode offset where the error was raised |
| `trace` | captured call stack at raise time, empty only for `error_make` |

```virex
fn main() {
    try {
        fs_read_bytes("/missing");
    } catch (e) {
        if (error_is(e)) {
            println(error_kind(e) + " " + error_name(e));
            println(error_message(e));
            println(str(error_code(e)));
            println(error_trace(e));
        }
    }
}
```

`error_make(message)` builds a user error; the optional arguments are
`kind`, `name`, and `code`. `error_is`, `error_message`, `error_kind`,
`error_name`, `error_code`, `error_pc`, and `error_trace` read an error and
raise a `type` error for any other value. `throw error_make(...)` enters the
same handler path as a native failure, while its uncaught message keeps the
language wording.

## tasks and channels

tasks are cooperative green threads. every task runs on the same os thread,
shares the heap and the global table, and gives up the cpu only when it calls
`task_yield`, `task_sleep`, or blocks on a channel. channels carry one value
per send and are the normal way for tasks to meet.

```virex
fn producer(ch, base) {
    let i = 0;
    while (i < 3) {
        channel.send(ch, base + i);
        i += 1;
    }
}

fn main() {
    let ch = channel.new(2);
    let low = task.spawn(producer, [ch, 0], "low");
    let high = task.spawn(producer, [ch, 10], "high");
    let total = 0;
    let i = 0;
    while (i < 6) {
        total += channel.recv(ch);
        i += 1;
    }
    task.join(low);
    task.join(high);
    println(total);
}
```

task functions:

| function | behavior |
| --- | --- |
| `task_spawn(fn, args, name)` | start a task and return its id. `args` defaults to `[]` and `name` defaults to `task-<id>` |
| `task_yield()` | move to the back of the run queue and let a peer run |
| `task_sleep(ms)` | park for at least `ms` milliseconds without burning cpu |
| `task_join(id)` | wait for a task, reap its machine and stack, and return its result |
| `task_self()` | id of the running task; the entry task is `0` |
| `task_state(id)` | `runnable`, `running`, `blocked`, `sleeping`, or `finished` |
| `task_result(id)` | result of a finished task, without waiting |
| `task_failed(id)` | `1` when a finished task ended with an error |
| `task_finished(id)` | `1` once the task stopped |
| `task_error(id)` | null, or a map with `message`, `kind`, `name`, `code`, `pc`, `fatal` |
| `task_cancel(id)` | request cancellation, returning `0` if the task already finished or was already asked |
| `task_stats()` | counters for spawns, completions, failures, cancellations, yields, switches, channels, sends, and receives, plus `current`, `live`, and `total` |

joining a failed task rethrows the failure as a `task` error named
`task_join`; `task_result` uses the same rule with the name `task_result`. the
original classification stays on the task record and is still readable through
`task_error` after the join. a task that catches cancellation can return a
value normally. a task that does not catch it fails, so an unguarded join raises
a `task` error.

channel functions:

| function | behavior |
| --- | --- |
| `channel_new(capacity)` | create a channel. capacity `0` is a rendezvous, and the upper bound is 1,000,000 |
| `channel_send(ch, v)` | hand `v` to a waiting receiver or buffer it, blocking when neither is possible |
| `channel_recv(ch)` | take the next buffered or waiting value, blocking when the channel is empty |
| `channel_try_send(ch, v)` | send without blocking, returning `1` on success and `0` when full |
| `channel_try_recv(ch)` | receive without blocking, returning `[1, value]` or `[0, null]` |
| `channel_close(ch)` | close once and wake every parked sender and receiver |
| `channel_closed(ch)` | `1` after close |
| `channel_len(ch)` | number of buffered values |
| `channel_capacity(ch)` | capacity passed at creation |
| `channel_info(ch)` | map with `id`, `capacity`, `length`, `closed`, `senders`, `receivers`, `sent`, `received` |

a send or blocking receive on a closed channel raises a `channel` error.
values already buffered remain readable through `channel_try_recv` after close,
and a drained closed channel reports empty instead of blocking. close is
idempotent. `channel_try_send` on a closed channel raises rather than returning
`0`, so a silent failure cannot be mistaken for a full buffer.

runtime rules:

- scheduling is round robin. the cursor advances after every run, so `yield`
  really hands the cpu to a peer instead of walking straight back
- tasks share the heap. a suspended task's operand stack, locals, captured
  cells, and a value parked in a channel buffer are all gc roots
- if no task is runnable and no timer can fire, the runtime raises a `deadlock`
  error on the entry task. it is a final error: the program cannot make progress
- a task machine always runs interpreted, even when the entry machine uses the
  jit, because compiled blocks are not shared between machines
- the entry task gets a 2 mb fiber stack, while a spawned task defaults to
  256 kb. a native that recurses deeply is bounded by the stack of the task
  that called it, and an overflow is not catchable
- joining reaps the fiber and machine but keeps the record, so the state, error,
  and result remain queryable. tasks that are still running when the entry task
  returns are abandoned with the runtime
- there is no preemption, no task priority, and no work stealing. a compute
  bound loop must yield, sleep, or use a channel, or it keeps the thread until
  it returns
- a channel carries a single value. there is no select over several channels,
  no receive timeout, and no cross process or cross thread use yet

## language server

`virex lsp` runs a language server over stdin and stdout. it speaks json-rpc 2.0
with `Content-Length` framing and no dependencies beyond the standard library,
so an editor can start the same binary it already uses to run programs.

```sh
./build/virex lsp
```

the server keeps the full text of every open buffer and recomputes its state on
each change. it answers:

- `initialize` with full document sync, hover, definition, references,
  document highlight, completion, document symbol, and workspace symbol
  capabilities
- `textDocument/publishDiagnostics` after open and change. analysis compiles
  without requiring a `main`, so library files are valid on their own, and
  direct imports are resolved relative to the importing file so calls into a
  sibling module are not reported as unknown. annotations the server cannot
  resolve yet are left unchecked, so an editor buffer that names an interface or
  record from a module still loading does not produce a false error
- `textDocument/hover` with the declaration text, kind, and word range
- `textDocument/definition` for functions, methods, types, interfaces, globals,
  locals, parameters, and fields. builtins and natives have no source location
  and return null
- `textDocument/completion` from document symbols, language keywords, builtins,
  and every registered native, filtered by the word prefix at the cursor
- `textDocument/references` and `textDocument/documentHighlight` over identifier
  tokens. comments and string literals are skipped, and both are capped so a
  pathological buffer cannot flood a client
- `textDocument/documentSymbol` for module level functions, methods, types,
  interfaces, and globals, and `workspace/symbol` across every open buffer
- `shutdown` and `exit` with the state transitions the specification requires

positions are utf-16 code units, and lines are zero based. the compiler counts
columns in bytes, so diagnostics convert through the buffer before they are
published; a source line with an emoji therefore points at the same visual
column an editor shows. completion, hover, and definition use the same mapping
in reverse.

a minimal neovim setup, assuming the binary is built in the checkout:

```lua
vim.lsp.start({
  name = "virex",
  cmd = { "./build/virex", "lsp" },
  root_dir = vim.fn.getcwd(),
})
```

the server uses the file part of `file://` uris. import resolution during
analysis uses the importing file's directory and an added `.vx` suffix; the
include directories passed to a real run with `-I` belong to the project build
and are not read from an editor session yet. the compiler reports the first
error it finds rather than recovering and listing several, so a single
diagnostic is expected until parsing can continue after a failure.

## debugging

a runtime error names the failing source line and walks the call stack, using
the file table stored in the artifact:

```
vm error at 24: division by zero
  at lib/util.vx:4 (boom)
  at main.vx:10 (main)
```

the vm can start without running and then execute one bytecode instruction at
a time, which the bytecode debugger uses for real stepping, breakpoints, and
watchpoints. the interpreter is used while the debugger is attached.

```sh
./build/virex --debug examples/fib.vx
./build/virex --debug --break 15 examples/fib.vx
printf 'step 4\nbt\nlocals\ncontinue\nquit\n' > /tmp/dbg.txt
./build/virex --debug-script /tmp/dbg.txt examples/fib.vx
```

commands: `step [n]`, `continue`, `break <pc>`, `delete <pc>`,
`info break`, `watch load|store|value <pc>`, `info watch`, `bt`, `stack`,
`locals`, `globals`, `print <$pc|$sp|local N|global N|stack N|result>`,
`disasm`, `gc`, `help`, and `quit`.

`--debug-script` echoes nothing and reads commands until the program ends or a
`quit`. when the source came from `.vx`, the debugger also prints the original
source line for the current instruction and the line table is preserved inside
`.vxc` modules.

## go to c++ compiler

`compiler/` holds `goc`, a go to c++17 compiler written in virex. it is a real
large virex program that exercises modules, records, maps, exceptions, and text
handling. it reads a strict subset of go, checks it, and emits readable c++
that g++ builds against the header-only runtime in `compiler/runtime/gocpp.hpp`.

```sh
./build/virex compiler/main.vx -- hello.go -o hello.cpp
./build/virex compiler/main.vx -- hello.go --build hello --run
./build/virex compiler/main.vx -- ./mypkg --build hello --run
./build/virex compiler/main.vx -- main.go helper.go --root . --build hello
```

`tools/goc.vx` wraps the same pipeline in a compile-and-run command written in
virex. it builds into a temporary directory, forwards the program's arguments
after `--`, passes stdout, stderr, and the exit status through, and cleans up
unless `-o` or `--keep` keeps the binary:

```sh
./build/virex tools/goc.vx -- main.go -- arg1 arg2
./build/virex tools/goc.vx -- ./cmd/tool -o /tmp/tool
```

flags are `-o PATH`, `--build PATH`, `--run`, `--keep`, `--runtime DIR`,
`--root DIR`, `--dump-tokens`, and `--dump-ast`. the positional arguments may be
one file, several files, a package directory, or a mix. emitted code lives in
`namespace gopkg`, uses `std::int64_t` for `int`, builds with `-fwrapv` and
`-pthread`, and prints through a runtime that follows go's `fmt` spacing and
float formatting closely enough for byte for byte tests.

m1 covers one `package main` file, scalar types, functions with zero or one
result, `var`/`const`/`:=`, all `if` and `for` forms, conversions, and a slice
of `fmt`, `strconv`, `math`, and `os`. m2 adds slices, arrays, composite
literals, `append`/`copy`/`make`, slicing, and `for range` over slices,
arrays, strings, and integers (Go 1.22+). m3a adds named
structs, keyed and positional literals, field access, `&`/`*`, pointer and
value receivers, and go-style struct printing. m3c adds defined types over
basic, slice, array, map, and pointer bases, recursive definitions such as
`type Tree map[string]Tree`, and `fmt` support for `String()` and `Error()`.
m4 adds Go maps, `range` over maps, reference semantics for map copies, and a
C++17 standard library bridge in `compiler/runtime/gocpp_std.hpp`, with wrappers
for `strings`, `sort`, `bytes`, `path/filepath`, `path`, `strconv`,
`unicode/utf8`, `math/bits`, and `math/rand`. m4b adds multiple results,
`error` with `errors.New` and `fmt.Errorf`, user error types, `strconv.Atoi`
error values, comma-ok map reads, and the byte counts returned by `fmt.Print*`.
m4c adds named results with bare `return`, `defer` with eager argument capture
and last-in-first-out execution, panic unwinding through every frame, and
`recover` as an `error`. address-taken locals are heap allocated so a deferred
pointer stays valid. emitted code is compiled with `-Werror`. interfaces and
generics have their own milestones.
m5 adds packages and multiple files. `compiler/link.vx` discovers every package
reachable from the inputs, resolves `./x`, `../x`, and `go.mod` module paths,
flattens the program into one synthetic file with per-package name prefixes,
rewrites qualified selectors and type names, deduplicates standard library
imports, and orders packages by dependency. `func init` runs through a per
package guard variable so C++ static initialization reproduces go's
dependencies-first order. m6a adds expression `switch`: tagged and tagless
forms, init statements, multi-value cases, `default` in any position,
`fallthrough`, and `break`/`continue` with Go's nesting rules. a switch lowers
to a case index and guarded blocks, so it composes with loops and with the
defer frame machinery. m6b adds embedded fields: `u.ID` reaches a field of an
embedded `Base`, embedded pointer fields are dereferenced where Go dereferences
them, methods are promoted with the same shallowest-match rule, and ambiguous
selectors are rejected. m6c enforces package visibility, so an unexported name,
method, or struct field from another package is rejected before emission.
m7 adds function literals, closures, and function values. a captured local is
lifted into a `shared_ptr` cell, so a closure that outlives its declaring frame
keeps live storage; captured parameters, receivers, and named results are
cell-ized the same way, and nested closures share the same cell. classic `for`
loops give each iteration its own captured variable, matching Go 1.22, and
`continue`, `break`, and multi-assignment posts are preserved. struct fields of
function type are callable as methods, nil function values panic like Go, and
deferred function values and literals run in LIFO order. m8 widens the standard
library bridge: `sort.Slice`, `sort.SliceStable`, `sort.SliceIsSorted`, and
`sort.Search`; the rune helpers `strings.Map`, `IndexFunc`, `FieldsFunc`,
`ContainsRune`, `IndexRune`, and the byte and split variants; `strconv.ParseInt`,
`ParseUint`, `FormatUint`, `ParseBool`, `ParseFloat`, and `QuoteRune`; more
`math` functions; `bytes.Split`, `Join`, `Fields`, `TrimSpace`, and `Index`; and
`rand.Perm` and `rand.Shuffle`. slices of `bool` compile through
`std::vector<bool>` proxies. m9 adds host libraries: `os.ReadFile`,
`WriteFile`, `Mkdir`, `MkdirAll`, `Remove`, `RemoveAll`, `Rename`, `Getwd`,
`Chdir`, `TempDir`, and `os.Args`; `time.Sleep` and the duration constants;
the `unicode` classification and case helpers; `encoding/hex` and
`encoding/base64` with Go's error text; a from-scratch `crypto/sha256.Sum256`
and `hash/crc32.ChecksumIEEE`; and `strings.EqualFold`, `ToTitle`, `Cut`,
`CutPrefix`, and `CutSuffix`. `fmt` now formats `[]byte` and `[N]byte` with
`%x`, `%X`, `%s`, and `%q`, so a checksum prints exactly as it does in Go.
m9c adds more host helpers: `os.Hostname`, `UserHomeDir`, `Executable`,
`Setenv`, `Unsetenv`, and `Environ`; `filepath.Split`, `SplitList`, and `Abs`;
`encoding/binary` little and big endian integers; the `sort` `IsSorted` and
search helpers for strings and floats; and a from-scratch `crypto/md5.Sum`.
m9d adds the empty interface: `any` and `interface{}` are real dynamic values
backed by `gocpp::Any`, with type assertions, comma-ok assertions, and
`switch v := x.(type)` including `nil`, type lists, and `default` in any
position. untyped constants take their Go default type when boxed, interfaces
compare with `nil`, other interfaces, and concrete values, and `fmt` prints the
dynamic value for every verb. call arguments, returns, map values, struct
fields, composite literals, and `append` all box correctly. the design, scope
matrix, and honest gaps are in `docs/go-to-cpp.md`.
m9e adds variadic functions: `func f(xs ...T)`, `f(xs...)`, variadic methods,
function literals, and function values. the parameter behaves as a `[]T` in
the body, trailing `any` arguments box with their default type, and the checker
rejects a non-final variadic parameter, `xs...` on a non-variadic function, and
too few fixed arguments. the design, scope matrix, and honest gaps are in
`docs/go-to-cpp.md`.
m10 adds concurrency. channels are first class in all three directions, with
unbuffered and buffered `make`, send, receive, comma-ok receive, `close`,
`range` over a channel, and a `select` that supports send cases, receive cases,
a `default`, and `break`. a `go` statement evaluates the callee and its
arguments in the current goroutine and runs the call on a detached host thread,
so Go's pass-by-value arguments and the Go 1.22 per-iteration loop variable both
hold. `sync.Mutex`, `RWMutex`, `WaitGroup`, and `Once` map to runtime handles
whose state is shared behind a pointer, so a handle copied into a goroutine
guards the same lock. `time.Duration` is a named `int64` of nanoseconds, the
duration constants are typed, and `time.Sleep` accepts them. the design, scope
matrix, and honest gaps are in `docs/go-to-cpp.md`.
m11 adds general interfaces: a non-empty interface is a dynamic `gocpp::Iface`
with a per-type method table, so calls dispatch on the concrete value. the
method set follows Go, including pointer receivers and methods promoted through
embedded fields and embedded pointers. embedded interfaces merge their method
sets, embedding `error` contributes `Error() string`, and interfaces work in
slices, maps, struct fields, parameters, results, and variadic tails. `x.(T)`,
`x.(I)`, and `switch v := x.(type)` handle concrete and interface clauses, and
assertions from `any` to `error` dispatch through the dynamic `Error()` method.
the design, scope matrix, and honest gaps are in `docs/go-to-cpp.md`.
m12a adds generic functions. a declaration like `func Map[T any, R any](...)`
is emitted as a C++ template, and each call passes the inferred or explicit type
arguments so C++ instantiates it for the concrete types. constraints cover
`any`, `comparable`, unions of basic types, and `~T` approximations; the checker
uses them to gate operators, conversions, comparisons, and map keys, and to
reject an argument that does not satisfy a bound. type parameters may nest in
slices, arrays, maps, pointers, function types, and channels, and variadic
generic functions, recursion through a generic call, generic helpers in imported
packages, and explicit `f[int](x)` instantiations all work.
m12b adds generic types and methods. a generic type declaration becomes a C++
template: a struct body is a struct template and any other body is an alias
template, so `Box[int]` is `Box<int64_t>` and `Vec[int]` is exactly the
underlying slice. instantiations are distinct types, nest in slices, maps,
pointers, channels, function types, and other instantiations, and work as
composite literals, zero values, globals, and recursive structs. methods on a
generic type become free function templates over the receiver's type
parameters. ordinary structs and generic declarations are emitted in one
dependency order, so either may hold the other by value, and generic types and
methods cross package boundaries. m12c closes the remaining generic gaps:
interface constraints (named, inline, and `error`), `~` terms over slices, maps,
and strings, per-instantiation `String`/`Error` and interface dispatch for
generic structs, recursive non-struct generic types through a nominal template
wrapper, conversions between generic containers and their underlying types,
`make`/`new` on an instantiation, and generic function values such as
`f := Max[int]`. field selection on a type parameter stays rejected, matching
Go. m13 adds standard library depth: `errors.Is`, `errors.As`, and
`errors.Unwrap` walk the `%w` chain and recognise an `os` errno sentinel;
`os.Open`, `Create`, `OpenFile`, `Read`, `Write`, `Seek`, `Stat`, `ReadDir`,
and the path, directory, and temporary-file helpers work over POSIX with Go's
error text; `os.FileMode` keeps Go's bit layout and prints as `-rw-r--r--`;
and `time.Time` covers `Now`, `Date`, formatting through the exported layouts,
arithmetic, rounding, and `Unix*`, while `time.Duration` gained its unit
accessors, `Round`, `Truncate`, `Abs`, `String`, and a Go-compatible
`ParseDuration`. m14 adds stream i/o, traversal, and the remaining `os` file
operations: `bufio.Reader`, `bufio.Scanner`, and `bufio.Writer` over an
`*os.File` with Go's 4096 byte buffer and 64 KiB token limit, `io.ReadAll`,
`io.Copy`, and `io.WriteString` over concrete files and buffers, `fmt.Fprint`,
`Fprintln`, and `Fprintf`, `filepath.WalkDir` and `filepath.Walk` with
`SkipDir`/`SkipAll`, and `os.Chmod`, `Chtimes`, `Truncate`, `Symlink`,
`Readlink`, and `Link`. error values now compare with `==` and `!=` by dynamic
identity, so `err == io.EOF` behaves like Go. m15 adds mutable standard
library containers: `strings.Builder`, `strings.Reader`, `strings.Replacer`,
`bytes.Buffer`, and `bytes.Reader` with Go's read/unread and seek semantics,
plus `strings.IndexAny`, `LastIndexAny`, `LastIndexFunc`, `TrimFunc`,
`ToValidUTF8`, `Clone`, and the `bytes` functions over the same byte helpers.
`io.ReadAll`, `io.Copy`, `io.WriteString`, and `fmt.Fprint*` now also accept
the new in-memory readers and writers. m16 adds `sync/atomic`: the package
functions for the integer and pointer sized scalars, the typed `Int32`,
`Int64`, `Uint32`, `Uint64`, `Uintptr`, and `Bool` values with `Add`,
`CompareAndSwap`, `Load`, `Store`, and `Swap`, and `atomic.Value` with its
first-store type rule. `log` adds the standard logger and `log.New` with the
usual `Print`, `Fatal`, and `Panic` families, flag constants, prefixes, and
concrete writer sinks. `io` gains `CopyN`, `ReadFull`, `ReadAtLeast`, the
`ErrUnexpectedEOF` and `ErrShortBuffer` sentinels, and `Discard`.
`container/list` adds the full list and element surface with stable element
addresses. `flag` adds the package level `String`, `Int`, `Int64`, `Bool`,
`Float64`, and `Duration` registrations with their `*Var` forms, plus `Parse`,
`Args`, `NArg`, `Arg`, `NFlag`, `Set`, `PrintDefaults`, and `Usage` with Go's
parse and exit behaviour. m16 also adds streaming hashes: `hash.Hash` as a
copyable value over a shared core, `md5.New`/`Sum`, `sha256.New`/`New224`/
`Sum256`/`Sum224`, `crc32.New`/`NewIEEE`/`MakeTable`/`Checksum`/`Update`, and
`crc64.New`/`MakeTable`/`Checksum`/`Update` with `Sum64`, `fnv.New32`/`New32a`/
`New64`/`New64a`/`New128`/`New128a`, `sha1.New`/`Sum`, the whole `sha512`
family (`New`/`New384`/`New512_224`/`New512_256` and the four one-shots), and
`adler32.New`/`Checksum`, plus the size and table constants, with digests that
match Go byte for byte.
`encoding/base64` now models the whole `Encoding` value: the four package
encodings, `NewEncoding`, `WithPadding`, and `Strict`, with `Encode`,
`EncodeToString`, `Decode`, `DecodeString`, `EncodedLen`, and `DecodedLen`,
matching Go's error byte positions and newline tolerance. `time.Parse` and
`time.ParseInLocation` implement Go's full layout scanner, matching both the
parsed instants and the error text. `encoding/csv` adds a streaming reader and
writer with Go's exact quoting, delimiter, comment, and field count rules, plus
the parse error sentinels. `bufio.NewReaderSize` and `NewWriterSize` honour
the requested buffer sizes, and `bufio.ReadWriter` forwards each method to the
matching half. `os.File` gains `ReadAt`, `WriteAt`, `Readdir`, and
`Readdirnames` over `pread`/`pwrite` and a persistent directory stream. the
`slices` and `cmp` packages are implemented as C++ templates over `Slice<T>`,
covering sorting, searching, equality, comparison, and the in-place edit
helpers with Go's zeroing and panic texts. m17 rounds out the generic
containers with `maps` (`Clone`, `Copy`, `Equal`, `EqualFunc`, `Keys`,
`Values`, and `DeleteFunc`) and the byte level packages: `encoding/hex` gains
`Encode`, `Decode`, and `Dump`, and `encoding/binary` gains the varint family
with Go's truncation and overflow reporting. `os.File.ReadDir` joins `Readdir`
on the shared directory stream. m18 expands `math` to the full numeric
constant set and the common function families (rounding, roots, exponents,
logarithms, trigonometry, hyperbolics, special values, decomposition, and bit
access), and implements every exported `math/bits` helper across the 8, 16, 32,
and 64 bit widths, including carry aware add/subtract, full width multiply and
divide, rotations, reversals, and population counts. m19 implements
`sort.Interface` and `container/heap` as real dynamic interfaces: `sort.Sort`,
`sort.Stable`, `sort.IsSorted`, and `sort.Reverse` drive `Len`, `Less`, and
`Swap`, and `heap.Init`, `Push`, `Pop`, `Fix`, and `Remove` drive the full
`heap.Interface` set. defined non-struct types now carry their own dynamic tag,
so `ByAge` and `ByName` over the same `[]Person` dispatch to different methods,
and a generic function forwards its concrete argument's tag so a type
parameter boxes with its Go identity. m20 implements `encoding/json`:
`Marshal`, `MarshalIndent`, `Unmarshal`, and `Valid` encode and decode
structs, maps, slices, arrays, pointers, `any`, and `[]byte`, driven by a
descriptor the compiler emits for each struct. Struct tags supply names,
`omitempty`, `-`, and `,string`; embedded structs flatten with Go's depth and
conflict rules; field matching is case-insensitive; and the parser reproduces
Go's scanner diagnostics character for character. Decoding saves the first
type error and keeps populating later fields, so the error text names the
innermost struct and the full field path exactly as Go reports it. m21 adds
`os/exec`: `Command`, `LookPath`, `Run`, `Start`, `Wait`, `Output`, and
`CombinedOutput` fork and exec a child without a shell, with Go's state machine
(`exec: not started`, `exec: already started`, `exec: Wait was already called`),
`Cmd.Dir`/`Cmd.Env`/`Cmd.Args`/`Cmd.Path` as writable fields, and streams
dispatched by concrete type over files, bufio, strings, and bytes values.
`Output` attaches captured standard error to the `*exec.ExitError` that
`errors.As` recovers, so `ExitCode` and `Stderr` match Go, including
`signal: terminated` and code `-1` for a killed child. m22 adds `crypto/hmac`
over every streaming hash core with constant-time `Equal`, `crypto/rand.Read`
from `/dev/urandom`, and the rest of `path/filepath`: `Match` with Go's glob
grammar and `syntax error in pattern`, `Glob` with sorted matches and ignored
I/O errors, `Rel` with its `..` walk, `EvalSymlinks` with the 255-link cap and
per-component `lstat` errors, plus `IsAbs`, `VolumeName`, `ToSlash`,
`FromSlash`, and `HasPrefix`. m23 adds `compress/flate`, `compress/zlib`, and
`compress/gzip`: a full RFC 1951 inflater for stored, fixed, and dynamic
Huffman blocks, header and checksum validation for zlib and gzip, concatenated
gzip members with `Multistream`, and writers that emit stored deflate blocks
readable by Go. m24 adds the remaining `strconv` text helpers: `FormatFloat`
for `f`, `e`, `E`, `g`, and `G` at both bit sizes, the `Append*` family,
`QuoteToASCII`/`QuoteRuneToASCII`, and `Unquote`, `QuotedPrefix`,
`CanBackquote`, `IsPrint`, and `IsGraphic`. `fmt`'s `%q` now shares the same
printable table, so non-printable Unicode is escaped instead of written raw.
m25 adds `encoding/binary`: `Size`, `Read`, and `Write` over scalars, arrays,
structs, and slices with a static type descriptor that separates Go's packed
size from the C++ object size, so structs with alignment padding round-trip
correctly; the `BigEndian`, `LittleEndian`, and `NativeEndian` byte orders with
their `Uint*`, `PutUint*`, `AppendUint*`, and `String` methods; and the varint
helpers. `int`, `uint`, and `uintptr` are rejected exactly as Go rejects them.
m26 adds `crypto/aes` and `crypto/cipher`: a FIPS-197 key schedule for
128/192/256-bit keys, single-block `Encrypt`/`Decrypt`, CBC block mode,
CTR/OFB/CFB streams that keep their position across calls, and GCM with
standard or custom nonce and tag sizes, including `Seal`, `Open`, and Go's
authentication-failure text. The four cipher interfaces are concrete handles,
so a zero value compares equal to `nil` and panics on use just like the nil
interface. m27 adds the full `unicode/utf8` and `unicode/utf16` APIs over a
table-driven decoder copied from the Go source, so `Valid`, `DecodeRune`,
`DecodeLastRune`, `FullRune`, `RuneLen`, `EncodeRune`, and `AppendRune` accept
and reject exactly the same byte sequences, including the shortest-form and
surrogate rules; it also completes `path` with `Split`, `IsAbs`, `Match`, and
`ErrBadPattern`, and fixes `filepath.Dir`/`Ext` to match Go for trailing
separators. the design, scope matrix, and honest gaps are in
`docs/go-to-cpp.md`. m28 replaces the placeholder generator with a direct port
of `math/rand`: the 607-word lagged Fibonacci source and its cooked table,
`Int63`/`Uint64`/`Intn`/`Perm`/`Shuffle`/`Read`, the ziggurat
`NormFloat64`/`ExpFloat64`, and `Zipf`, all bit-identical to Go for a given
seed. m29 adds exact `encoding/base32` (custom alphabets, padding variants,
`AppendEncode`/`AppendDecode`, corruption positions) and the one-shot
`encoding/ascii85` encode/decode pair. m30 ports `net/url` directly: the
escaping classes and unescape errors, the `Parse`/`ParseRequestURI` state
machine, the eleven `url.URL` fields with `String`/`Redacted`/`RequestURI`/
`ResolveReference`/`JoinPath`, and `url.Values` as a real map with
`Get`/`Set`/`Add`/`Del`/`Has`/`Encode` and `ParseQuery`. m31 ports
`math/rand/v2`: PCG-DXSM and ChaCha8 sources, the full `*rand.Rand` method
set with Go's Lemire bounded generation, the ziggurat `NormFloat64` and
`ExpFloat64` samplers, `Perm`/`Shuffle`, and `Zipf`, all bit-identical to Go
for a given source seed. m32 completes the `sync` package with `sync.Map`
(all eleven methods, snapshot `Range`), `sync.Pool` (free list plus the
shared `New` constructor field), and `sync.Cond` (`NewCond` over
`*sync.Mutex` or `*sync.RWMutex` with `Wait`/`Signal`/`Broadcast`). m33 adds
the `io` composition adapters: `MultiWriter`, `TeeReader`, `LimitReader`,
`MultiReader`, and `NopCloser`, which compose freely with each other and with
the existing `io` and `fmt` helpers. m34 adds streaming base64:
`NewEncoder`/`NewDecoder` handles with padded and raw encodings, chunked
writes, sticky decode errors, and composition with the `io` helpers. m35
extends the same streaming pattern to base32 (standard, hex, and no-padding)
and ascii85, including the zero shortcut and sticky decode errors. m36 adds
`errors.Join` and multiple `%w` operands with `errors.Is`/`As` traversal and
Go's `Unwrap() []error` behaviour. m37 adds the genuine `cipher.StreamReader`
and `cipher.StreamWriter` literal API, composing CTR, OFB and CFB streams with
the io and fmt helpers. m38 adds `context` and the timer family:
`Background`, `TODO`, cancellation trees with causes, deadlines and values,
`Cause`, `AfterFunc`, `time.After`, `time.Tick`, `Timer`, `Ticker`, their
`Stop`/`Reset` methods, and bare receive statements. m39 adds `os/signal`
(`Notify`, `Stop`, `Ignore`, `Reset`, `Ignored`, `NotifyContext`),
`os.Interrupt`, the catchable `syscall.SIG*` constants, `os.Getpid`, and
`syscall.Kill` on top of an async-signal-safe self-pipe dispatcher, followed by
a repository-wide security hardening pass.

differential tests compare stdout and exit status against the go toolchain:

```sh
./build/virex tests/gocpp/run.vx     # single file cases
./build/virex tests/gocpp/pkg.vx     # multi file and multi package modules
./build/virex tests/gocpp/check.vx   # rejected programs
```

## module format

`.vxc` and `.vxbc` are the same container. version 6 layout, all integers little
endian:

```
magic "vxc0" | version u8
code_len u32 | code bytes
global_count u32 | function_count u32
per function:
    name_len u32 | name bytes
    arity u16 | locals u16 | slots u16
    entry u32 | end u32 | max_stack u32
file_count u32 | [file_len u32 | bytes]...
line_count u32 | per line: offset u32 | line u32 | file u32
member_count u32 | [member_len u32 | bytes]...
struct_count u32 | per struct:
    name_len u32 | name bytes
    field_count u32 | [field_len u32 | bytes]...
    type_count u32 | [type_len u32 | descriptor bytes]...
    method_count u32 | [member_id u16 | function_id u16]...
string_count u32 | [string_len u32 | bytes]...
name_len u32 | name bytes
```

versions 1 through 5 are still readable. version 1 files carry only code,
strings, and the module name, and load with an empty function table and zero
globals. version 2 added the function table and global count; version 3 adds the
source line table used by the debugger; version 4 adds record types, member
names, and the per-type method index; version 5 puts a file name next to every
line; version 6 adds one type descriptor per record field, in field order. an
empty descriptor means the field was declared without a type and accepts any
value. the in-memory `encode_vxc`/`decode_vxc` helpers are used by tests and can
be embedded directly.

file names in a linked program are relative to the directory of the entry file
(`util.vx`, `sub/x.vx`), never absolute. that is what keeps a multi-module tree
hash-stable when it is checked out somewhere else.

`module/linker.cpp` combines modules by appending code, rebasing function and
string offsets, and checking for duplicate module names.

## layout

```
src/
  common/       tagged values, errors, arena, hashmap, bitset, checksum,
                ring buffer, small vector, timer, json writer
  bytecode/     opcode table, assembler, disassembler, verifier, cfg,
                peephole optimizer, opcode stats
  interpreter/  vm loop, profiler, jit state layout, exceptions/handler
                stack and frame unwinding
  jit/          x86-64 emitter, hot block compiler, length disassembler,
                machine code buffer, register allocator
  gc/objects/   object header, kinds, and payload accessors
  gc/heap/      mark-sweep heap, list storage, map storage
  collections/  map key hashing and the open addressing map index
  memory/       mmap shim, first-fit block allocator, executable pages
  stdlib/       core values, strings, printing, string table,
                containers/list, containers/map, native/ (files, process,
                time, text, and native/path, native/json, native/net,
                native/http, native/process, native/encoding,
                native/tar, native/compress)
  lang/         .vx lexer, parser, bytecode compiler, module loader
  module/       vxc container, encoder bridge, linker, manifest
  diagnostics/  call trace and stack rendering
  debugger/     bytecode debugger, breakpoints, watchpoints, hexdump,
                repl helpers, trace walker
  lsp/          json-rpc transport, file uris, utf-16 documents, symbol scan,
                diagnostics, completion, hover, definition, references,
                document symbols, workspace symbols, server dispatch
  concurrency/  spinlock, channel, thread pool, scheduler
  vm/           value formatting facade
  main.cpp      cli
compiler/       go to c++17 compiler written in virex, plus the header-only
                runtime that emitted code includes
tests/          unit and differential tests, grouped under tests/lang,
                tests/bytecode, tests/stdlib, tests/memory, tests/gocpp,
                and friends
examples/       .vx and .vxasm programs
```

## values

values are 64-bit words.

- integers are tagged even: `value = (int64_t)n << 1`
- `null` is `1`
- object references are `pointer | 1`

that leaves 63-bit signed integers and a cheap `is_int` check. strings, lists,
maps, reals, records, closures, and cells are heap objects; every object starts
with a header containing a link, length, kind, mark bit, and a record type id. a
real stores one inline double after that header. records keep their fields in a
separate `value*` buffer so the object address stays fixed. closures keep their
captured cells in their items buffer, the function id in the type id, and a bit
in `pad` that says whether the function expects a hidden closure argument. a cell
is one header plus one `value*` word, so closing over a local costs one small
allocation per boxed slot and every closure over that slot shares it.

strings compare by contents with `==`, `!=`, and the ordering operators. lists
compare by identity. numbers compare by value across int and real.
`int("...")` accepts an optional sign and checks the 63-bit range before
tagging.

## assembly

a program is a list of functions. the first function is the entry point and must
take no arguments.

```asm
.globals 1
.name "demo"

.function main 0 2
    push 5
    store_local 0
    push 0
    store_local 1

loop:
    load_local 1
    load_local 0
    lt
    jz done
    load_local 1
    push 1
    add
    store_local 1
    jmp loop

done:
    load_local 1
    ret
```

directives:

| directive | meaning |
| --- | --- |
| `.name "text"` | program name used by the disassembler |
| `.globals n` | number of global slots, default zero |
| `.file "path"` | source file that later `.line` directives belong to |
| `.function name arity locals` | start a function; `arity + locals` stack slots |
| `.end` | optional explicit end of the current function |
| `.line n` | source line for later instructions |
| `.struct "name" n "field"...` | record type with n fields in declaration order |
| `.fieldtype "name" i "descriptor"` | type checked on field i of that record |
| `.member "name"` | intern a member name before structs or methods use it |
| `.method "type" "name" fn` | attach function fn as method name on type |

labels end with `:` and resolve to bytecode offsets. comments start with `;` or
`#`. strings support `\n`, `\r`, `\t`, `\0`, `\\`, `\"`, and `\xNN` escapes.

`--emit-asm` writes the plain form back as assembly. branch targets become
labels, symbol operands stay quoted, source location changes become `.file` and
`.line` directives, and non-finite reals are written with `push_real_bits`, so
the file can be assembled and run again.

## canonical artifacts

an emitted `.vxc` is a canonical image: the same program encodes to the same
bytes twice, and from any working directory. `--hash` reports exactly the bytes
`--emit` would write, so the digest names the artifact rather than the build
that produced it.

```sh
./build/virex examples/lists.vx --hash
# sha256:412395a312866cf6cafce8566d93623cf3f02bfa74aed82feb7dc5975801cdeb  examples/lists.vx

./build/virex examples/lists.vx --emit /tmp/lists.vxc
sha256sum /tmp/lists.vxc   # same digest, no checkout path involved
```

the program name stored in the image is a basename for the same reason: a
directory is not part of the program. the annotated `--disasm` dump still
prints the full path, because there it is context for a human, not content
that gets hashed.

## comparing programs

`--diff` takes two inputs in any form the runner accepts, compiles them the
same way, and compares them instruction by instruction. functions match by
name, line markers are part of the comparison, and branch targets become
per-function labels so a block that merely moved does not light up every jump.

```sh
./build/virex --diff old.vxc new.vxc
# --- old.vxc
# +++ new.vxc
#   code: 147 -> 157 bytes
#   functions: 3
#
# ~ m0__fib
#     ...
#     jz L0
#     load_local 0
#   + push 1
#   + add
#     ret
```

the exit status is `0` when the programs match and `1` when they differ,
which is the part that matters in a script. counts in the header still move
when only metadata or the line table changed, so "no instruction diff" and
"no difference" stay distinct claims.

## bounded execution

`--fuel n` gives a program `n` bytecode instructions and stops it when they are
gone. one opcode costs one unit, and a bounded run always stays interpreted:
native blocks would spend instructions the budget cannot see.

```sh
./build/virex --fuel 500 examples/fib.vx
# 0
# 1
# 1
# 2
# 3
# 5
# vm error at 59: fuel exhausted after 500 instructions
#   at fib.vx:7 (fib)
#   at fib.vx:13 (main)
```

`0` means unlimited, which is the default. `--stats` prints the used budget.
the bound covers bytecode, not native work: a single `sort` call still runs to
completion inside the native function, so this is a loop and recursion budget,
not a wall clock timer. the same goes for a blocking `net_read`, which can wait
past the budget until data arrives or `net_set_timeout` fires.

## patching a program

`--patch file` assembles another program's worth of functions and drops them
into the target before it runs. a function with a name the target already has
replaces it, a new name is appended, and neither the target's code nor its
tables move. the replacement keeps the old function's index, so calls already
encoded elsewhere find the new body without a fixup pass.

```sh
printf '.function m0__fib 1 0\n    load_local 0\n    ret\n' > flat.vxasm
./build/virex --patch flat.vxasm examples/fib.vx
# 0
# 1
# 2
# 3
# 4
# 5
# 6
# 7
# 8
# 9
# 10
```

the patch syntax is the assembler's, minus the parts that describe a whole
program. a patch may use `.globals`, `.file`, `.struct`, `.method`, `.function`
and labels; it can grow the global table and add members, but it cannot shrink a
table, redefine a struct, or rebind a method that already has a body. those are
build steps, not patches. `.file "util.vx"` names an existing table entry or
appends a new one, so patched lines keep pointing at the file they came from.

the old body stays in the image as unreachable bytes. that is the price of
keeping every offset in the target meaningful, and `--analyze` counts the dead
bytes instead of hiding them. `--patch` composes with `--emit`, `--hash`,
`--fuel`, `--stats` and `--analyze`, which makes the full round possible: patch
a program, freeze it into a canonical `.vxc`, hash it, and distribute that.

patches name functions exactly as the target stores them. `.vxasm` targets use
plain names, while compiled `.vx` programs carry module prefixes (`m0__fib`),
so `--emit-asm` is the place to look before writing a patch. `--patch` cannot
be combined with `--diff`; compare the emitted module against the original
instead.

## checking artifacts

`--hash` writes a digest; `--verify` takes a list of them back. the format is
two columns, so the output of one feeds the input of the other:

```sh
./build/virex --hash examples/fib.vx > sums.txt
./build/virex --verify sums.txt
# ok: 1 file
```

the list accepts blank lines and `#` comments, and `-` reads stdin. each path
goes through the same load, verify, and encode path as `--hash`, so a `.vx`
source and its emitted `.vxc` produce the same line. every disagreement is
reported and the exit status is non-zero if any line failed.

`tests/golden.txt` freezes the digest of every shipped example, and the `golden`
test compiles each one and compares. regenerating that file is a deliberate
act: when a compiler change moves a byte, the test fails first and someone has
to read the diff before the new number is accepted.

the `ci` workflow builds three ways and runs the full suite in each: release,
release with `-Werror`, and debug with `address,undefined`. the release job then
runs `--verify tests/golden.txt`, which is the same command a user would run on
a downloaded artifact.

## instruction set

stack effects are written as `before -> after`.

| instruction | effect | encoding |
| --- | --- | --- |
| `nop` | 0 -> 0 | 1 |
| `push imm` | 0 -> 1 | 9 |
| `push_real imm` | 0 -> 1 | 9 |
| `push_real_bits bits` | 0 -> 1 | 9 |
| `push_null` | 0 -> 1 | 1 |
| `push_string "s"` | 0 -> 1 | 5 + len |
| `pop` | 1 -> 0 | 1 |
| `dup` | 1 -> 2 | 1 |
| `swap` | 2 -> 2 | 1 |
| `load_local slot` | 0 -> 1 | 3 |
| `store_local slot` | 1 -> 0 | 3 |
| `load_global slot` | 0 -> 1 | 3 |
| `store_global slot` | 1 -> 0 | 3 |
| `add`, `sub`, `mul`, `div`, `mod` | 2 -> 1 | 1 |
| `neg` | 1 -> 1 | 1 |
| `band`, `bor`, `bxor`, `shl`, `shr` | 2 -> 1 | 1 |
| `eq`, `ne`, `lt`, `le`, `gt`, `ge` | 2 -> 1 | 1 |
| `lnot` | 1 -> 1 | 1 |
| `jmp label` | 0 -> 0 | 5 |
| `jz label`, `jnz label` | 1 -> 0 | 5 |
| `call fn argc` | argc -> 1 | 5 |
| `ret` | 1 -> 0 | 1 |
| `new_list n` | n -> 1 | 5 |
| `load_index` | 2 -> 1 | 1 |
| `store_index` | 3 -> 0 | 1 |
| `len` | 1 -> 1 | 1 |
| `print` | 1 -> 0 | 1 |
| `gc` | 0 -> 0 | 1 |
| `str_concat` | 2 -> 1 | 1 |
| `str_slice` | 3 -> 1 | 1 |
| `str_find` | 2 -> 1 | 1 |
| `to_string` | 1 -> 1 | 1 |
| `to_int` | 1 -> 1 | 1 |
| `to_real` | 1 -> 1 | 1 |
| `sqrt`, `abs`, `floor`, `ceil`, `round` | 1 -> 1 | 1 |
| `pow`, `min`, `max` | 2 -> 1 | 1 |
| `list_push` | 2 -> 1 | 1 |
| `list_pop` | 1 -> 1 | 1 |
| `list_insert` | 3 -> 1 | 1 |
| `list_remove` | 2 -> 1 | 1 |
| `new_struct type n` | n -> 1 | 5 |
| `load_field member` | 1 -> 1 | 3 |
| `store_field member` | 2 -> 0 | 3 |
| `call_method name argc` | argc+1 -> 1 | 5 |
| `call_member name argc` | argc+1 -> 1 | 5 |
| `call_native name argc` | argc -> 1 | 5 |
| `make_closure "fn" n` | n -> 1 | 5 |
| `make_function "fn"` | 0 -> 1 | 3 |
| `load_capture slot` | 1 -> 1 | 3 |
| `store_capture slot` | 2 -> 0 | 3 |
| `call_value argc` | argc+1 -> 1 | 3 |
| `new_cell` | 1 -> 1 | 1 |
| `load_cell` | 1 -> 1 | 1 |
| `store_cell` | 2 -> 0 | 1 |
| `iter_keys` | 1 -> 1 | 1 |
| `iter_pairs` | 1 -> 1 | 1 |
| `contains` | 2 -> 1 | 1 |
| `assert` | 1 -> 1 | 1 |
| `throw` | 1 -> 0 | 1 |
| `try_begin label` | 0 -> 0 | 5 |
| `try_end` | 0 -> 0 | 1 |
| `halt` | 0 -> 0 | 1 |

`new_list n` consumes `n` values and pushes a list. `load_index` expects a
container and an index. `store_index` expects a container, an index, and a value.
`call` leaves the return value in place of the arguments. `list_push` keeps the
list on the stack so calls can chain; `list_insert` likewise drops the value and
the index but leaves the list. `str_slice` also accepts a list and copies the
selected run into a new list; its name is kept for bytecode compatibility.

`push_real` stores the raw IEEE-754 bits as its immediate. `push_real_bits`
takes those bits directly as a hex or decimal integer, which is how the
disassembler preserves nan, infinity, and sign bits. `add`, `sub`, `mul`,
`div`, `mod`, and `neg` promote to double when either operand is a real.
`to_real` converts any int or numeric string, and the math instructions mirror
the builtins of the same name.

`try_begin` pushes a handler that jumps to its label with the exception on the
stack; `try_end` removes it on the normal path. `throw` consumes a value and
unwinds to the newest live handler, or raises an uncaught error.

`make_closure` consumes the top `n` values and pushes a closure over them.
`make_function` pushes a closure over a named function with no environment.
`call_value` expects the callee below its arguments and leaves the result in the
callee's slot. `call_member` is a dotted call: it dispatches to a method when the
record type has one, and otherwise calls the function held in the field.

`new_cell` wraps the top value in a heap cell, `load_cell` replaces a cell with
its contents, and `store_cell` writes a value into the cell below it. a function
with a function literal emits `new_cell` for its parameters and user locals;
`make_closure` then receives cell pointers, not values.

`iter_keys` leaves lists and strings alone and replaces a map with a list of its
keys. `iter_pairs` builds an interleaved list of pairs: key then value for maps,
index then element for lists and strings. a two name `for` walks that list two
entries per step. `contains` pops a needle and a container and pushes a bool:
lists compare elements, maps test keys, and strings search a substring or, for an
int needle, a single byte. the new instructions were appended to the opcode enum,
so older `.vxc` files keep their numeric values.

bytecode is verified before execution. the verifier decodes every instruction,
checks function bounds, branch targets, local and global indices, call arity, and
that every reachable path reaches a consistent stack height.

`bytecode/cfg.cpp` builds basic blocks, predecessors, successors, and reachability
for tools. it adds a fallthrough edge for calls and a call edge into the callee
entry when it is given the full program, so `--analyze` can follow cross function
control flow. `bytecode/optimizer.cpp` reports peephole candidates and dead bytes
without rewriting the code. `bytecode/stats.cpp` builds an opcode histogram.

## interpreter

the vm is a straightforward switch loop over decoded instructions. operands live
in a fixed-size value stack; frames point into that stack, so arguments and locals
are ordinary stack slots.

a profiler marks basic block leaders at function entries, branch targets, try
handlers, and instructions after branches, calls, returns, throws, and halts.
each block counts hits. once a block crosses the hot threshold the jit tries to
compile it. if compilation fails, or the block contains an unsupported
instruction, the interpreter keeps running that block.

the vm keeps a parallel `handler_stack` for `try` blocks. entries record the
catch target, owning frame, and operand stack height. returning from a frame
drops every handler it owned, and `throw` rewinds to the newest handler that is
still live. see [exceptions](#exceptions).

## jit

<!-- these bytes are written by hand; when a prefix is wrong there is no library to blame -->
`src/jit/x64_emitter.*` is a small hand-written x86-64 encoder. it emits rex
prefixes, modrm/sib bytes, immediates, branches, and the handful of instructions
the compiler needs. `src/jit/jit.cpp` turns one verified basic block into machine
code.

calling convention and register use inside generated code:

- `r12` points to the next free operand stack slot
- `r13` points to the current frame base
- `r14` points to the `jit_state`
- `r15d` holds the next bytecode pc
- `r10` points at the globals array
- `r11` holds the integer tag mask
- `r12` through `r15` are saved and restored around generated code
- the epilogue writes the vm stack pointer back into `jit_state` and returns the
  next pc in `eax`

the jit compiles push, pop, dup, swap, locals, globals, add, sub, mul, neg,
bitwise `band`/`bor`/`bxor`, shifts, div, mod, integer comparisons, logical not,
`assert`, and conditional/unconditional branches. it uses tagged arithmetic
directly where possible; multiplication and division shift the tag off, operate
on the payload, and shift the result back.

typed operations guard their operands. if either input is not a tagged integer,
generated code returns to the interpreter at that exact instruction with the
operand stack unchanged, so the interpreter can raise the right type error or run
the general path. div and mod also bail before `idiv` on a zero divisor and on
the `-2^62 / -1` overflow case, because that quotient does not fit the tagged
range and would trap the cpu. division keeps its operands on the vm stack until
every check passes, so a bail never leaves the stack half consumed.

blocks that allocate, index strings or lists, print, run `gc`, or use the
dynamic string/list opcodes stop at that instruction. the arithmetic before it
is still compiled, and the interpreter executes just the unsupported
instruction before carrying on.

a direct `call` and a `ret` sit at the end of a block, so the native code cannot
finish the job alone. those blocks record the callee index, argument count,
return pc, or the fact that a value is ready to return in `jit_state`, then exit
to the vm loop, which creates or destroys the frame. argument slots and the
frame base stay exactly where the interpreter expects them, so a hot recursive
function can execute its arithmetic, call, and return blocks as machine code
while the interpreter still owns the frame stack.

hot blocks made only of supported operations run entirely as machine code.

executable pages come from `mmap` as read-write. the compiler writes the bytes,
flushes the instruction cache, then `mprotect`s the page to read-execute, so a
page is never writable and executable at the same time.

`src/jit/disasm_x64.cpp` is a tiny length disassembler for the encodings the jit
emits. `src/jit/machine_code_buffer.cpp` and `src/jit/regalloc.cpp` are helpers
used by the tooling and tests.

## memory and gc

`memory/block_allocator.cpp` is a first-fit free-list allocator over one `mmap`
region. blocks carry their own size and free flag, payloads are 16-byte aligned,
large blocks are split, and adjacent free blocks coalesce on release. it rejects
double frees and frees outside the heap. the arena reserves virtual address
space up front and commits pages on demand, so it can grow up to `--heap-max`
without moving a live block.

`memory/exec_mem.cpp` handles page rounding and the W^X transition.
`memory/sys_mem.c` isolates the posix calls.

the heap is a precise, non-moving mark-sweep collector. roots are the live part of
the vm operand stack plus all global slots. the marker walks lists, maps, and
record fields transitively and uses an explicit gray stack, so recursive object
graphs do not use the C++ call stack. sweep unlinks dead objects from an
intrusive list and returns their blocks
to the allocator. `heap::validate()` walks the object list and the allocator to
check alignment, ownership, and capacity invariants; the tests call it after
stress runs.

collection is triggered by a live-byte threshold. after a collection the
threshold is raised to twice the surviving bytes, with a floor from `--gc`.
allocation also retries once after a collection if the heap is exhausted.
`--gc-stress` forces a collection on every allocation, which is slow but catches
missing roots.

lists own a separate growable `value*` buffer. the object header stays at a stable
address while the buffer may move, which keeps list identity stable for the gc.

maps keep insertion ordered key/value pairs in the same growable buffer and add a
separate open-addressing index of pair numbers. the index stores numbers, never
pointers, so growing the pair buffer cannot invalidate it. integer keys and object
identity use a mixed word hash, strings use fnv-1a over their bytes, and duplicate
string contents compare equal. the table grows at a 0.7 load factor and deletion
leaves a tombstone that the next insert can reuse; a rehash rebuilds the table
from the pair buffer. the index allocation is owned by the heap, counted in
`live_bytes()`, and freed with the object, so `heap::validate()` can check every
slot and every pair.

## supporting modules

- `common/arena.*`: bump allocator with power-of-two alignment, separate from gc
- `common/hashmap.h`: open-addressed map with safe erase
- `collections/hash/value_hash.*`: content hashes and key equality for maps
- `collections/map/map_index.*`: open-addressing index with tombstones
- `common/checksum.*`: fnv1a and a thread-safe crc32 table
- `common/ringbuffer.h`, `common/small_vector.h`, `common/bitset.h`
- `common/json_writer.*`: small json emitter and parser for tooling output
- `lsp/*`: language server transport, document index, analysis, and handlers
- `diagnostics/stacktrace.*`: manual call trace frames
- `debugger/hexdump.*`: xxd style dump; `breakpoints.h`, `watchpoints.h`,
  `repl_commands.*`, `trace_walker.*`
- `concurrency/spinlock.h`, `channel.h`, `threadpool.*`, `scheduler.*`
- `module/manifest.*`: module metadata; `module/linker.*`: module linking
- `vm/value_formatter.*`: formatting facade used by tools

## examples

| file | what it shows |
| --- | --- |
| `examples/fib.vx` | recursion in the high level language |
| `examples/lists.vx` | list push, insert, remove, pop, indexing |
| `examples/collections.vx` | concat, extend, unique, flatten, zip, sum, deep equality |
| `examples/strings.vx` | concat, find, slice, str, int |
| `examples/globals.vx` | global initialisation order and mutation |
| `examples/loops.vx` | while, break, continue, labels, compound assignment |
| `examples/sort.vx` | nested for loops and indexed assignment |
| `examples/maps.vx` | maps, keys, values, lookup, deletion |
| `examples/exceptions.vx` | throw, try/catch, unwinding, loop cleanup |
| `examples/tasks.vx` | cooperative tasks, channels, cancellation, error transfer, stats |
| `examples/errors.vx` | structured runtime errors, native origin, errno, trace, rethrow |
| `examples/tour.vx` | maps, strings, for-in, do while, ternary |
| `examples/numbers.vx` | reals, promotion, math builtins, map key canonicalization |
| `examples/records.vx` | record types, constructors, methods, chaining, nesting |
| `examples/functions.vx` | closures, higher order calls, currying, local mutual recursion |
| `examples/iteration.vx` | destructuring, indexed for-in, map pairs, loop cells |
| `examples/match.vx` | match arms, multiple labels, default, break/continue |
| `examples/membership.vx` | in over lists, strings, map keys, and loop conditions |
| `examples/ranges.vx` | integer ranges, list copies, and string slices |
| `examples/files.vx` | native file io, directories, split/join, sort, remove |
| `examples/paths.vx` | join, basename, dirname, extension, stem, normalize |
| `examples/schedule.vx` | calendar fields, iso time, glob matching and filtering |
| `examples/palette.vx` | seeded random colours, hsl conversion, contrast, version sorting |
| `examples/wire.vx` | binary frames, duration conversion, uuid parsing |
| `examples/config.vx` | toml parsing, dotted and indexed paths, fallbacks |
| `examples/dump.vx` | building a map, writing toml, and parsing it back |
| `examples/markup.vx` | parsing xml, finding nodes, and writing markup |
| `examples/archive.vx` | building a tar archive, listing it and unpacking it |
| `examples/squeeze.vx` | deflate, zlib and gzip sizes, round trips and headers |
| `examples/atlas.vx` | haversine distance, bearing, geohash cells and neighbors |
| `examples/convert.vx` | length, speed, temperature, volume and data conversions |
| `examples/checks.vx` | accepting and rejecting addresses, identifiers and utf-8 |
| `examples/linalg.vx` | matrix products, determinants, inverses and a solved system |
| `examples/stats.vx` | summaries, quartiles, fits, histograms and ranks |
| `examples/json.vx` | decode, maps, records, encode, roundtrips |
| `examples/net.vx` | name resolution, udp bind, local address, timeouts |
| `examples/encoding.vx` | base64, hex, and url codecs over raw bytes |
| `examples/toolkit.vx` | crypto, bits, math, text, csv, and ini in one pass |
| `examples/modules/main.vx` | importing `util.vx`, exported functions, private globals |
| `examples/hot_loop.vxasm` | hot loop compiled by the jit |
| `examples/fib.vxasm` | recursion and calls in raw assembly |
| `examples/gc_list.vxasm` | list churn, explicit `gc`, nested objects |

the `.vx` examples produce identical output with and without `--no-jit`. use
`--stats` to compare interpreted operation counts and jit block counts, and
`--gc-stress` to run the same program under constant collection.

## tests

```sh
./build/virex_tests
ctest --test-dir build --output-on-failure
```

the test binary covers tagged values, allocator splitting/coalescing and error
paths, assembly/disassembly/verification, the cfg builder including call edges,
interpreter arithmetic and control flow, recursion, globals, strings, lists, gc
roots and reclamation, gc stress and heap validation, jit vs interpreter
equivalence, the high level compiler including for loops, lexical scoping, and
indexed assignment, the vxc container including version 1 compatibility, the
stdlib semantics, module linking, import resolution, cycles, private globals,
diamond dependencies, and dependency first global initialisation, map hashing,
index probing, tombstones, large map churn, diagnostics, direct execution of a
hand-written machine-code page, and exception handlers at the stack, bytecode,
and language level including cross-frame unwinding and loop cleanup. numeric
coverage includes real arithmetic and promotion, cross type comparison and
hashing, math builtins, real map keys, truthiness, and jit fallback for real
blocks. record coverage adds constructors, field reads and compound writes,
nested field paths, method dispatch, method chaining, records inside collections,
gc stress over linked records, formatting, constructor arity and duplicate field
checks, missing methods, and a vxc roundtrip that keeps types and member tables.
the function suite covers captured values returned from dead frames, shared
capture cells, independent counters, mutation through several frames, captured
parameters and catch variables, per iteration loop closures, shared captured
objects, function valued fields, method preference over fields, formatting, gc
stress, argument errors, and a vxc roundtrip. local named functions are covered
for recursion, forward references, mutual recursion, captured parameters, shared
cells, per pass loop cells, duplicate names, and gc stress. the iteration suite
adds list, string, and record destructuring, captured
destructured names, destructuring assignment and swaps, indexed list, string, and
map loops, fresh per pass pair cells, gc stress, and bad destructuring. labelled
loops cover named break and continue from nested loops, while and do while
targets, unlabelled fallback, per pass cells, and unknown label errors. the match
suite adds ordered int and string cases, multiple labels, default, no match,
nesting, one shot subject evaluation, empty arms, and loop control inside arms.
the membership suite covers list hits and misses, string content and byte
needles, map keys, numeric equality, null, precedence with logical operators,
loop and closure use, gc stress, printing, and non container errors. the
collection suite covers one, two, and three argument ranges, positive and
negative steps, empty and large bounds, oversized range rejection, range as a
first class value, list slice copies, string slices, concat, extend, unique,
flatten, zip, sum, deep equality over nested lists, records, maps, and cycles,
nesting limits, gc stress, and argument errors. the native suite exercises file io, directory listing, split/join/sort/reverse,
`index_of`, environment variables, program arguments, clocks, `exit`, `format`
placeholders and escapes, math natives, and error paths. the path suite covers
joining, basename, dirname, extension, stem, normalization, cwd, mkdir, rename,
and directory removal. the json suite covers scalars, escapes and unicode,
arrays, objects, records, decode/encode roundtrips, malformed input, surrogate
errors, depth limits, cycles, non string keys, gc stress, and argument errors.
the crypto suite checks standard sha and hmac vectors, crc32, random lengths,
uuid shape, and argument errors. bits covers 62 bit words, rotations, byte swaps,
single bit access, and pack/unpack round trips. math covers common factors,
factorials, primes, statistics, interpolation, angle conversions, and empty list
rejection. fs builds a temp tree, copies it, reports links, and cleans it up. sys
checks identity, the environment map, memory and load numbers, and which
lookups. text and encoding cover trimming, padding, utf8 validation and code
point round trips, base32, base64url, and hexdump output. data covers csv
quoting and multi character fields, ini merging and fallbacks, and both
builders. the extra net suite covers lifecycle options, tcp knobs, unix domain
sockets, interfaces, and service names. the http extra suite parses and rebuilds
urls, queries, requests, and responses, then runs a real accept/respond exchange
against a socket client. the time suite checks iso formatting, calendar parts,
leap rules, date rejection, and local/utc flags. glob covers star, question,
classes, escaping, filtering, and a real directory expansion through a temp
tree. term covers escape stripping, visible length, named styles, cursor and
clear sequences, hyperlinks, and invalid arguments. encoding also carries the
ascii85 and z85 standard vectors. regex covers anchors, classes, case flags,
capture groups, find all, substitution expansion, split, escaping, empty
matches, and invalid patterns. random checks repeatable seeding, inclusive
ranges, shuffle and sample contents, empty choice, and normal draws. color
covers hex and named parsing, channel maps, hsl conversion, blending, invert,
luminance, contrast, and channel bounds. semver covers parsing, precedence,
build metadata, bumps, sorting, and malformed versions. duration covers both
syntaxes, fractions, formatting, parts, and calendar unit rejection. binary
covers byte order, repeat counts, padding, sign extension, floats, strings,
sizes, and short or long input. uuid covers canonical text, braces, missing
hyphens, versions, all four variant bit patterns, the nil id, and raw bytes.
toml covers scalars, radix integers, floats, multiline strings, literal
strings, comments, dotted keys, nested tables, arrays, arrays of tables,
inline tables, paths, fallbacks, and malformed documents. the writer is checked
for table ordering, arrays of tables, inline tables inside mixed lists, quoted
keys, escaped text and control bytes, empty maps and empty tables, round trips
back through the parser, and null, record, non string key, cycle and depth
errors. xml covers declarations, comments, doctypes, cdata, the named and
numeric entities, attribute quoting and normalization, mixed content order,
direct text and children, descendant searches, exact builds, round trips,
and malformed, duplicate, cyclic and overly deep input. tar covers writing and
reading back files, directories, empty files and long split names, exact entry
maps, permissions and times, extraction order and normalization, duplicate
names, ustar and v7 headers, prefix joining, base 256 sizes, signed checksums,
and malformed, hostile, linked and unsupported archives. compression covers
the exact empty and stored streams, fixed and dynamic vectors from another
encoder, round trips for every level and container, binary payloads, long runs
and far matches, every gzip optional header field, multi-member input, and
truncated, corrupt or trailing data. geo covers known
city distances and bearings, destination round trips, midpoints, bounding
boxes across the antimeridian and over a pole, the standard geohash vector,
decoded centers and errors, cell boxes, neighbors in all eight directions, and
invalid coordinates and hashes. units covers every category, both decimal
and binary data prefixes, affine temperature round trips, long aliases, case
and separator folding, whole-category conversions, compatibility checks and
descriptions, plus unknown names and cross-category errors. validate covers
email and domain shapes, dotted quad and compressed ipv6 forms, mac separators,
url schemes, ports and hosts, luhn, iban and isbn checksums with and without
separators, and valid, overlong, surrogate and truncated utf-8. matrix covers
shape checks, elementwise sums and differences, products, scaling, transposes,
dot and cross products, norms, traces, two and three dimensional determinants,
inverses checked against the identity, vector and matrix right hand sides,
integer powers, mutation through `matrix_set`, and ragged, singular and
out of range errors. stats covers summaries and quartiles, interpolated
percentiles, modes with ties, z scores and normalization including a flat
series, covariance and correlation, least squares fits, automatic and explicit
histogram bounds, moving averages, average ranks, and empty, short, flat and
bad bucket errors.
the allocator growth suite checks that a reserved arena commits more pages
on demand, keeps alignment, and coalesces everything back into one free run.

the concurrency suite checks the fiber switcher directly, then spawn, join,
nested spawn, yield ordering, shared globals, sleep, cancellation, deadlock
detection, handle validation, error transfer, and statistics through the
language. channel coverage adds buffered order, rendezvous, full and empty try
operations, close waking parked senders and receivers, buffered values surviving
close, shallow buffer refill, several producers on one channel, info counters,
and channel values held across collection under `gc_stress`. a stressed task
stack and a parked receiver are collected while suspended, so a missing fiber or
record root fails the suite instead of lurking until a later run.

the differential fuzz test generates deterministic random loop programs and runs
each one with and without the jit, which keeps the arithmetic guards honest.

benchmarks are deliberately not included; `--stats` on the loop examples is enough
to see the jit doing useful work.

## limitations

<!-- the honest list: every item here is a design tradeoff, not a bug that sneaked in -->
- x86-64 linux (or another posix system with `mmap` and `mprotect`) only
- a function that contains a function literal boxes all of its locals, even
  ones no closure touches. this keeps capture semantics simple; plain functions
  do not pay the cost
- records have no inheritance, visibility, or per-instance method tables
- the native set is fixed at build time; there is no dynamic library loading yet
- `net` speaks plain tcp and udp over posix sockets. tls is not included: it
  needs a reviewed crypto library, and pulling one in would break the
  stdlib-atop-posix rule this project holds to. `http` is plain http for the
  same reason and rejects `https` urls instead of pretending otherwise
- blocking socket calls and `process_run`/`process_shell` are native work, so
  `--fuel` cannot cut them short. use `net_set_timeout` and non-blocking
  sockets when a program must stay responsive
- child processes take a program name and argument list, or a shell command.
  there is no streaming api yet: the whole input is buffered and the whole
  output comes back in one list
- a http response is capped at 64 mb and redirects stop at five hops, which
  keeps a hostile server from turning one call into an unbounded allocation
- `crypto` is a hash and randomness toolkit, not a tls stack. it deliberately
  ships only sha-1, sha-256, hmac-sha256, crc32, and os randomness
- `bits` works on 62 bit words because the language int is signed 63 bit, so
  there is no way to represent the top two bits of a native 64 bit word
- `fs_read_bytes` refuses files over 256 mb, and csv/ini parsing holds the
  whole input in memory; there is no streaming reader yet
- `sys_memory` and `sys_uptime` read `/proc` and raise on other platforms.
  `net_interfaces` can only report a mac address on linux
- `time_parse` and `time_format` follow the libc pattern language, and
  `time_zone_offset` reports the offset in effect now, not the offset at an
  arbitrary past timestamp
- `term_visible_len` counts code points instead of terminal cells, so wide
  characters and combining marks are not given their display width
- `glob_files` uses libc `glob`; `**` is just another `*` and does not mean a
  recursive walk
- `regex` implements posix extended syntax, not perl: there are no
  backreferences, lookaround, non greedy quantifiers, or named groups, and
  patterns and captures are byte oriented rather than unicode aware
- `random` is a seeded xoshiro generator meant for simulation and sampling,
  not for secrets; keys, tokens, and ids belong to `crypto`
- `color` works in 8 bit srgb only. there are no other colour spaces, and
  luminance and contrast follow the wcag formula instead of display calibration
- `semver` accepts a leading `v` for convenience even though strict semantic
  versions do not, and ordering ignores build metadata by definition
- `duration` only counts weeks, days, hours, minutes, seconds and milliseconds;
  years and months are calendar quantities and belong to `time`
- `binary` strings carry a 32 bit byte length, and unsigned 64 bit values are
  limited to the signed 63 bit int range the language can hold
- `uuid` validates shape and version bits but does not check that a version 1
  timestamp or version 4 random field is trustworthy
- `toml` returns dates as text and reports booleans as integers. the writer
  emits no comments, keeps map insertion order rather than sorting keys, and
  turns a parsed date into quoted text because the language has no calendar
  type
- `xml` keeps namespaces as literal names, does not resolve prefixes or read
  namespace declarations, and ignores the internal subset beyond skipping it,
  so custom entities and dtd validation are not available. `xml_build` emits
  compact markup with no indentation rather than guessing a pretty layout
- `tar` handles uncompressed ustar only, with no pax or gnu long name headers,
  no compression, no sparse files and no device numbers. extraction trusts the
  destination itself: it refuses archive links and will not write over a
  symlink at the final target, but it does not walk parent components, so an
  empty or trusted destination is assumed
- `compress` writes fixed huffman deflate only, so ratios trail a dynamic tree
  encoder at every level, and the gzip writer emits one member with no stored
  name, comment or modification time. zip archives are not read; that container
  combines its own directory with deflate and would need a separate parser
- `geo` uses a sphere with the mean earth radius, so distances are close to but
  not identical with an ellipsoidal model, and there is no datum, projection,
  or polygon containment helper; a wrapped bounding box reports its crossing
  through the `wrap` flag instead of splitting into two boxes
- `units` has no currency, because rates change and would need a network
  source, and no compound or derived dimensions such as square feet per
  second; each conversion stays inside one of the listed categories
- `validate` checks shape and, for the numbered identifiers, the check digit.
  it does not look up domains, addresses, or card ranges, so a passing email
  or iban may still be unusable; the iban length is checked as a range rather
  than per country, and the url check accepts only the common web schemes
- `matrix` is dense and real valued, with an absolute pivot tolerance rather
  than a scaled condition estimate. it has no sparse layout, eigenvalues,
  decompositions, or iterative solvers, and the one million cell cap keeps a
  careless product from exhausting the heap
- `stats` reports population variance and does not offer sample variance or a
  degrees of freedom argument; percentiles follow one fixed interpolation rule,
  and the histogram ignores out of range values instead of counting an overflow
  bucket
- `http_accept` handles one request per connection and rejects chunked request
  bodies; it is a test server helper, not a keep-alive server
- jit support covers integer blocks, branches, and direct calls and returns;
  allocation, reals, records, native calls, method calls, closures, and
  indirect calls stay in the interpreter
- the collector is stop-the-world and non-moving
- concurrency is cooperative: tasks run on one os thread, share the heap, and
  switch only at `task_yield`, `task_sleep`, or a channel operation. there is
  no preemption, priority, or parallel execution, so a compute bound task that
  never yields keeps the thread until it returns. a deadlock is reported only
  when every task is parked and no timer remains
- channels carry one value and have no select, receive timeout, or async
  iterator. tasks still running when the entry task returns are abandoned with
  the runtime instead of being joined implicitly
- the heap grows up to `--heap-max`, but a single allocation must still fit in
  the reserved address space
- `==` and map keys compare lists and records by identity; use `deep_equal` for
  structural list, record, and map comparison
- imports are whole module and by file path; there are no aliases, selective
  imports, or nested namespaces yet
- bytecode offsets, list lengths, and function slots are 32-bit or 16-bit fields
