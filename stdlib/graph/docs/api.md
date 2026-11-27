# graph

pure-virex adjacency-list graphs. import with `--include stdlib/graph/src` and
`import "graph.vx";`.

a graph is a `Graph` record with a `directed` flag and a map from each vertex
to its neighbor list. vertices are map keys, so numbers and strings work. all
helpers mutate the record through its reference.

## functions

- `graph_directed()` and `graph_undirected()` create empty graphs.
- `graph_add_vertex(g, vertex)` adds a vertex with no edges and returns `g`.
- `graph_has_vertex(g, vertex)` reports whether the vertex is present.
- `graph_add_edge(g, from, to)` connects two vertices, adding them when needed. an undirected graph stores both directions.
- `graph_neighbors(g, vertex)` returns a fresh list of neighbors, or `[]` for an unknown vertex.
- `graph_vertices(g)` returns the current vertex keys.
- `graph_edges(g)` returns stored `[from, to]` pairs; undirected graphs therefore include both directions.
- `graph_bfs(g, start)` and `graph_dfs(g, start)` return reachable vertices in traversal order, or `[]` for an unknown start.

## limits

traversals keep their own seen map and do not mutate the graph. neighbor order
follows insertion order, so traversal order is deterministic for a given graph
but is not sorted. mixed key types fail when the map itself cannot compare
them.
