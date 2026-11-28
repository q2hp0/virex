# astar

pure-virex grid pathfinding with four direction A* search. import with
`--include stdlib/astar/src` and `import "astar.vx";`.

grids are lists of strings. a dot is open, a hash is blocked, `S` marks the
start and `G` marks the goal. the heuristic is manhattan distance.

## functions

- `ag_find(rows)` returns a list of `[row, col]` positions from start to goal,
  or an empty list when no path exists.
- `ag_step_count(rows)` returns the number of moves on the path, or -1 when
  there is no path.
- `ag_key` and `ag_parse_key` convert positions to and from map keys.

## limits

there is no diagonal movement, terrain cost or movement around the grid edge.
the frontier chooses the best node by a linear scan rather than a heap, which
keeps the module small but slow on very large grids.
