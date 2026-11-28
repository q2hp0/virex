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
verifies that every module keeps this layout, that its source still parses, and
that its test and example still compile with the module include path.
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
- `string_builder` - chunked string assembly with a single final join
- `unionfind` - disjoint sets with path compression and rank
- `ring` - fixed capacity ring buffer with a moving head
- `search` - binary search and bound helpers over sorted lists
- `template` - runtime placeholder rendering from a map
- `statemachine` - transition table state machines with history
- `diff` - line diff with longest common subsequence changes
- `decimal` - fixed scale decimal strings with alignment and formatting
- `ipaddr` - ipv4 addresses, cidr masks and private range checks
- `ini` - sectioned ini documents with stable round trip writing
- `cli` - long options, short flags and positional argument parsing
- `logging` - leveled message storage with a numeric threshold
- `dag` - topological walks, cycle checks and boundary vertices
- `rational` - reduced fractions with cross multiplication comparisons
- `complex` - complex record arithmetic and string formatting
- `roman` - canonical roman numerals with validation
- `humanize` - bytes, counts, percentages, plurals and clocks
- `phonetic` - soundex codes and levenshtein edit distance
- `combinatorics` - factorial, choose, permutations and subsets
- `grid` - cell grids, neighbours and breadth first paths
- `texttable` - padded terminal tables rendered as plain text
- `stack` - simple last in first out stack over a list
- `priorityqueue` - binary min heap with priority and value entries
- `trie` - prefix trie with sorted word listing
- `bitfield` - bit get, set, toggle and mask helpers
- `polynomial` - polynomial arithmetic, evaluation and formatting
- `sequence` - range, repeat, zip, take, drop and cycle helpers
- `bloom` - small string bloom filter with three hashes
- `markdown` - line based headings, links and inline code readers
- `expression` - integer arithmetic expression evaluator
- `textwrap` - greedy wrapping, indenting and bullet helpers
- `shellquote` - simple posix shell argument quoting
- `suffixarray` - suffix ordering, search and longest repeat
- `cron` - five field cron expression matcher
- `xmlp` - small xml reader and compact serializer
- `jsonpatch` - add, replace and remove operations on json values
- `orderedmap` - map with stable first insertion key order
- `primes` - primality, prime lists and factorization
- `graphviz` - graphviz dot graph and edge rendering
- `rate` - token bucket rate limiter driven by caller time
- `pagination` - one based paging over existing lists
- `bigint` - decimal string integers with signed add, subtract and multiply
- `html` - markup escaping, attributes and compact tag builders
- `querystring` - query parsing, repeated keys and sorted query building
- `money` - integer minor units, scaling and currency formatting
- `bitstream` - bit level writing and reading over byte lists
- `properties` - key value properties parsing and serialization
- `lcs` - longest common subsequence length, text and similarity ratio
- `fuzzy` - subsequence scoring, matching and candidate ranking
- `jsonpointer` - json pointer parsing, lookup and replacement
- `yaml` - small indentation based yaml subset reader
- `astar` - four direction grid pathfinding with manhattan heuristic
- `percent` - integer percentage math and fixed decimal formatting
- `calendar` - gregorian leap years, dates, day shifts and date differences
- `crc32` - reflected crc32 checksums and hex rendering
- `invertedindex` - token postings, all-term and any-term document search
- `textstats` - line, word and character counts plus word frequencies
- `canonicaljson` - recursive key sorting and canonical json comparison
- `bencode` - integer, string, list and map bencode codec
- `adler32` - adler32 checksums and hex rendering
- `morse` - international morse encoding and decoding
- `ngram` - token n-gram counts, ranking and overlap
- `pagerank` - integer rank scores over a link graph
- `segmenttree` - maximum segment tree with point updates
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
