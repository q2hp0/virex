# texttable

pure-virex plain text tables. import with `--include stdlib/texttable/src` and
`import "texttable.vx";`.

a table stores headers and rows as strings. rendering measures each column and
pads every cell so the borders line up in a terminal.

## functions

- `table_new(headers)` builds an empty table.
- `table_add(table, row)` appends one row converted with `str`.
- `table_widths(table)` returns the widest cell per column.
- `table_pad(text, width)` pads a single string on the right.
- `table_render(table)` returns the full boxed table as one string.

## limits

cells are split on line breaks only by the caller; embedded newlines will break
the row layout. wide unicode glyphs are measured by byte length, not display
columns.
