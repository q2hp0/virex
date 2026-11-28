#!/usr/bin/env bash
set -euo pipefail

root="$1"
virex="$2"

port="$(python3 - <<'PY'
import socket
s = socket.socket()
s.bind(('127.0.0.1', 0))
print(s.getsockname()[1])
s.close()
PY
)"

log="$(mktemp)"
trap 'if [[ -n "${pid:-}" ]]; then kill "$pid" 2>/dev/null || true; fi; rm -f "$log"' EXIT

python3 "$root/tools/site_server.py" \
    --root "$root" --virex "$virex" --host 127.0.0.1 --port "$port" \
    > "$log" 2>&1 &
pid="$!"

for _ in $(seq 1 50); do
    if grep -q 'serving on' "$log"; then
        break
    fi
    sleep 0.1
done
if ! grep -q 'serving on' "$log"; then
    cat "$log" >&2
    echo 'site server did not start' >&2
    exit 1
fi

python3 - "$port" <<'PY'
import json
import sys
import urllib.request

port = sys.argv[1]
base = 'http://127.0.0.1:' + port

def post(source, mode):
    body = json.dumps({'source': source, 'mode': mode}).encode()
    request = urllib.request.Request(
        base + '/api/compile', data=body,
        headers={'Content-Type': 'application/json'})
    with urllib.request.urlopen(request, timeout=10) as response:
        return json.loads(response.read().decode())

with urllib.request.urlopen(base + '/playground.html', timeout=10) as response:
    page = response.read().decode()
assert 'compiler playground' in page, 'playground page did not load'

result = post('fn main() {\n    println("playground ok");\n}\n', 'interpret')
assert result['ok'], result
assert 'playground ok' in result['stdout'], result

checked = post('fn main() {\n    let x = 1;\n}\n', 'check')
assert checked['ok'], checked

bad = post('fn main() {\n    let = ;\n}\n', 'check')
assert not bad['ok'], bad
assert 'stderr' in bad, bad

print('playground smoke ok')
PY
