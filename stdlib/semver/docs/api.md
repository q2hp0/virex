# semver

pure-virex semantic version helpers over the existing native parser and
comparator. import with `--include stdlib/semver/src` and
`import "semver.vx";`.

## functions

- `ver_parse(text)` returns major, minor, patch, prerelease and build parts.
- `ver_string(value)` formats a parsed version map.
- `ver_valid(text)` checks whether a string is a semantic version.
- `ver_compare(a, b)` returns `-1`, `0` or `1`.
- `ver_eq`, `ver_lt`, `ver_le`, `ver_gt` and `ver_ge` wrap that comparison.
- `ver_major`, `ver_minor`, `ver_patch`, `ver_prerelease` and `ver_build` read
  fields after parsing.
- `ver_bump(value, part)` accepts `major`, `minor` or `patch`.
- `ver_next_major`, `ver_next_minor` and `ver_next_patch` are shortcuts.
- `ver_sort(values)` sorts a list of version strings.
- `ver_max(values)` and `ver_min(values)` scan a list.

## limits

comparison follows semantic version precedence, including prerelease rules.
build metadata is parsed but ignored by comparison. invalid strings make the
native parser throw, so call `ver_valid` first on untrusted input.
