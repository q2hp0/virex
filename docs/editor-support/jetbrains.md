# jetbrains ides (intellij idea, clion, goland, etc.)

## syntax highlighting

1. open settings > editor > textmate bundles.
2. add `editors/jetbrains/virex.tmbundle`.
3. `.vx` files should be highlighted as virex.

## lsp

install the [`LSP4IJ`](https://plugins.jetbrains.com/plugin/23257-lsp4ij) plugin.

create a language server:

- name: `virex`
- command: `virex lsp`
- file mapping: `*.vx` or language `virex`

this gives completion, hover, diagnostics, go to definition, references, rename, formatting, folding ranges, document links, selection ranges, inlay hints, code actions, semantic tokens (if supported by client), and symbols.

## notes

jetbrains native plugin development is possible for deeper integration, but textmate + lsp4ij provides real functionality with low maintenance.
