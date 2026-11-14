#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"

#include <string>

void test_gc() {
    using namespace virex;

    heap h(1 << 20);
    object_header* list = h.alloc_list(2);
    object_header* str = h.alloc_string("abc", 3);
    value list_v = make_obj(list);
    list_data(list)[0] = make_int(5);
    list_data(list)[1] = make_obj(str);
    require_eq(static_cast<std::int64_t>(h.live_objects()), 2, "allocated two");

    // the list is the only root; the string survives because the list still points at it
    value roots[] = {list_v};
    h.collect(roots, 1, nullptr, 0);
    require_eq(static_cast<std::int64_t>(h.live_objects()), 2, "nested object stays");
    require_eq(int_of(list_data(list)[0]), 5, "list value survives");

    // no roots at all, so the sweep should take everything
    h.collect(nullptr, 0, nullptr, 0);
    require_eq(static_cast<std::int64_t>(h.live_objects()), 0, "empty heap");

    std::string src =
        ".function main 0 2\n"
        "  push 0\n"
        "  store_local 0\n"
        "loop:\n"
        "  load_local 0\n"
        "  push 500\n"
        "  lt\n"
        "  jz done\n"
        "  push 1\n"
        "  new_list 1\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 1\n"
        "  add\n"
        "  store_local 0\n"
        "  jmp loop\n"
        "done:\n"
        "  gc\n"
        "  push 9\n"
        "  push 10\n"
        "  new_list 2\n"
        "  ret\n";

    program p = assemble(src, "gc");
    heap h2(65536);
    vm_options o;
    o.gc_threshold = 512;
    o.jit = true;
    o.hot_threshold = 8;
    vm m(p, h2, o);
    value result = m.run();
    require(is_obj(result), "list result");
    object_header* r = h2.object_of(result);
    require(r != nullptr && r->length == 2, "result list");
    require_eq(int_of(list_data(r)[0]), 9, "result item 0");
    require_eq(int_of(list_data(r)[1]), 10, "result item 1");
    require_eq(static_cast<std::int64_t>(h2.live_objects()), 1, "gc cleaned churn");

    // the only reference to the string lives in the caller frame, which is what a lazy scan would miss
    std::string frames =
        ".function main 0 0\n"
        "  push_string \"keepme\"\n"
        "  call child 1\n"
        "  ret\n"
        ".function child 1 0\n"
        "  gc\n"
        "  load_local 0\n"
        "  len\n"
        "  ret\n";
    program fp = assemble(frames, "frames");
    heap h3(65536);
    vm_options fo;
    fo.gc_threshold = 512;
    vm fm(fp, h3, fo);
    require_eq(int_of(fm.run()), 6, "root in caller frame");
}
