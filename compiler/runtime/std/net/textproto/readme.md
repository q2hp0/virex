# net/textproto

real runtime implementation for a practical `net/textproto` subset lives in `textproto.hpp` in this directory.

currently wired:
- package funcs: `CanonicalMIMEHeaderKey`, `TrimString`, `TrimBytes`, `NewReader`, `NewWriter`
- types: `MIMEHeader` (map-like `map[string][]string` with canonicalized keys), `Reader` (`*textproto.Reader`), `Writer` (`*textproto.Writer`)
- `MIMEHeader` behavior: `Get`, `Set`, `Add`, `Del`, `Values`, indexing/comma-ok, `len`, `make`, literals, and `range`
- `Reader` methods (basic): `ReadLine`, `ReadContinuedLine`, `ReadMIMEHeader`
- `Writer` field and methods (basic): `W` (`*bufio.Writer`), `PrintfLine(format string, args ...any) error`

this module is included from the core runtime bridge/aggregation (`compiler/runtime/gocpp_std.hpp`, `compiler/runtime/std/all.hpp`) and wired by the compiler for supported cases.

status: partially implemented here (useful subset). conn, dot reader/writer, response helpers, and the rest of the package are still not supported, so don't expect magic.
