# phonetic

pure-virex soundex codes and edit distance. import with
`--include stdlib/phonetic/src` and `import "phonetic.vx";`.

soundex keeps the first letter, maps later letters to digits and pads the
result to four characters. levenshtein uses two rows of integers, so it only
needs space proportional to the shorter string.

## functions

- `ph_soundex(text)` returns a four character code, or `0000` for no letters.
- `ph_levenshtein(left, right)` counts insert, delete and replace edits.
- `ph_same_sound(left, right)` compares two soundex codes and returns `1` or
  `0`.

## limits

letters are compared one byte at a time, so this is exact for ascii text only.
soundex is a rough index and does not model pronunciation rules beyond the
usual letter groups.
