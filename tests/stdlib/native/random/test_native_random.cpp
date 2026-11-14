#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_random() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  random_seed(7);
  let first = [random_int(0, 1000000), random_int(0, 1000000), random_int(0, 1000000)];
  random_seed(7);
  let second = [random_int(0, 1000000), random_int(0, 1000000), random_int(0, 1000000)];
  random_seed(9);
  let third = [random_int(0, 1000000), random_int(0, 1000000), random_int(0, 1000000)];
  println(deep_equal(first, second));
  println(deep_equal(first, third));

  let bounded = 1;
  for i in range(0, 40) {
    let v = random_int(-10, 10);
    if (v < -10 || v > 10) {
      bounded = 0;
    }
  }
  println(bounded);
  println(random_int(5, 5));

  let unit = random_real();
  println(unit >= 0 && unit < 1);
  let bit = random_bool();
  println(bit == 0 || bit == 1);
}
)VX"),
                "1\n0\n1\n5\n1\n1\n",
                "seeding is repeatable and ranges stay inside their bounds");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  random_seed(11);
  let shuffled = random_shuffle([5, 1, 4, 2, 3]);
  println(len(shuffled));
  println(deep_equal(sort(shuffled), [1, 2, 3, 4, 5]));

  let sample = random_sample([1, 2, 3, 4, 5], 3);
  println(len(sample));
  println(len(unique(sample)));
  println(random_choice([]) == null);
  println(random_choice([9]));
  println(random_normal(10, 0) == 10);
}
)VX"),
                "5\n1\n3\n3\n1\n9\n1\n",
                "shuffle, sample, choice and normal keep their contracts");

    require(native_test::run_fails(
                "fn main() { random_int(10, 1); }\n"),
            "random_int rejects an inverted range");
    require(native_test::run_fails(
                "fn main() { random_sample([1, 2], 3); }\n"),
            "random_sample rejects a count above the list length");
    require(native_test::run_fails(
                "fn main() { random_sample([1, 2], -1); }\n"),
            "random_sample rejects a negative count");
    require(native_test::run_fails(
                "fn main() { random_normal(0, -1); }\n"),
            "random_normal rejects a negative deviation");
    require(native_test::run_fails(
                "fn main() { random_shuffle(\"not a list\"); }\n"),
            "random_shuffle rejects a non list");
}
