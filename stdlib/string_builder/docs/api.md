# string builder

pure-virex string assembly with chunk storage. import with
`--include stdlib/string_builder/src` and `import "string_builder.vx";`.

a builder is a `StringBuilder` record holding a list of chunks. adding a chunk
does not allocate a new joined string; `sb_to_string` does that once when the
result is needed. helpers mutate the record through its reference.

## functions

- `sb_new()` returns an empty builder.
- `sb_from(text)` returns a builder holding one chunk, or an empty one for an empty string.
- `sb_add(b, text)` appends a non-empty chunk and returns `b`.
- `sb_add_line(b, text)` appends the text and a newline.
- `sb_size(b)` returns the number of chunks.
- `sb_length(b)` returns the total length of all chunks.
- `sb_to_string(b)` joins the chunks into one string.
- `sb_clear(b)` removes all chunks and returns `b`.

## limits

`sb_length` counts string bytes through `len`, so it matches the language's
string length rather than counting unicode characters. the builder stores
chunks in order and has no insert or remove operations.
