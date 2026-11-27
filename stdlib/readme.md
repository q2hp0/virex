# virex standard library

this tree holds library code written in virex itself, not the c++ natives under
`src/stdlib/native`.

each module gets its own folder with this shape:

```text
module/
  src/        library source, imported by name
  tests/      virex programs and expected output
  docs/       api notes
  examples/   small runnable examples
```

modules are imported with `--include stdlib/<module>/src` and
`import "<module>.vx";`. `virex pkg list` prints the module names,
`virex pkg path <name>` prints the include directory, and `virex pkg check`
verifies that every module keeps this layout and that its source still parses.
a package manager will make imports automatic later, but the layout is stable
now so tools and docs can rely on it.

current modules:

- `strings` - words, lines, counting, padding and small string recipes
- `lists` - map, filter, reduce, flatten, range and repeat
- `maps` - copy, lookup with fallback, sorted keys and bulk edits
- `sorting` - comparator-based stable sort, extrema and binary search
- `numbers` - gcd, lcm, clamps, powers and list accumulators
- `sets` - map-backed sets with union, intersection and difference
- `result` - ok/err values, combinators and a throwing-callback adapter
- `queues` - head-index queue and stack records with push/pop helpers
- `heap` - binary min-heap with peek, pop, merge and sorted views
- `deque` - double-ended queue with front and back push/pop helpers
- `graph` - adjacency-list graph with directed edges and bfs/dfs walks
- `cache` - least-recently-used map cache with eviction and recency keys
- `matrix` - dense list-backed matrices with add, multiply and transpose
- `option` - some/none values with map, filter and lookup adapters
- `interval` - inclusive integer ranges with clamp, overlap and walk helpers
- `url` - string-level url records with query accessors
- `tree` - binary search tree with sorted key and value walks
- `testing` - small assertion and suite runner written in virex
- `ranges` - stepped, inclusive and descending walks over `a..b`
- `paths` - posix path splitting, rewriting, containment and relative paths
- `time` - utc epochs, day shifts, weekday walks and duration rendering
- `text` - ascii case, wrapping, truncation and word separators
- `pairs` - labelled two item records and map conversion
- `stats` - summary fields, iqr fences, ranks and series helpers
- `validation` - email, host, address, checksum and utf-8 checks
- `encoding` - base64, hex, url, base85 and hexdump recipes
- `bits` - masks, flags, rotates and byte swaps
- `json` - nested paths, safe lookups and small edits
- `semver` - parsed versions, predicates, bumps and sorting
- `crypto` - digests, hmac, crc32 and constant time compare
- `units` - conversions, compatibility checks and series totals
- `geo` - distances, bearings, geohashes and bounding boxes
- `color` - channel maps, hex, hsl, blending and contrast
- `csv` - row parsing, record maps, headers and custom delimiters
- `toml` - document loading, typed path reads, keys and shallow merges
- `uuid` - parsing, canonical text, fields, bytes and equality
- `duration` - short and iso parsing, parts, arithmetic and rendering
- `regex` - posix matching, captures, replacement, splits and flags
- `glob` - string matching, filtering, quoting and extension helpers

each module also has a ctest entry named `virex_stdlib_<module>`, so
`ctest --test-dir build --output-on-failure` runs every library test with the
built interpreter.
