#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_fs() {
    require_eq(
        native_test::eval_int(
            "fn main() {\n"
            "  let dir = fs_temp_dir();\n"
            "  let file = dir + \"/a.txt\";\n"
            "  fs_write_bytes(file, \"hello\");\n"
            "  fs_append_bytes(file, \"!\");\n"
            "  fs_copy(file, dir + \"/b.txt\");\n"
            "  fs_rename(dir + \"/b.txt\", dir + \"/c.txt\");\n"
            "  fs_mkdir(dir + \"/sub\");\n"
            "  fs_mkdir_all(dir + \"/deep/nest\");\n"
            "  fs_write_bytes(dir + \"/sub/one.txt\", \"1\");\n"
            "  fs_copy_all(dir + \"/sub\", dir + \"/subcopy\");\n"
            "  fs_touch(dir + \"/empty\");\n"
            "  fs_symlink(file, dir + \"/link\");\n"
            "  fs_chmod(file, 420);\n"
            "  let info = fs_stat(file);\n"
            "  let names = fs_list(dir);\n"
            "  let tree = fs_walk(dir);\n"
            "  let body = fs_read_bytes(file);\n"
            "  let link = fs_readlink(dir + \"/link\");\n"
            "  let copied = fs_read_bytes(dir + \"/subcopy/one.txt\");\n"
            "  let real = fs_realpath(file);\n"
            "  let lstat_kind = get(fs_lstat(dir + \"/link\"), \"is_link\");\n"
            "  let ok = get(info, \"size\") == 6 && get(info, \"is_file\") == 1 &&\n"
            "           get(info, \"is_dir\") == 0 && names[0] == \"a.txt\" &&\n"
            "           len(names) >= 5 && len(tree) >= 5 && body == \"hello!\" &&\n"
            "           link == file && copied == \"1\" && index_of(real, \"a.txt\") >= 0 &&\n"
            "           lstat_kind == 1;\n"
            "  fs_remove(dir + \"/link\");\n"
            "  fs_remove(file);\n"
            "  fs_remove_all(dir);\n"
            "  return ok;\n"
            "}\n"),
        1, "tree operations survive a temp directory round trip");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let path = fs_temp_file();\n"
                   "  let empty = get(fs_stat(path), \"size\") == 0;\n"
                   "  fs_write_bytes(path, \"written\");\n"
                   "  let filled = fs_read_bytes(path) == \"written\";\n"
                   "  fs_remove(path);\n"
                   "  return empty && filled;\n"
                   "}\n"),
               1, "temp files start empty and stay writable");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let dir = fs_temp_dir();\n"
                   "  let file = dir + \"/move.txt\";\n"
                   "  fs_write_bytes(file, \"x\");\n"
                   "  let target = dir + \"/moved.txt\";\n"
                   "  fs_rename(file, target);\n"
                   "  let moved = fs_read_bytes(target) == \"x\";\n"
                   "  fs_remove_all(dir);\n"
                   "  return moved;\n"
                   "}\n"),
               1, "rename keeps the contents");

    require(native_test::run_fails(
                "fn main() { fs_stat(\"/definitely/not/here/at/all\"); }\n"),
            "stat reports a missing path");
    require(native_test::run_fails("fn main() { fs_chmod(\".\", -1); }\n"),
            "chmod rejects a negative mode");
}
