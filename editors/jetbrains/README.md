# virex for jetbrains ides

this directory contains a textmate bundle for jetbrains ides (intellij idea, clion, goland, etc.).

## syntax highlighting (textmate bundle)

1. open your jetbrains ide.
2. go to `settings` > `editor` > `textmate bundles`.
3. click `+` and select the `virex.tmbundle` directory from this folder.
4. open a `.vx` file; it should be recognized as virex.

## lsp support (recommended)

for full language intelligence (completion, hover, diagnostics, go to definition, references, rename, formatting):

1. install the [lsp4ij](https://plugins.jetbrains.com/plugin/23257-lsp4ij) plugin.
2. add a new language server:
   - name: `virex`
   - command: `virex lsp` (or absolute path to your virex binary)
   - mappings: file type `*.vx` or language id `virex`
3. restart the ide or reopen the project.

## file association

the textmate bundle and/or lsp4ij mapping will associate `.vx` files with virex.
