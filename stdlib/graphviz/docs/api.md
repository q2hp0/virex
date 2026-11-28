# graphviz

pure-virex graphviz dot output. import with `--include stdlib/graphviz/src`
and `import "graphviz.vx";`.

helpers produce compact text lines. simple identifiers are left bare and
everything else is quoted.

## functions

- `dot_quote(text)` escapes one dot string.
- `dot_node(name, attrs)` and `dot_edge(from, to, attrs)` build one statement
  with optional attributes.
- `dot_digraph(name, edges)` renders directed edges.
- `dot_graph(name, edges)` renders undirected edges.

## limits

attribute values are always quoted and converted with `str`. there is no
support for subgraphs, record shapes or ports.
