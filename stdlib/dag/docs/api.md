# dag

pure-virex directed acyclic graphs. import with `--include stdlib/dag/src` and
`import "dag.vx";`.

vertices are strings held in a list and edges are ordinary records. a
topological walk uses kahn's algorithm over an in-degree map and an adjacency
map built from the current edges.

## functions

- `dag_new()` builds an empty graph.
- `dag_vertex(dag, name)` adds a vertex without duplicates.
- `dag_edge(dag, from, to)` adds an edge and both endpoints.
- `dag_topo(dag)` returns a topological order or `null` when a cycle exists.
- `dag_has_cycle(dag)` reports whether the walk found a cycle.
- `dag_roots(dag)` and `dag_leaves(dag)` list boundary vertices.

## limits

edges can be added after a failed walk; each call rebuilds its maps, so the
graph is always read fresh. names are compared as strings and no weights are
stored on edges.
