# pagination

pure-virex paging helpers. import with `--include stdlib/pagination/src` and
`import "pagination.vx";`.

pages are one based. a request outside the available range returns an empty
list, while page info clamps its reported number to the nearest real page.

## functions

- `page_new(items, size)` builds a page over an existing list.
- `page_count(page)` counts pages, or zero for empty input.
- `page_get(page, number)` returns one slice of items.
- `page_info(page, number)` returns a map with number, size, total, count,
  `has_next` and `has_prev`.
- `page_numbers(page)` lists every valid page number.

## limits

the page holds the caller's list rather than copying it, and there is no cursor
or sorting built in.
