# sublime text

## syntax highlighting

copy `editors/sublime/Virex.sublime-syntax` into your sublime `Packages/User` directory (or a `Virex` package directory).

sublime will recognize `.vx` files automatically based on `file_extensions`.

## lsp

install the [`LSP`](https://packagecontrol.io/packages/LSP) package, then add a client config:

```json
{
  "clients": {
    "virex": {
      "enabled": true,
      "command": ["virex", "lsp"],
      "selector": "source.virex"
    }
  }
}
```

open a `.vx` file and the lsp should attach.
