#include "test_harness.h"

#include "collections/hash/value_hash.h"
#include "gc/heap/heap.h"

// trust me bro
void test_value_hash() {
    using namespace virex;

    heap h(1 << 20);

    // equal string contents must hash equally even as distinct objects
    object_header* a = h.alloc_string("hello", 5);
    object_header* b = h.alloc_string("hello", 5);
    object_header* c = h.alloc_string("world", 5);
    value va = make_obj(a);
    value vb = make_obj(b);
    value vc = make_obj(c);
    require_eq(hash_value(va), hash_value(vb), "equal strings hash equally");
    require(key_equal(va, vb, h), "equal strings compare equal");
    require(!key_equal(va, vc, h), "different strings compare unequal");
    require(hash_value(make_int(123)) == hash_value(make_int(123)),
            "equal ints hash equally");
    require(key_equal(make_int(3), make_int(3), h), "equal ints compare equal");
    require(!key_equal(make_int(3), make_int(4), h), "different ints compare unequal");
    require(key_equal(null_value, null_value, h), "null equals null");

    // lists compare by identity, not by contents
    object_header* l1 = h.alloc_list(0);
    object_header* l2 = h.alloc_list(0);
    require(key_equal(make_obj(l1), make_obj(l1), h), "list identity equals");
    require(!key_equal(make_obj(l1), make_obj(l2), h), "different lists differ");
    require(hash_value(make_obj(l1)) != hash_value(make_obj(l2)),
            "different object identities hash differently");

    // embedded zero bytes still separate keys by content
    object_header* z1 = h.alloc_string("a\0b", 3);
    object_header* z2 = h.alloc_string("a\0b", 3);
    object_header* z3 = h.alloc_string("a\0c", 3);
    require_eq(hash_value(make_obj(z1)), hash_value(make_obj(z2)),
               "embedded zero hash");
    require(!key_equal(make_obj(z1), make_obj(z3), h),
            "embedded zero compare");

    h.collect(nullptr, 0, nullptr, 0);
    require(h.validate(), "hash heap validates");
}
// cant explain rn
// somebody please fix this
