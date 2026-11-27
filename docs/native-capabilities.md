# native capability matrix (security sandbox)

this doc maps native families to sandbox capability gates. it is a practical audit aid, not a formal proof. sandbox is capability gating, not full os isolation.

## gates

- `allow_fs_read` - file/dir reads, stat/list/glob/readlink/path resolution that touches fs
- `allow_fs_write` - file/dir writes, create/delete/rename/chmod/copy/mkdir/temp write paths
- `allow_net` - tcp/udp/unix sockets, dns-ish net helpers, http client/server, iface lookups
- `allow_process` - process spawn/exec/wait/kill
- `allow_env` - env vars, host/user/home/shell info, terminal env probes; some host-info natives are also gated here

cli: `--no-fs-read --no-fs-write --no-net --no-process --no-env --sandbox`

## observed coverage (code grep snapshot)

| family | read | write | net | process | env | notes |
|---|---:|---:|---:|---:|---:|---|
| `native.cpp` core fs/file | yes | yes | - | - | env() | `read_file/file_exists/dir_exists/file_size/list_dir` gated read; `write_file/append_file/remove_file` gated write; `env` gated env |
| `fs/*` | yes | yes | - | - | temp uses env for `TMPDIR` | fs ops gated; temp_dir/temp_file respect allow_env for tmp root selection |
| `path/*` | yes | yes | - | - | - | realpath/read/write-ish path ops gated where applicable |
| `glob/*` | yes | - | - | - | - | glob file listing gated by fs_read |
| `process/*` | - | - | - | yes | exec path/env use | process spawn gated; exec resolution can consult env |
| `net/*` | - | - | yes | - | - | tcp/udp/unix/options/iface gated |
| `http/*` | - | - | yes | - | - | http client/server gated |
| `term/*` | - | - | - | - | yes | color/tty env probes gated; `term_is_tty` returns 0 when env disabled |
| `sys/*` (partial) | some | some | - | - | yes | host info/env/cwd/chdir/which gated in hardened paths; audit still needed for every sys native |

## known gaps / caution

- this matrix is based on grep and spot checks, not a full line-by-line proof for every native.
- some natives may be harmless but still expose host info; when in doubt, gate conservatively.
- sandbox is not os isolation: no seccomp, no namespace/chroot jail, no full resource cgroup. a hostile native/c++ binding can still do damage if loaded.
- dynamic native registration (`register_native_entries`) means host integrations can add powerful natives; those integrations must enforce their own capability checks.
- `virex bind` manifests/annotations can declare `caps` (`fs_read`, `fs_write`, `net`, `process`, `env`); generated glue checks those gates. undeclared c++ code is not magically safe, so declare effects honestly.
- host clock reads (`time_now*`, `time_zone_offset`), `read_line`, stdout/stderr writes, `sleep_ms`, and `exit` have no dedicated capability flag; they stay available by design. treat sandbox output/timing as observable, not secret.
- resolver/service lookups (`getaddrinfo`, `getservbyname`, `getservbyport`) are gated by `allow_net`, but they can still read host resolver/service config. `allow_fs_read` is not separately enforced for those internal reads.
- `sys_chdir` is gated by `allow_fs_write`, but it changes process-wide cwd, so other natives and the host process can observe it. it is not a per-task sandbox root.
- `process_run` / `process_shell` are gated by `allow_process`; their internal path probing and `/dev/null` setup inherit that gate instead of requiring `allow_fs_read`.
- regex still lacks hard execution step/time budget; treat untrusted patterns as risky.

## testing

see `tests/test_sandbox.cpp` for regression tests and `tests/bind/smoke.sh` for generated-binding capability checks. add tests whenever a new gated native or capability behavior is introduced.
