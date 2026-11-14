#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_sys() {
    require_eq(
        native_test::eval_int(
            "fn main() {\n"
            "  let dir = fs_temp_dir();\n"
            "  let start = sys_cwd();\n"
            "  sys_chdir(dir);\n"
            "  let moved = fs_realpath(sys_cwd()) == fs_realpath(dir);\n"
            "  sys_chdir(start);\n"
            "  fs_remove_all(dir);\n"
            "  let back = fs_realpath(sys_cwd()) == fs_realpath(start);\n"
            "  let info = sys_uname();\n"
            "  return moved && back && get(info, \"sysname\") != \"\" &&\n"
            "         get(info, \"machine\") != \"\" && sys_hostname() != \"\" &&\n"
            "         sys_pid() > 0 && sys_ppid() > 0 && sys_nproc() >= 1 &&\n"
            "         sys_platform() != \"\" && sys_arch() != \"\";\n"
            "}\n"),
        1, "identity and working directory calls answer");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  sys_setenv(\"VIREX_TEST_ENV\", \"on\");\n"
                   "  let added = get(sys_environ(), \"VIREX_TEST_ENV\") == \"on\";\n"
                   "  sys_unsetenv(\"VIREX_TEST_ENV\");\n"
                   "  let removed = !has(sys_environ(), \"VIREX_TEST_ENV\");\n"
                   "  return added && removed && has(sys_environ(), \"PATH\");\n"
                   "}\n"),
               1, "the environment map follows set and unset calls");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let memory = sys_memory();\n"
                   "  let load = sys_loadavg();\n"
                   "  return get(memory, \"total\") > 0 &&\n"
                   "         get(memory, \"available\") >= 0 && len(load) == 3 &&\n"
                   "         load[0] >= 0.0 && sys_uptime() >= 0;\n"
                   "}\n"),
               1, "memory and load numbers are readable");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let sh = sys_which(\"sh\");\n"
                   "  let missing = sys_which(\"definitely-not-a-program-xyz\");\n"
                   "  return len(sh) > 0 && missing == null;\n"
                   "}\n"),
               1, "which finds programs and reports misses as empty text");

    require(native_test::run_fails(
                "fn main() { sys_chdir(\"/definitely/not/here/at/all\"); }\n"),
            "chdir reports a missing directory");
    require(native_test::run_fails("fn main() { sys_setenv(\"\", \"x\"); }\n"),
            "setenv rejects an empty name");
}
