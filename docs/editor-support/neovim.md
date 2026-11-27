# neovim

## syntax / filetype

copy or symlink:

- `editors/vim/ftdetect/virex.vim` -> your nvim runtime `ftdetect/`
- `editors/vim/syntax/virex.vim` -> your nvim runtime `syntax/`

or add the `editors/neovim` directory to your runtimepath.

## lsp (neovim 0.11+)

```lua
vim.lsp.config.virex = {
  cmd = { 'virex', 'lsp' },
  filetypes = { 'virex' },
  root_markers = { '.git', 'CMakeLists.txt' },
}
vim.lsp.enable('virex')
```

## lsp (nvim-lspconfig)

```lua
require('virex').setup({
  cmd = { 'virex', 'lsp' },
})
```

the module is at `editors/neovim/lua/virex/init.lua`.

## tree-sitter

a tree-sitter grammar is provided in `grammars/tree-sitter-virex`.

- copy queries to your nvim tree-sitter queries path: `queries/virex/*.scm`
- register the parser in nvim-treesitter config or install manually with `tree-sitter` cli.

## notes

- `.vx` files should be detected as `filetype=virex`.
- lsp gives you the real language intelligence; syntax/tree-sitter gives highlighting.
