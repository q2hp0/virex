#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_sandbox() {
    using namespace native_test;

    // fs read gate
    {
        virex::vm_options o;
        o.allow_fs_read = false;
        require(run_fails("fn main() { read_file(\"/etc/hosts\"); }\n", o),
                "sandbox blocks read_file");
        require(run_fails("fn main() { file_exists(\"/etc/hosts\"); }\n", o),
                "sandbox blocks file_exists");
        require(run_fails("fn main() { list_dir(\".\"); }\n", o),
                "sandbox blocks list_dir");
        require(run_fails("fn main() { cwd(); }\n", o),
                "sandbox blocks cwd");
    }

    // fs write gate
    {
        virex::vm_options o;
        o.allow_fs_write = false;
        require(run_fails("fn main() { write_file(\"/tmp/virex_sbx_test\", \"x\"); }\n", o),
                "sandbox blocks write_file");
        require(run_fails("fn main() { mkdir(\"/tmp/virex_sbx_dir\"); }\n", o),
                "sandbox blocks mkdir");
        require(run_fails("fn main() { remove_file(\"/tmp/virex_sbx_test\"); }\n", o),
                "sandbox blocks remove_file");
        require(run_fails("fn main() { remove_dir(\"/tmp/virex_sbx_dir\"); }\n", o),
                "sandbox blocks remove_dir");
        require(run_fails("fn main() { rename_file(\"/tmp/a\", \"/tmp/b\"); }\n", o),
                "sandbox blocks rename_file");
    }

    // env gate
    {
        virex::vm_options o;
        o.allow_env = false;
        require(run_fails("fn main() { env(\"PATH\"); }\n", o),
                "sandbox blocks env");
        require(run_fails("fn main() { sys_environ(); }\n", o),
                "sandbox blocks sys_environ");
        require(run_fails("fn main() { sys_home(); }\n", o),
                "sandbox blocks sys_home");
        require(run_fails("fn main() { sys_user(); }\n", o),
                "sandbox blocks sys_user");
        require(run_fails("fn main() { sys_setenv(\"A\",\"B\"); }\n", o),
                "sandbox blocks sys_setenv");
        require(run_fails("fn main() { sys_unsetenv(\"A\"); }\n", o),
                "sandbox blocks sys_unsetenv");
        require(run_fails("fn main() { sys_shell(); }\n", o),
                "sandbox blocks sys_shell");
    }

    // process gate
    {
        virex::vm_options o;
        o.allow_process = false;
        require(run_fails("fn main() { process_run([\"/bin/true\"], null); }\n", o),
                "sandbox blocks process_run");
        require(run_fails("fn main() { process_shell(\"true\", null); }\n", o),
                "sandbox blocks process_shell");
    }

    // net gate
    {
        virex::vm_options o;
        o.allow_net = false;
        require(run_fails("fn main() { net_tcp_connect(\"127.0.0.1\", 1); }\n", o),
                "sandbox blocks net_tcp_connect");
        require(run_fails("fn main() { http_get(\"http://127.0.0.1/\"); }\n", o),
                "sandbox blocks http_get");
        require(run_fails("fn main() { http_post(\"http://127.0.0.1/\", \"x\"); }\n", o),
                "sandbox blocks http_post");
        require(run_fails("fn main() { http_request(\"GET\", \"http://127.0.0.1/\", [], null); }\n", o),
                "sandbox blocks http_request");
        require(run_fails("fn main() { http_accept(1); }\n", o),
                "sandbox blocks http_accept");
        require(run_fails("fn main() { http_respond(1, 200, [], \"ok\"); }\n", o),
                "sandbox blocks http_respond");
    }

    // host info gated by allow_env (hardened in this session)
    {
        virex::vm_options o;
        o.allow_env = false;
        require(run_fails("fn main() { sys_hostname(); }\n", o),
                "sandbox blocks sys_hostname");
        require(run_fails("fn main() { sys_uname(); }\n", o),
                "sandbox blocks sys_uname");
        require(run_fails("fn main() { sys_pid(); }\n", o),
                "sandbox blocks sys_pid");
        require(run_fails("fn main() { sys_ppid(); }\n", o),
                "sandbox blocks sys_ppid");
        require(run_fails("fn main() { sys_platform(); }\n", o),
                "sandbox blocks sys_platform");
        require(run_fails("fn main() { sys_arch(); }\n", o),
                "sandbox blocks sys_arch");
        require(run_fails("fn main() { sys_uptime(); }\n", o),
                "sandbox blocks sys_uptime");
        require(run_fails("fn main() { sys_loadavg(); }\n", o),
                "sandbox blocks sys_loadavg");
        require(run_fails("fn main() { sys_nproc(); }\n", o),
                "sandbox blocks sys_nproc");
        require(run_fails("fn main() { sys_memory(); }\n", o),
                "sandbox blocks sys_memory");
    }

    // sys fs gates
    {
        virex::vm_options o;
        o.allow_fs_read = false;
        require(run_fails("fn main() { sys_cwd(); }\n", o),
                "sandbox blocks sys_cwd");
        require(run_fails("fn main() { sys_which(\"sh\"); }\n", o),
                "sandbox blocks sys_which");
        require(run_fails("fn main() { glob_files(\"*\"); }\n", o),
                "sandbox blocks glob_files");
    }
    {
        virex::vm_options o;
        o.allow_fs_write = false;
        require(run_fails("fn main() { sys_chdir(\"/tmp\"); }\n", o),
                "sandbox blocks sys_chdir");
    }

    // term env-gated behavior: supports_color returns 0 when env disabled
    {
        virex::vm_options o;
        o.allow_env = false;
        require_eq(eval_int("fn main() { return term_supports_color(); }\n", o), 0,
                   "term_supports_color returns 0 when env disabled");
        require_eq(eval_int("fn main() { return term_is_tty(); }\n", o), 0,
                   "term_is_tty returns 0 when env disabled");
    }

    // defaults still work
    {
        require_eq(eval_int("fn main() { return sys_pid() > 0; }\n"), 1,
                   "sys_pid works by default");
    }
}
