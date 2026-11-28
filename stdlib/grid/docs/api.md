# grid

pure-virex grids with four way neighbours and path finding. import with
`--include stdlib/grid/src` and `import "grid.vx";`.

cells live in one flat list indexed by `y * width + x`. a zero cell is treated
as blocked when searching for a path.

## functions

- `grid_new(width, height, fill)` builds a filled grid.
- `grid_inside(g, x, y)` checks bounds and `grid_at(g, x, y)` returns `null`
  outside them.
- `grid_set(g, x, y, value)` writes a cell in place and ignores out of bounds
  writes.
- `grid_neighbors(g, x, y)` lists valid right, left, down and up positions.
- `grid_path(g, start, goal)` returns a breadth first route as a list of
  coordinate pairs, or an empty list when no route exists.
- `grid_count(g, value)` counts cells equal to a value.

## limits

paths use four directions only and every open cell has the same cost. the
search rebuilds its maps on each call, so it always reads the current cells.
