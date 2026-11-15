#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_geo() {
    require_str(native_test::eval_output(R"VX(fn main() {
    let d = geo_distance(51.5074, -0.1276, 48.8566, 2.3522);
    println(d > 343000.0);
    println(d < 344000.0);
    println(geo_distance(0, 0, 0, 0) < 0.001);
    println(geo_distance(0, 0, 0, 1, 6371000.0) > 111000.0);
    println(geo_distance(0, 0, 0, 1, 6371000.0) < 111400.0);
    println(geo_valid(90, 180));
    println(geo_valid(91, 0));
    println(geo_valid(0, -181));

    let b1 = geo_bearing(51.5074, -0.1276, 48.8566, 2.3522);
    println(b1 > 140.0);
    println(b1 < 160.0);
    let b2 = geo_bearing(48.8566, 2.3522, 51.5074, -0.1276);
    println(b2 > 320.0);
    println(b2 < 340.0);
    println(geo_bearing(0, 0, 0, 10) > 89.9);
    println(geo_bearing(0, 0, 0, 10) < 90.1);
    println(geo_bearing(0, 0, 10, 0) < 0.1);

    let p = geo_destination(51.5, -0.12, 45, 5000);
    let back = geo_distance(51.5, -0.12, get(p, "lat"), get(p, "lon"));
    println(back > 4999.0);
    println(back < 5001.0);
    let heading = geo_bearing(51.5, -0.12, get(p, "lat"), get(p, "lon"));
    println(heading > 44.9);
    println(heading < 45.1);
    let zero = geo_destination(10, 20, 0, 0);
    println(geo_distance(10, 20, get(zero, "lat"), get(zero, "lon")) < 0.001);

    let m = geo_midpoint(0, 0, 0, 10);
    println(get(m, "lat") > -0.001);
    println(get(m, "lat") < 0.001);
    println(get(m, "lon") > 4.999);
    println(get(m, "lon") < 5.001);

    let box = geo_bounding_box(0, 0, 111194.9);
    println(get(box, "min_lat") > -1.01);
    println(get(box, "min_lat") < -0.99);
    println(get(box, "max_lat") > 0.99);
    println(get(box, "max_lat") < 1.01);
    println(get(box, "min_lon") > -1.01);
    println(get(box, "min_lon") < -0.99);
    println(get(box, "max_lon") > 0.99);
    println(get(box, "max_lon") < 1.01);
    println(get(box, "wrap"));
    let seam = geo_bounding_box(0, 179.5, 111194.9);
    println(get(seam, "wrap"));
    println(get(seam, "min_lon") > 178.4);
    println(get(seam, "max_lon") < -179.4);
    let pole = geo_bounding_box(89.9, 0, 200000);
    println(get(pole, "max_lat") > 89.999);
    println(get(pole, "min_lon") == -180.0);
    println(get(pole, "max_lon") == 180.0);

    println(geo_geohash_encode(57.64911, 10.40744, 11));
    println(geo_geohash_encode(57.64911, 10.40744, 5));
    println(geo_geohash_encode(57.64911, 10.40744));
    let cell = geo_geohash_decode("u4pruydqqvj");
    println(get(cell, "precision"));
    println(get(cell, "lat") > 57.64911);
    println(get(cell, "lat") < 57.64912);
    println(get(cell, "lon") > 10.40743);
    println(get(cell, "lon") < 10.40745);
    println(get(cell, "error_lat") > 0.0);
    println(get(cell, "error_lon") > 0.0);
    let area = geo_geohash_bbox("u4pru");
    let spot = geo_geohash_decode("u4pru");
    println(get(area, "precision"));
    println(get(area, "min_lat") < get(spot, "lat"));
    println(get(area, "max_lat") > get(spot, "lat"));
    println(get(area, "min_lon") < get(spot, "lon"));
    println(get(area, "max_lon") > get(spot, "lon"));
    let neighbours = geo_geohash_neighbors("u4pru");
    println(get(neighbours, "center"));
    println(len(get(neighbours, "n")) == 5);
    println(get(neighbours, "n") != get(neighbours, "center"));
    println(get(geo_geohash_decode(get(neighbours, "n")), "lat") > get(spot, "lat"));
    println(get(geo_geohash_decode(get(neighbours, "s")), "lat") < get(spot, "lat"));
    println(get(geo_geohash_decode(get(neighbours, "e")), "lon") > get(spot, "lon"));
    println(get(geo_geohash_decode(get(neighbours, "w")), "lon") < get(spot, "lon"));
    println(get(geo_geohash_decode("U4PRUYDQQVJ"), "lat") > 57.64911);
}
)VX"),
                "1\n1\n1\n1\n1\n1\n0\n0\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n0\n1\n1\n1\n1\n1\n1\nu4pruydqqvj\nu4pru\nu4pruydqqvj8\n11\n1\n1\n1\n1\n1\n1\n5\n1\n1\n1\n1\nu4pru\n1\n1\n1\n1\n1\n1\n1\n",
                "distances, bearings, points, boxes and geohash cells agree");

    require(native_test::run_fails("fn main() { geo_distance(91, 0, 0, 0); }\n"),
            "latitude outside the range raises");
    require(native_test::run_fails("fn main() { geo_distance(0, 181, 0, 0); }\n"),
            "longitude outside the range raises");
    require(native_test::run_fails("fn main() { geo_distance(0, 0, 0, 1, 0.0); }\n"),
            "a zero radius raises");
    require(native_test::run_fails("fn main() { geo_distance(0, 0, 0, 1, -5.0); }\n"),
            "a negative radius raises");
    require(native_test::run_fails("fn main() { geo_bearing(0, 0, 95, 0); }\n"),
            "bearing validates its latitude");
    require(native_test::run_fails("fn main() { geo_destination(0, 0, 45, -1); }\n"),
            "a negative travel distance raises");
    require(native_test::run_fails("fn main() { geo_destination(0, 0, 45, 10, 0.0); }\n"),
            "destination validates the radius");
    require(native_test::run_fails("fn main() { geo_bounding_box(0, 0, -1); }\n"),
            "a negative box radius raises");
    require(native_test::run_fails("fn main() { geo_bounding_box(0, 0, 10, 0.0); }\n"),
            "bounding box validates the radius");
    require(native_test::run_fails("fn main() { geo_valid(\"x\", 0); }\n"),
            "geo_valid expects numbers");
    require(native_test::run_fails("fn main() { geo_geohash_encode(57.6, 10.4, 0); }\n"),
            "precision zero raises");
    require(native_test::run_fails("fn main() { geo_geohash_encode(57.6, 10.4, 13); }\n"),
            "precision above twelve raises");
    require(native_test::run_fails("fn main() { geo_geohash_encode(95, 10.4); }\n"),
            "geohash encoding validates latitude");
    require(native_test::run_fails("fn main() { geo_geohash_decode(\"\"); }\n"),
            "an empty geohash raises");
    require(native_test::run_fails("fn main() { geo_geohash_decode(\"u4!\"); }\n"),
            "an invalid geohash character raises");
    require(native_test::run_fails("fn main() { geo_geohash_decode(\"u4pruydqqvj89\"); }\n"),
            "a hash longer than twelve raises");
    require(native_test::run_fails("fn main() { geo_geohash_bbox(\"u4!\"); }\n"),
            "bbox rejects an invalid hash");
    require(native_test::run_fails("fn main() { geo_geohash_neighbors(\"\"); }\n"),
            "neighbors reject an empty hash");
    require(native_test::run_fails("fn main() { geo_geohash_encode(\"x\", 10.4); }\n"),
            "encoding expects numbers");
}
