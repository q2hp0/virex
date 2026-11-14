#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/error.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "gc/objects/object.h"
#include "interpreter/vm.h"

#include <cstdint>
#include <string>

namespace {

const char* churn_program =
    ".globals 1\n"
    ".function main 0 4\n"
    "  push 0\n"
    "  store_local 0\n"
    "  push 0\n"
    "  store_local 1\n"
    "  push 300\n"
    "  store_local 2\n"
    "loop:\n"
    "  load_local 0\n"
    "  load_local 2\n"
    "  lt\n"
    "  jz done\n"
    "  load_local 0\n"
    "  load_local 0\n"
    "  push 1\n"
    "  add\n"
    "  load_local 0\n"
    "  push 2\n"
    "  add\n"
    "  new_list 3\n"
    "  store_local 3\n"
    "  load_local 0\n"
    "  push 0\n"
    "  eq\n"
    "  jz skip_keep\n"
    "  load_local 3\n"
    "  store_global 0\n"
    "skip_keep:\n"
    "  load_local 0\n"
    "  to_string\n"
    "  pop\n"
    "  load_local 1\n"
    "  load_local 3\n"
    "  push 1\n"
    "  load_index\n"
    "  add\n"
    "  store_local 1\n"
    "  load_local 0\n"
    "  push 1\n"
    "  add\n"
    "  store_local 0\n"
    "  jmp loop\n"
    "done:\n"
    "  gc\n"
    "  load_local 1\n"
    "  ret\n";

}

// every allocation here is one collection away from a use-after-free if the roots are wrong
void test_gc_stress() {
    using namespace virex;

    program p = assemble(churn_program, "gcstress");
    heap h(1 << 20);
    vm_options o;
    o.jit = false;
    o.gc_stress = true;
    o.gc_threshold = 64;
    vm m(p, h, o);
    value result = m.run();
    require_eq(int_of(result), 45150, "gc stress result");
    require(m.stats().gc_collections > 0, "gc stress collected");
    require(h.validate(), "heap valid under gc stress");
    require(h.collections() > 0, "heap counted collections");
    require(h.live_objects() < 64, "gc reclaimed garbage");

    // the global set on the first iteration has to survive every collection
    require_eq(static_cast<std::int64_t>(m.globals().size()), 1, "one global");
    value kept = m.globals()[0];
    require(is_obj(kept), "kept global is an object");
    object_header* ok = h.object_of(kept);
    require(ok != nullptr && ok->kind == obj_kind::list, "kept global is a list");
    require_eq(ok->length, 3, "kept list length");
    require_eq(int_of(list_data(ok)[0]), 0, "kept list first");
    require_eq(int_of(list_data(ok)[2]), 2, "kept list last");

    // normal threshold mode must also finish with a consistent heap
    program p2 = assemble(churn_program, "gcstress2");
    heap h2(1 << 20);
    vm_options o2;
    o2.jit = true;
    o2.hot_threshold = 4;
    o2.gc_threshold = 128;
    vm m2(p2, h2, o2);
    require_eq(int_of(m2.run()), 45150, "gc threshold result");
    require(h2.validate(), "heap valid under normal gc");

    // unreachable objects get swept, the count should drop back down
    heap small(1 << 16);
    for (int i = 0; i < 200; ++i) {
        small.alloc_string("scratch", 7);
    }
    require_eq(static_cast<std::int64_t>(small.live_objects()), 200, "live before collect");
    small.collect(nullptr, 0, nullptr, 0);
    require_eq(static_cast<std::int64_t>(small.live_objects()), 0, "swept all garbage");
    require(small.validate(), "small heap valid");

    // reachable objects and their contents stay put
    heap kept_heap(1 << 16);
    value root = make_obj(kept_heap.alloc_list(2));
    object_header* list = kept_heap.object_of(root);
    value child = make_obj(kept_heap.alloc_string("child", 5));
    list_data(list)[0] = child;
    list_data(list)[1] = make_int(7);
    value roots[1] = {root};
    kept_heap.collect(roots, 1, nullptr, 0);
    require_eq(static_cast<std::int64_t>(kept_heap.live_objects()), 2,
               "root and child survive");
    require_eq(list_data(kept_heap.object_of(root))[0], child, "child pointer intact");
    require(kept_heap.validate(), "kept heap valid");

    // an exhausted heap reports allocation_error instead of crashing
    heap tiny(1 << 12);
    bool failed = false;
    try {
        tiny.alloc_list(1 << 20);
    } catch (const allocation_error&) {
        failed = true;
    }
    require(failed, "tiny heap rejects large list");
    require(tiny.validate(), "tiny heap still valid");
}
