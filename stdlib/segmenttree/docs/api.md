# segmenttree

pure-virex iterative segment tree for maximum queries and point updates.
import with `--include stdlib/segmenttree/src` and
`import "segmenttree.vx";`.

the tree is `[size, nodes]` where `size` is a power of two. queries use half
open ranges so they compose with slice style code.

## functions

- `st_build(values)` builds a tree from a list of integers.
- `st_query(tree, left, right)` returns the maximum in `[left, right)`.
- `st_update(tree, index, value)` changes one leaf and returns the tree.
- `st_max(tree)` returns the current root value.
- `st_sentinel()` returns the value used for empty ranges.

## limits

spare leaves use a large negative sentinel, so values below that sentinel are
not meaningful. there is no range update or minimum variant.
