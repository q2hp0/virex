# diff

pure-virex line diffs based on a longest common subsequence table. import with
`--include stdlib/diff/src` and `import "diff.vx";`.

`diff_lines` returns a list of `Change` records with a `kind` of `equal`, `add`
or `remove` and the original line. ties prefer removals before additions.

## functions

- `diff_lines(before, after)` computes the change list.
- `diff_count(changes, kind)` counts changes of one kind.
- `diff_text(changes)` formats lines with two spaces, `+ ` or `- ` prefixes.
- `diff_result(changes)` rebuilds the text after applying the changes.

## limits

comparison is by whole lines and does not ignore whitespace. the dynamic
programming table uses quadratic time and memory, so this is for small files
and tests rather than large inputs.
