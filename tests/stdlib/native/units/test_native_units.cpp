#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_units() {
    require_str(native_test::eval_output(R"VX(fn main() {
    let cats = units_categories();
    println(len(cats));
    println(cats[0]);
    println(cats[12]);
    println(len(units_names("length")));
    println(join(units_names("mass"), " "));
    println(join(units_names("temperature"), " "));
    println(join(units_names("angle"), " "));
    println(units_category("mph"));
    println(units_category("Miles"));
    println(units_category("nope") == null);
    println(units_compatible("m", "ft"));
    println(units_compatible("m", "s"));
    println(units_compatible("m", "nope"));

    let mi = units_convert(1, "mi", "m");
    println(mi > 1609.34);
    println(mi < 1609.35);
    let mph = units_convert(100, "kmh", "mph");
    println(mph > 62.13);
    println(mph < 62.14);
    let f = units_convert(0, "c", "f");
    println(f > 31.99);
    println(f < 32.01);
    let k = units_convert(100, "c", "k");
    println(k > 373.14);
    println(k < 373.16);
    let c = units_convert(273.15, "k", "c");
    println(c > -0.01);
    println(c < 0.01);
    let gib = units_convert(1, "gib", "byte");
    println(gib > 1073741823.0);
    println(gib < 1073741825.0);
    let gal = units_convert(1, "gal", "l");
    println(gal > 3.785);
    println(gal < 3.786);
    let acre = units_convert(1, "acre", "m2");
    println(acre > 4046.8);
    println(acre < 4046.9);
    let hp = units_convert(1, "hp", "w");
    println(hp > 745.6);
    println(hp < 745.8);
    let psi = units_convert(1, "atm", "psi");
    println(psi > 14.69);
    println(psi < 14.70);
    let joules = units_convert(1, "kwh", "j");
    println(joules > 3599999.0);
    println(joules < 3600001.0);
    let radians = units_convert(180, "deg", "rad");
    println(radians > 3.14159);
    println(radians < 3.14160);
    let hertz = units_convert(1, "ghz", "hz");
    println(hertz > 999999999.0);
    println(hertz < 1000000001.0);
    let seconds = units_convert(1, "week", "s");
    println(seconds > 604799.0);
    println(seconds < 604801.0);
    let kg = units_convert(1, "pounds", "kg");
    println(kg > 0.4535);
    println(kg < 0.4536);
    let miles = units_convert(1, "Kilometers", "Miles");
    println(miles > 0.6213);
    println(miles < 0.6214);
    let ml = units_convert(1, "fl oz", "ml");
    println(ml > 29.57);
    println(ml < 29.58);

    let all = units_convert_all(1, "km");
    println(maplen(all));
    println(get(all, "m") > 999.9);
    println(get(all, "m") < 1000.1);
    println(maplen(units_convert_all(100, "c")));

    let feet = units_describe("ft");
    println(get(feet, "name"));
    println(get(feet, "category"));
    println(get(feet, "factor") > 0.3047);
    println(get(feet, "factor") < 0.3049);
    println(get(feet, "offset"));
    let fahrenheit = units_describe("fahrenheit");
    println(get(fahrenheit, "name"));
    println(get(fahrenheit, "category"));
    println(get(fahrenheit, "offset") < -17.7);
    let kelvin = units_describe("k");
    println(get(kelvin, "offset") < -273.1);
}
)VX"),
                "13\nlength\nfrequency\n11\nmg g kg t oz lb st\nc f k\ndeg rad grad turn\nspeed\nlength\n1\n1\n0\n0\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n11\n1\n1\n3\nft\nlength\n1\n1\n0.0\nf\ntemperature\n1\n1\n",
                "every category converts and reports its units");

    require(native_test::run_fails("fn main() { units_convert(1, \"widget\", \"m\"); }\n"),
            "an unknown source unit raises");
    require(native_test::run_fails("fn main() { units_convert(1, \"m\", \"widget\"); }\n"),
            "an unknown target unit raises");
    require(native_test::run_fails("fn main() { units_convert(1, \"m\", \"s\"); }\n"),
            "units from different categories raise");
    require(native_test::run_fails("fn main() { units_convert(\"x\", \"m\", \"ft\"); }\n"),
            "conversion expects a number");
    require(native_test::run_fails("fn main() { units_convert(1, 2, \"m\"); }\n"),
            "conversion expects text unit names");
    require(native_test::run_fails("fn main() { units_convert_all(1, \"widget\"); }\n"),
            "convert_all rejects an unknown unit");
    require(native_test::run_fails("fn main() { units_names(\"widget\"); }\n"),
            "names rejects an unknown category");
    require(native_test::run_fails("fn main() { units_names(1); }\n"),
            "names expects a category name");
    require(native_test::run_fails("fn main() { units_describe(\"widget\"); }\n"),
            "describe rejects an unknown unit");
    require(native_test::run_fails("fn main() { units_describe(1); }\n"),
            "describe expects a unit name");
    require(native_test::run_fails("fn main() { units_category(1); }\n"),
            "category expects a unit name");
    require(native_test::run_fails("fn main() { units_compatible(1, \"m\"); }\n"),
            "compatible expects unit names");
}
