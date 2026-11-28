# fuzzy

pure-virex fuzzy subsequence matching. import with `--include stdlib/fuzzy/src`
and `import "fuzzy.vx";`.

a pattern matches when every character appears in order. matches at word starts
and adjacent matches score higher, which makes short queries rank likely
names first.

## functions

- `fz_score(text, pattern)` returns a score or -1 when the pattern does not
  match.
- `fz_match(text, pattern)` reports whether a pattern matches.
- `fz_rank(candidates, pattern)` returns `[score, candidate]` pairs sorted
  from best to worst.
- `fz_chars(text)` splits text into characters for custom scoring.

## limits

the score is a simple heuristic rather than a full fuzzy algorithm. matching
is case sensitive, and ranking keeps the caller's original value as the second
item in each pair.
