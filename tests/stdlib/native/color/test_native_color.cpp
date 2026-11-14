#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_color() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(color_hex("#abc"));
  println(color_hex(color_parse("#1234"), 1));
  let red = color_parse("RED");
  println(get(red, "r"));
  println(get(red, "g"));
  println(get(red, "b"));
  println(get(red, "a"));
  println(color_hex(color_rgb(1, 2, 3)));
  println(color_hex(color_invert("#000")));
  println(color_hex(color_from_hsl(120, 100, 50)));
  println(color_hex(color_blend("#000000", "#ffffff", 0.5)));
  println(color_hex(color_lighten("#000000", 0.5)));
  println(color_hex(color_darken("#ffffff", 0.5)));
}
)VX"),
                "#aabbcc\n#11223344\n255\n0\n0\n255\n#010203\n#ffffff\n"
                "#00ff00\n#808080\n#808080\n#808080\n",
                "hex parsing, rgb, hsl, invert and blend agree");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let red = color_hsl("#ff0000");
  println(get(red, "h") == 0);
  println(get(red, "s") == 100);
  println(get(red, "l") == 50);
  let black = color_luminance("#000");
  let white = color_luminance("#fff");
  println(black == 0);
  println(white > 0.999 && white < 1.001);
  let ratio = color_contrast("#ffffff", "#000000");
  println(ratio > 20.99 && ratio < 21.01);
  println(color_hex(color_parse("transparent"), 1));
}
)VX"),
                "1\n1\n1\n1\n1\n1\n#00000000\n",
                "hsl fields, luminance and contrast use the right scales");

    require(native_test::run_fails("fn main() { color_parse(\"#12\"); }\n"),
            "color_parse rejects a short hex string");
    require(native_test::run_fails("fn main() { color_parse(\"notacolour\"); }\n"),
            "color_parse rejects an unknown name");
    require(native_test::run_fails("fn main() { color_rgb(0, 0, 256); }\n"),
            "color_rgb rejects a channel above 255");
    require(native_test::run_fails(
                "fn main() { color_from_hsl(0, 101, 50); }\n"),
            "color_from_hsl rejects saturation above 100");
    require(native_test::run_fails(
                "fn main() { color_blend(\"#000\", \"#fff\", 1.5); }\n"),
            "color_blend rejects an amount above one");
    require(native_test::run_fails(
                "fn main() { let c = map(); set(c, \"r\", 0); set(c, \"g\", 0); "
                "set(c, \"b\", 0); set(c, \"a\", 300); color_hex(c); }\n"),
            "a colour map rejects an alpha above 255");
}
