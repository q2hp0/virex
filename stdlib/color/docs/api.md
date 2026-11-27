# color

pure-virex color recipes over the existing color natives. import with
`--include stdlib/color/src` and `import "color.vx";`.

a color is a map with `r`, `g`, `b` and `a` channels. hex strings are accepted
by any native that takes a color, so the wrappers here work with either form.

## functions

- `color_parse_hex(text)` parses a hex string into a channel map.
- `color_make_rgb(r, g, b)` builds a channel map.
- `color_to_hex(value)` and `color_to_hex_alpha(value)` render hex strings.
- `color_to_hsl(value)` and `color_make_hsl(h, s, l)` convert spaces.
- `color_mix(a, b, amount)` blends two colors.
- `color_lighten_by`, `color_darken_by` and `color_inverted` adjust a color.
- `color_brightness(value)` and `color_contrast_ratio(a, b)` measure contrast.
- `color_channel(value, name)` plus `color_red`, `color_green`, `color_blue`
  and `color_alpha` read channels.
- `color_is_dark(value)` and `color_readable_text(background)` help with text
  on colored surfaces.

## limits

hue is in degrees and saturation/lightness are percentages. the native hsl
conversion rounds channels to integers, so a round trip may not preserve the
exact original hex string.
