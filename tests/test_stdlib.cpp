#include "test_harness.h"

#include "common/error.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "gc/objects/object.h"
#include "stdlib/builtins.h"

#include <cstdint>
#include <sstream>
#include <string>

namespace {

using namespace virex;

value make_string(heap& h, const std::string& s) {
    return make_obj(h.alloc_string(s.data(), s.size()));
}

template <typename fn>
bool throws_vm(fn f) {
    try {
        f();
    } catch (const vm_error&) {
        return true;
    }
    return false;
}

std::string text_of(heap& h, value v) {
    return format_value(v, h, 0);
}

}
// not  necessary
void test_stdlib() {
    heap h(1 << 20);

    require_eq(int_of(builtin_add(make_int(2), make_int(3), h, 0)), 5, "add ints");
    require_eq(int_of(builtin_add(make_int(-7), make_int(4), h, 0)), -3, "add negatives");

    value ab = make_string(h, "ab");
    value cd = make_string(h, "cd");
    value joined = builtin_add(ab, cd, h, 0);
    require(text_of(h, joined) == "\"abcd\"", "add concatenates strings");
    require(value_equal(joined, make_string(h, "abcd"), h), "string equality structural");
    require(!value_equal(joined, ab, h), "different strings are unequal");
    require(throws_vm([&] { builtin_add(ab, make_int(1), h, 0); }), "add rejects mixed");

    require_str(text_of(h, builtin_str_concat(ab, make_string(h, ""), h, 0)), "\"ab\"",
                "concat with empty");
    require_str(text_of(h, builtin_slice(make_string(h, "abcdef"), make_int(1),
                                             make_int(4), h, 0)),
                "\"bcd\"", "slice middle");
    require_str(text_of(h, builtin_slice(make_string(h, "abcdef"), make_int(0),
                                             make_int(6), h, 0)),
                "\"abcdef\"", "slice full");
    require_str(text_of(h, builtin_slice(make_string(h, "abcdef"), make_int(3),
                                             make_int(3), h, 0)),
                "\"\"", "slice empty range");
    require(throws_vm([&] {
                builtin_slice(make_string(h, "abc"), make_int(2), make_int(4), h, 0);
            }),
            "slice past end rejected");
    require(throws_vm([&] {
                builtin_slice(make_string(h, "abc"), make_int(2), make_int(1), h, 0);
            }),
            "reversed slice rejected");

    require_eq(int_of(builtin_str_find(make_string(h, "hello"), make_string(h, "ll"), h, 0)),
               2, "find present");
    require_eq(int_of(builtin_str_find(make_string(h, "hello"), make_string(h, "zz"), h, 0)),
               -1, "find missing");
    require_eq(int_of(builtin_str_find(make_string(h, "hello"), make_string(h, ""), h, 0)),
               0, "find empty");

    require_str(text_of(h, builtin_to_string(make_int(-12), h, 0)), "\"-12\"",
                "to string int");
    require_str(text_of(h, builtin_to_string(null_value, h, 0)), "\"null\"",
                "to string null");
    require_eq(builtin_to_string(ab, h, 0), ab, "to string keeps strings");
    require_str(text_of(h, builtin_to_string(make_string(h, "hi"), h, 0)), "\"hi\"",
                "to string string");

    require_eq(int_of(builtin_to_int(make_string(h, "42"), h, 0)), 42, "to int");
    require_eq(int_of(builtin_to_int(make_string(h, "-7"), h, 0)), -7, "to int negative");
    require_eq(int_of(builtin_to_int(make_string(h, "+5"), h, 0)), 5, "to int plus");
    require_eq(int_of(builtin_to_int(make_string(h, "0"), h, 0)), 0, "to int zero");
    require_eq(int_of(builtin_to_int(null_value, h, 0)), 0, "to int null");
    require_eq(int_of(builtin_to_int(make_int(9), h, 0)), 9, "to int identity");
    require(throws_vm([&] { builtin_to_int(make_string(h, "12x"), h, 0); }),
            "to int rejects junk");
    require(throws_vm([&] { builtin_to_int(make_string(h, ""), h, 0); }),
            "to int rejects empty");
    require(throws_vm([&] { builtin_to_int(make_string(h, "-"), h, 0); }),
            "to int rejects sign only");
    require_eq(int_of(builtin_to_int(make_string(h, "4611686018427387903"), h, 0)),
               4611686018427387903LL, "to int max");
    require_eq(int_of(builtin_to_int(make_string(h, "-4611686018427387904"), h, 0)),
               -4611686018427387904LL, "to int min");
    require(throws_vm([&] {
                builtin_to_int(make_string(h, "4611686018427387904"), h, 0);
            }),
            "to int overflow rejected");
    require(throws_vm([&] {
                builtin_to_int(make_string(h, "-4611686018427387905"), h, 0);
            }),
            "to int underflow rejected");

    require_eq(int_of(builtin_len(make_string(h, "hello"), h, 0)), 5, "len string");

    value xs = make_obj(h.alloc_list(3));
    object_header* ox = h.object_of(xs);
    list_data(ox)[0] = make_int(10);
    list_data(ox)[1] = make_int(20);
    list_data(ox)[2] = make_int(30);

    require_eq(int_of(builtin_len(xs, h, 0)), 3, "len list");
    require_eq(int_of(builtin_load_index(xs, make_int(1), h, 0)), 20, "load list index");
    require_eq(int_of(builtin_load_index(make_string(h, "Az"), make_int(0), h, 0)), 'A',
               "load string byte");
    require(throws_vm([&] { builtin_load_index(xs, make_int(3), h, 0); }),
            "list index out of range");
    require(throws_vm([&] { builtin_load_index(xs, make_int(-1), h, 0); }),
            "negative index");
    require(throws_vm([&] { builtin_load_index(make_int(5), make_int(1), h, 0); }),
            "index on non object");

    builtin_store_index(xs, make_int(0), make_int(99), h, 0);
    require_eq(int_of(builtin_load_index(xs, make_int(0), h, 0)), 99, "store list index");
    require(throws_vm([&] { builtin_store_index(xs, make_int(5), make_int(1), h, 0); }),
            "store out of range");
    require(throws_vm([&] {
                builtin_store_index(make_string(h, "abc"), make_int(0), make_int(1), h, 0);
            }),
            "store into a string rejected");

    value amap = make_obj(h.alloc_map());
    builtin_store_index(amap, make_string(h, "name"), make_int(7), h, 0);
    builtin_store_index(amap, make_int(4), make_int(9), h, 0);
    require_eq(int_of(builtin_load_index(amap, make_string(h, "name"), h, 0)), 7,
               "store map index with a string key");
    require_eq(int_of(builtin_load_index(amap, make_int(4), h, 0)), 9,
               "store map index with an int key");
    require(is_null(builtin_load_index(amap, make_string(h, "missing"), h, 0)),
            "missing map index reads null");
    require_eq(int_of(builtin_map_len(amap, h, 0)), 2,
               "map index writes count as map entries");

    value list2 = make_obj(h.alloc_list(0));
    builtin_list_push(list2, make_int(1), h, 0);
    builtin_list_push(list2, make_int(2), h, 0);
    builtin_list_push(list2, make_int(3), h, 0);
    require_eq(int_of(builtin_len(list2, h, 0)), 3, "push grows list");
    require_eq(int_of(builtin_list_pop(list2, h, 0)), 3, "pop returns last");
    require_eq(int_of(builtin_len(list2, h, 0)), 2, "pop shrinks list");
    builtin_list_insert(list2, make_int(1), make_int(9), h, 0);
    require_eq(int_of(builtin_load_index(list2, make_int(1), h, 0)), 9, "insert middle");
    require_eq(int_of(builtin_list_remove(list2, make_int(0), h, 0)), 1, "remove first");
    require_eq(int_of(builtin_len(list2, h, 0)), 2, "remove shrinks list");
    require(throws_vm([&] { builtin_list_pop(make_obj(h.alloc_list(0)), h, 0); }),
            "pop empty rejected");
    require(throws_vm([&] { builtin_list_insert(list2, make_int(99), make_int(0), h, 0); }),
            "insert out of range rejected");
    require(throws_vm([&] { builtin_list_remove(list2, make_int(99), h, 0); }),
            "remove out of range rejected");

    require_eq(value_compare(make_int(1), make_int(2), h, 0), -1, "compare ints less");
    require_eq(value_compare(make_int(2), make_int(2), h, 0), 0, "compare ints equal");
    require_eq(value_compare(make_int(3), make_int(2), h, 0), 1, "compare ints greater");
    require_eq(value_compare(make_string(h, "abc"), make_string(h, "abd"), h, 0), -1,
               "compare strings");
    require_eq(value_compare(make_string(h, "abc"), make_string(h, "ab"), h, 0), 1,
               "compare string lengths");
    require(throws_vm([&] { value_compare(ab, make_int(1), h, 0); }),
            "compare mixed rejected");

    value nested = make_obj(h.alloc_list(3));
    object_header* on = h.object_of(nested);
    list_data(on)[0] = make_int(1);
    list_data(on)[1] = make_string(h, "x");
    value inner = make_obj(h.alloc_list(1));
    list_data(h.object_of(inner))[0] = make_int(2);
    list_data(on)[2] = inner;
    require_str(text_of(h, nested), "[1, \"x\", [2]]", "nested format");
    require_str(text_of(h, make_string(h, "a\nb")), "\"a\\nb\"", "escaped format");

    require(h.validate(), "heap valid after stdlib calls");
}
