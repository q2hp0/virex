# pagerank

pure-virex pagerank over a map of node to outgoing node list. import with
`--include stdlib/pagerank/src` and `import "pagerank.vx";`.

scores are thousandths of a rank so the whole module stays in integer
arithmetic. dangling nodes redistribute their score evenly.

## functions

- `pr_nodes(graph)` returns every node and target, sorted.
- `pr_rank(graph, iterations)` returns a map of node to integer score.
- `pr_top(ranks, limit)` returns `[score, node]` pairs sorted by score.

## limits

there is no damping factor or convergence check, and integer division can
leave a total slightly below one thousand. use more iterations for a steadier
ranking, but remember that the result is still an approximation.
