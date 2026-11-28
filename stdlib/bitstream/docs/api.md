# bitstream

pure-virex bit packing. import with `--include stdlib/bitstream/src` and
`import "bitstream.vx";`.

values are written most significant bit first. a writer keeps a partial byte
until it is full, and finishing pads the tail with zero bits.

## functions

- `bw_new()` builds an empty writer.
- `bw_write(writer, value, width)` appends the low `width` bits of a value.
- `bw_finish(writer)` returns the byte list and clears the partial byte.
- `br_new(bytes)` builds a reader.
- `br_read(reader, width)` reads the next bits as an integer.
- `br_pos(reader)` and `br_remaining(reader)` report progress.

## limits

negative values are not masked and may produce unexpected bits. reading past
the end supplies zero bits instead of throwing, so callers should check
`br_remaining` when that matters.
