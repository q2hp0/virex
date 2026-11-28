#!/usr/bin/env bash
set -euo pipefail

root="$1"

for file in assets/virex_browser.js assets/examples.js assets/playground.js; do
    if [[ ! -f "$root/site/$file" ]]; then
        echo "missing playground asset: $file" >&2
        exit 1
    fi
done

grep -q 'assets/virex_browser.js' "$root/site/playground.html"
grep -q 'assets/examples.js' "$root/site/playground.html"
grep -q '/api/compile' "$root/site/assets/playground.js"
grep -q 'VirexBrowser' "$root/site/assets/playground.js"
grep -q 'in-browser interpreter' "$root/site/docs.html"

if ! command -v node >/dev/null 2>&1; then
    echo 'playground browser smoke skipped (node not installed)'
    exit 0
fi

node - "$root" <<'JS'
const path = require('path');
const root = process.argv[2];
require(path.join(root, 'site/assets/virex_browser.js'));
require(path.join(root, 'site/assets/examples.js'));

const browser = globalThis.VirexBrowser;
const samples = globalThis.VirexExamples;
if (!browser || !samples) throw new Error('browser engine did not load');
for (const mode of ['run', 'interpret', 'check', 'disasm', 'analyze', 'emit']) {
    if (typeof samples[mode] !== 'string' || samples[mode].length < 600) {
        throw new Error(mode + ' sample is not a long program');
    }
}
const run = browser.run(samples.run, 'run');
if (!run.ok || !run.stdout.includes('sum: 440') || !run.stdout.includes('vm: 3')) {
    throw new Error('run sample failed: ' + run.stderr);
}
const interpret = browser.run(samples.interpret, 'interpret');
if (!interpret.ok || interpret.stdout !== run.stdout) {
    throw new Error('interpret sample diverged from run');
}
const checked = browser.run(samples.check, 'check');
if (!checked.ok || !checked.stdout.includes('0 issue(s)')) {
    throw new Error('check sample failed: ' + checked.stderr + checked.stdout);
}
const bad = browser.run('fn main() {\n    let = ;\n}\n', 'check');
if (bad.ok) throw new Error('bad source passed the browser check');
const listing = browser.run(samples.disasm, 'disasm');
if (!listing.ok || !listing.stdout.includes('instruction preview')) {
    throw new Error('disassembly preview failed');
}
const analysis = browser.run(samples.analyze, 'analyze');
if (!analysis.ok || !analysis.stdout.includes('functions: 5')) {
    throw new Error('analysis failed');
}
const emitted = browser.run(samples.emit, 'emit');
if (!emitted.ok || !emitted.stdout.includes('not a .vxc file')) {
    throw new Error('module preview failed');
}
console.log('playground browser smoke ok');
JS
