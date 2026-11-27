#!/usr/bin/env bash
set -euo pipefail

virex=${1:?usage: smoke.sh <virex> <src-dir> <c++-compiler>}
src_dir=${2:?usage: smoke.sh <virex> <src-dir> <c++-compiler>}
cxx=${3:-g++}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/out"

cat >"$tmp/binddemo.hpp" <<'HPP'
#pragma once
#include <cstdint>
#include <string>

namespace binddemo {

// VIREX_BIND caps: net
std::string ping(const std::string& url);

// VIREX_BIND
std::int64_t add(int64_t a, int64_t b);

// VIREX_BIND
std::uint16_t scale(std::uint8_t bits, long count);

}
HPP

"$virex" bind \
  --scan-header "$tmp/binddemo.hpp" \
  --module binddemo \
  --out-dir "$tmp/out" \
  --scan-out "$tmp/out/binddemo.vxbind.json" >/dev/null

grep -q '"cpp": "binddemo::add"' "$tmp/out/binddemo.vxbind.json"
grep -q '"name": "a"' "$tmp/out/binddemo.vxbind.json"
grep -q '"type": "int"' "$tmp/out/binddemo.vxbind.json"
grep -q '"net"' "$tmp/out/binddemo.vxbind.json"

grep -q 'extern fn add(a: int, b: int): int;' "$tmp/out/binddemo_vxbind.vx"
grep -q 'extern fn scale(bits: int, count: int): int;' "$tmp/out/binddemo_vxbind.vx"
grep -q 'extern fn ping(url: string): string;' "$tmp/out/binddemo_vxbind.vx"
grep -q 'if (!ctx.allow_net)' "$tmp/out/binddemo_vxbind.cpp"

"$cxx" -std=c++17 -Wall -Wextra -Werror \
  -I "$src_dir" -I "$tmp" \
  -c "$tmp/out/binddemo_vxbind.cpp" -o "$tmp/out/binddemo_vxbind.o"

# a manifest can use every supported abi type and stack capabilities. the
# generated c++ must still compile clean, so this catches codegen typos.
cat >"$tmp/alltypes.hpp" <<'HPP'
#pragma once
#include <cstdint>
#include <string>
namespace alltypes {
void poke(std::int64_t handle, double scale, bool loud,
          const std::string& payload);
double rescale(double value);
}
HPP

cat >"$tmp/alltypes.vxbind.json" <<'JSON'
{
  "module": "alltypes",
  "header": "alltypes.hpp",
  "functions": [
    {
      "name": "poke",
      "cpp": "alltypes::poke",
      "virex": "alltypes_poke",
      "params": ["handle", "float", "bool", "bytes"],
      "return": "void",
      "caps": ["fs_write", "process", "env"]
    },
    {
      "name": "rescale",
      "cpp": "alltypes::rescale",
      "virex": "alltypes_rescale",
      "params": ["float"],
      "return": "float"
    }
  ]
}
JSON

"$virex" bind "$tmp/alltypes.vxbind.json" \
  --out-dir "$tmp/out_types" >/dev/null

grep -q 'extern fn alltypes_poke(arg0: int, arg1: float, arg2: bool, arg3: string);' \
  "$tmp/out_types/alltypes_vxbind.vx"
grep -q 'extern fn alltypes_rescale(arg0: float): float;' \
  "$tmp/out_types/alltypes_vxbind.vx"
grep -q 'is_real_value' "$tmp/out_types/alltypes_vxbind.cpp"
grep -q 'make_real_value' "$tmp/out_types/alltypes_vxbind.cpp"
grep -q 'if (!ctx.allow_fs_write)' "$tmp/out_types/alltypes_vxbind.cpp"
grep -q 'if (!ctx.allow_process)' "$tmp/out_types/alltypes_vxbind.cpp"
grep -q 'if (!ctx.allow_env)' "$tmp/out_types/alltypes_vxbind.cpp"

"$cxx" -std=c++17 -Wall -Wextra -Werror \
  -I "$src_dir" -I "$tmp" \
  -c "$tmp/out_types/alltypes_vxbind.cpp" -o "$tmp/out_types/alltypes_vxbind.o"

echo "bind smoke ok"
