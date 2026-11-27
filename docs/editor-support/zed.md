# zed

zed supports lsp and tree-sitter integrations.

## lsp

configure zed to run:

```bash
/absolute/path/to/virex/build/virex lsp
```

for `.vx` files. see `editors/zed/README.md` for a sample settings shape.

## tree-sitter

canonical grammar: `grammars/tree-sitter-virex/`.

## what you get

with lsp: diagnostics, completion, hover, go to definition, references, symbols, rename, formatting, folding ranges, document links, selection ranges, inlay hints, code actions, semantic tokens (client-dependent).
