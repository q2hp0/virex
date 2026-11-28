#!/usr/bin/env bash
set -euo pipefail

root="$1"
cd "$root/site"

for file in .nojekyll index.html docs.html playground.html assets/logo.svg assets/site.css assets/site.js assets/playground.js assets/virex_browser.js assets/examples.js; do
    if [[ ! -f "$file" ]]; then
        echo "missing site file: $file" >&2
        exit 1
    fi
done

grep -q 'assets/logo.svg' index.html
grep -q 'assets/logo.svg' docs.html
grep -q 'assets/site.css' index.html
grep -q 'assets/site.css' docs.html
grep -q 'assets/site.js' index.html
grep -q 'assets/site.js' docs.html

for id in \
    overview quick-start language-tour values-and-types \
    expressions-and-operators statements-and-declarations \
    functions-and-closures records-and-interfaces errors-and-defer \
    modules-and-imports compiler-pipeline bytecode-and-vm jit-tier \
    gc-and-memory module-format native-stdlib capabilities \
    stdlib-architecture stdlib-catalog tooling formatter \
    lsp-architecture lsp-features editor-integration gocpp-translator \
    testing performance sandbox-and-security limitations contributing \
    roadmap playground appendix-cli appendix-file-map; do
    if ! grep -q "id=\"$id\"" docs.html; then
        echo "missing documentation section: $id" >&2
        exit 1
    fi
done

python3 - <<'PY'
import re
from pathlib import Path

base = Path('.')
for page in (Path('index.html'), Path('docs.html')):
    text = page.read_text()
    for href in re.findall(r'href="([^"]+)"', text):
        if href.startswith('http://') or href.startswith('https://') or href.startswith('#'):
            continue
        target = base / href.split('#', 1)[0]
        if not target.exists():
            raise SystemExit(f'{page}: broken local link {href}')

docs = Path('docs.html').read_text()
ids = set(re.findall(r'id="([^"]+)"', docs))
for page in (Path('index.html'), Path('docs.html')):
    for anchor in re.findall(r'href="#([^"]+)"', page.read_text()):
        if anchor not in ids:
            raise SystemExit(f'{page}: broken anchor #{anchor}')
PY

echo 'site smoke ok'
