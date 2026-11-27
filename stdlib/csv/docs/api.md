# csv

pure-virex csv recipes over the native reader and writer. import with
`--include stdlib/csv/src` and `import "csv.vx";`.

## functions

- `csv_read(text, delimiter = ",")` parses text into a list of string rows.
- `csv_write(rows, delimiter = ",")` renders rows back to text.
- `csv_records_of(rows)` turns the first row into keys for the following rows.
- `csv_text_of(records, columns)` renders records with the native writer.
- `csv_header(rows)` and `csv_column_count(rows)` describe the header row.
- `csv_row_count(rows)` counts data rows after the header.
- `csv_cell(rows, row, col)` and `csv_column(rows, col)` read by position.
- `csv_column_index(rows, name)` and `csv_has_column(rows, name)` look up headers.
- `csv_named_cell(rows, row, name)` reads one cell by header name.
- `csv_record_at(rows, row)` builds one map record from a data row.
- `csv_text_with(records, columns, delimiter)` renders records in a chosen
  column order and with a chosen delimiter.

## limits

all cells are strings; convert numbers with `str` before writing them. quoted
fields and embedded delimiters are handled by the native parser and writer.
malformed input throws a native error.
