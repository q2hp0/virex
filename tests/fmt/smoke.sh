#!/usr/bin/env bash
set -euo pipefail

virex="$1"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

cat > "$tmp/messy.vx" <<'EOF'
fn main() {
let x = 1;
    println(x);
}
EOF

cat > "$tmp/tidy.vx" <<'EOF'
fn main() {
    let x = 1;
    println(x);
}
EOF

"$virex" fmt "$tmp/messy.vx" > "$tmp/out.vx"
diff -u "$tmp/tidy.vx" "$tmp/out.vx"

"$virex" fmt --check "$tmp/tidy.vx" > /dev/null
if "$virex" fmt --check "$tmp/messy.vx" > /dev/null 2>&1; then
    echo "fmt --check accepted an unformatted file" >&2
    exit 1
fi

"$virex" fmt - < "$tmp/messy.vx" > "$tmp/stdin.vx"
diff -u "$tmp/tidy.vx" "$tmp/stdin.vx"

cp "$tmp/messy.vx" "$tmp/write.vx"
"$virex" fmt --write "$tmp/write.vx"
diff -u "$tmp/tidy.vx" "$tmp/write.vx"

echo "fmt smoke ok"
