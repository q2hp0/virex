# lapce setup for virex

lapce supports lsp and tree-sitter based language features through plugins/config.

## quick setup (lsp)

configure lapce to start `virex lsp` for `.vx` files. exact plugin/config shape depends on lapce version; use the same command:

```bash
/absolute/path/to/virex/build/virex lsp
```

## tree-sitter

canonical grammar source is in `grammars/tree-sitter-virex/`. package it in a lapce plugin when building a full lapce integration.

## notes

- file extension: `.vx`
- lsp is the primary integration path today
- keep grammar synced with `language-spec/virex-language.md`
