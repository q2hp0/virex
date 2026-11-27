# vim

## syntax highlighting and filetype

copy:

- `editors/vim/ftdetect/virex.vim` -> `~/.vim/ftdetect/virex.vim`
- `editors/vim/syntax/virex.vim` -> `~/.vim/syntax/virex.vim`

open a `.vx` file and vim should set `filetype=virex`.

## lsp

use any vim lsp client, for example `vim-lsp`:

```vim
if executable('virex')
  au User lsp_setup call lsp#register_server({
        \ 'name': 'virex',
        \ 'cmd': {server_info->['virex', 'lsp']},
        \ 'allowlist': ['virex'],
        \ })
endif
```

for `coc.nvim`, add to `coc-settings.json`:

```json
{
  "languageserver": {
    "virex": {
      "command": "virex",
      "args": ["lsp"],
      "filetypes": ["virex"]
    }
  }
}
```
