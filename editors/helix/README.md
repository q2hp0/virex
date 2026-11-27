# helix setup for virex

helix supports tree-sitter grammars and language servers through `languages.toml`.

## lsp config

add to `~/.config/helix/languages.toml`:

```toml
[[language]]
name = "virex"
scope = "source.virex"
file-types = ["vx"]
comment-tokens = ["//", "#"]
language-servers = ["virex-lsp"]
indent = { tab-width = 4, unit = "    " }

[language-server.virex-lsp]
command = "/absolute/path/to/virex/build/virex"
args = ["lsp"]
```

## tree-sitter grammar

helix can build custom grammars. use `grammars/tree-sitter-virex/` as the source. a minimal `languages.toml` grammar entry:

```toml
[[grammar]]
name = "virex"
source = { path = "/absolute/path/to/virex/grammars/tree-sitter-virex" }
```

then copy queries from `grammars/tree-sitter-virex/queries/` into helix runtime queries for `virex` and run `hx --grammar build` as needed.

## notes

- lsp provides diagnostics, hover, go-to-definition, references, rename, format; semantic tokens depend on client
- keep grammar synced with `language-spec/virex-language.md`
