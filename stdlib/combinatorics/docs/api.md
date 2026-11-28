# combinatorics

pure-virex counting and list generation. import with
`--include stdlib/combinatorics/src` and `import "combinatorics.vx";`.

counting helpers use integer multiplication and division. list helpers copy
their input and use bit masks or recursive swaps, leaving caller owned lists
unchanged.

## functions

- `comb_factorial(n)` returns `-1` for negative input.
- `comb_choose(n, k)` uses the smaller of `k` and `n - k`.
- `comb_permutation_count(n, k)` counts ordered selections.
- `comb_permutations(xs)` lists every ordering of the input.
- `comb_subsets(xs)` lists subsets in bit mask order, starting with the empty
  list.

## limits

results grow quickly and can exceed the vm integer range. the permutation
helper treats duplicate values as separate positions, so a list with repeated
items produces repeated orderings.
