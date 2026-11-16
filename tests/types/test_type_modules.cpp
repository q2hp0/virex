#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/module.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using namespace virex;

struct temp_dir {
    fs::path path;

    temp_dir() {
        static int counter = 0;
        path = fs::temp_directory_path() /
               ("virex_types_" + std::to_string(::getpid()) + "_" +
                std::to_string(counter++));
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path, ec);
    }

    ~temp_dir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }

    fs::path write(const std::string& name, const std::string& text) {
        fs::path file = path / name;
        std::ofstream out(file, std::ios::binary);
        out << text;
        return file;
    }
};

std::string run_file(const fs::path& entry) {
    program p = compile_module_file(entry.string());
    heap h(2 << 20);
    std::ostringstream out;
    vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    vm m(p, h, o);
    m.run();
    return out.str();
}

vm_error run_error(const fs::path& entry) {
    try {
        (void)run_file(entry);
    } catch (const vm_error& e) {
        return e;
    }
    throw std::runtime_error("expected the module to fail");
}

bool compile_fails(const fs::path& entry) {
    try {
        (void)compile_module_file(entry.string());
    } catch (const lang_error&) {
        return true;
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

}

void test_type_modules() {
    temp_dir tmp;

    tmp.write("shapes.vx",
              "interface Shape { fn area(self): real; }\n"
              "type Circle implements Shape { radius: real, }\n"
              "fn Circle.area(self): real {\n"
              "  return 3.0 * self.radius * self.radius;\n"
              "}\n"
              "fn make(r: real): Circle { return Circle(r); }\n");

    fs::path ok = tmp.write("ok.vx",
                            "import \"shapes.vx\";\n"
                            "fn total(s: Shape): real { return s.area(); }\n"
                            "fn main() {\n"
                            "  let c = make(2.0);\n"
                            "  println(total(c));\n"
                            "  println(c.radius);\n"
                            "}\n");
    require_str(run_file(ok), "12.0\n2.0\n",
                "imported interface annotation sees the imported record");

    tmp.write("plain.vx",
              "type Point { x: int, y: int, }\n"
              "fn shift(p: Point, by: int): Point {\n"
              "  p.x += by;\n"
              "  p.y += by;\n"
              "  return p;\n"
              "}\n");

    fs::path typed = tmp.write("typed.vx",
                               "import \"plain.vx\";\n"
                               "fn main() {\n"
                               "  let p = Point(1, 2);\n"
                               "  let q = shift(p, 3);\n"
                               "  println(q.x + q.y);\n"
                               "}\n");
    require_str(run_file(typed), "9\n",
                "imported record annotations and constructors work");

    fs::path bad_field = tmp.write("bad_field.vx",
                                   "import \"plain.vx\";\n"
                                   "fn main() {\n"
                                   "  let p = Point(\"no\", 2);\n"
                                   "  println(p.x);\n"
                                   "}\n");
    vm_error field = run_error(bad_field);
    require_str(field.name, "new_struct",
                "imported field descriptor is enforced at construction");

    fs::path bad_param = tmp.write("bad_param.vx",
                                   "import \"plain.vx\";\n"
                                   "fn main() {\n"
                                   "  let q = shift(Point(1, 2), \"no\");\n"
                                   "  println(q.x);\n"
                                   "}\n");
    vm_error param = run_error(bad_param);
    require_str(param.name, "check_type",
                "imported function annotation is enforced");

    tmp.write("contracts.vx",
              "interface Named { fn name(self): string; }\n");

    fs::path conforms = tmp.write("conforms.vx",
                                  "import \"contracts.vx\";\n"
                                  "type User implements Named { id: int, }\n"
                                  "fn User.name(self): string { return \"user\"; }\n"
                                  "fn describe(n: Named): string { return n.name(); }\n"
                                  "fn main() { println(describe(User(1))); }\n");
    require_str(run_file(conforms), "user\n",
                "a local record implements an imported interface");

    fs::path missing = tmp.write("missing.vx",
                                 "import \"contracts.vx\";\n"
                                 "type User implements Named { id: int, }\n"
                                 "fn main() { println(User(1).id); }\n");
    require(compile_fails(missing),
            "imported interface conformance is checked");

    fs::path foreign = tmp.write("foreign.vx",
                                 "import \"shapes.vx\";\n"
                                 "type Dot { x: int, }\n"
                                 "fn main() { println(Dot(1).x); }\n");
    require_str(run_file(foreign), "1\n",
                "a record without an implements clause is still legal");

    fs::path wrong = tmp.write("wrong.vx",
                               "import \"shapes.vx\";\n"
                               "fn total(s: Shape): real { return s.area(); }\n"
                               "type Dot { x: int, }\n"
                               "fn main() { println(total(Dot(1))); }\n");
    vm_error structural = run_error(wrong);
    require_str(structural.name, "check_type",
                "imported interface is checked structurally at run time");
}
