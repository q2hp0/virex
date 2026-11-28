# lcs

pure-virex longest common subsequence helpers. import with
`--include stdlib/lcs/src` and `import "lcs.vx";`.

a dynamic programming table records the best length for every pair of prefixes.
reconstruction walks that table backwards and returns one subsequence when
several answers tie.

## functions

- `lcs_matrix(left, right)` returns the table of lengths.
- `lcs_length(left, right)` returns the best length.
- `lcs_string(left, right)` returns one longest subsequence.
- `lcs_ratio(left, right)` returns a similarity percentage rounded down.
- `lcs_chars(text)` splits a string into characters for custom callers.

## limits

the table is quadratic in both inputs, so long strings are expensive. matching
is by exact character, with no normalization or case folding.
