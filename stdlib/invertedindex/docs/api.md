# invertedindex

pure-virex inverted index over plain text documents. import with
`--include stdlib/invertedindex/src` and `import "invertedindex.vx";`.

tokens are lower case alphanumeric runs. document ids are the caller's own
integers, and `ii_build` uses list positions.

## functions

- `ii_tokenize(text)` splits text into tokens.
- `ii_new()` builds an empty index.
- `ii_add(index, doc_id, text)` adds one document.
- `ii_build(documents)` indexes a list of strings by position.
- `ii_postings(index, token)` lists the document ids for one token.
- `ii_search(index, terms)` returns documents containing every term.
- `ii_search_any(index, terms)` returns documents containing any term.
- `ii_tokens(index)` returns sorted indexed tokens.

## limits

repeated tokens in one document are stored once. there is no ranking,
positional search, stemmer or stop word list.
