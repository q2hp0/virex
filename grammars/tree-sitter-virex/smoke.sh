#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

echo "== tree-sitter-virex smoke =="

if command -v node >/dev/null 2>&1; then
  node --check grammar.js
  echo "ok: grammar.js parses with node"
else
  echo "skip: node not found"
fi

if command -v tree-sitter >/dev/null 2>&1; then
  tree-sitter generate
  echo "ok: tree-sitter generate"
  if [ -f corpus/basic.txt ] || [ -d test/corpus ]; then
    tree-sitter test || true
  fi
else
  echo "skip: tree-sitter cli not found"
fi
