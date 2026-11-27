# virex editor support

this directory documents how to get virex (`.vx`) working in editors and ides.

## what you get

- `.vx` file association / language id `virex`
- syntax highlighting (textmate or tree-sitter, depending on editor)
- lsp features through `virex lsp`: completion, hover, go to definition, references, document highlight, document symbols, workspace symbols, diagnostics, semantic tokens (full and range), rename, signature help, formatting, folding ranges, document links, selection ranges, inlay hints, code actions

## prerequisites

- build or install `virex` and make sure `virex lsp` runs.
- the lsp uses stdin/stdout. editor integrations should launch it as `virex lsp`.

## editor guides

- [vscode](./vscode.md)
- [neovim](./neovim.md)
- [vim](./vim.md)
- [sublime text](./sublime-text.md)
- [jetbrains ides](./jetbrains.md)
- [visual studio](./visual-studio.md)
- [emacs](./emacs.md)
- [zed](./zed.md)
- [helix](./helix.md)
- [lapce](./lapce.md)
- [other editors / generic lsp](./other-editors.md)
