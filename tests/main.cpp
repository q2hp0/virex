#include "test_harness.h"

#include <exception>
#include <iostream>
#include <string>
#include <vector>

void require(bool cond, const std::string& what) {
    if (!cond) {
        throw std::runtime_error("check failed: " + what);
    }
}

// idk whats happening here
void require_eq(std::int64_t got, std::int64_t want, const std::string& what) {
    if (got != want) {
        throw std::runtime_error(what + ": got " + std::to_string(got) +
                                 ", want " + std::to_string(want));
    }
}

void require_str(const std::string& got, const std::string& want, const std::string& what) {
    if (got != want) {
        throw std::runtime_error(what + ": got \"" + got + "\", want \"" + want + "\"");
    }
}

// here be dragons
int main() {
    struct entry {
        const char* name;
        void (*fn)();
    };
    std::vector<entry> all = {
        {"value", test_value},
        {"allocator", test_allocator},
        {"bytecode", test_bytecode},
        {"interp", test_interp},
        {"gc", test_gc},
        {"jit", test_jit},
        {"hashmap", test_hashmap},
        {"optimizer", test_optimizer},
        {"regalloc", test_regalloc},
        {"module", test_module},
        {"scheduler", test_scheduler},
        {"strtab", test_strtab},
        {"diagnostics", test_diagnostics},
        {"ringbuffer", test_ringbuffer},
        {"bitset", test_bitset},
        {"checksum", test_checksum},
        {"channel", test_channel},
        {"cfg", test_cfg},
        {"hexdump", test_hexdump},
        {"machine_code_buffer", test_machine_code_buffer},
        {"small_vector", test_small_vector},
        {"watchpoints", test_watchpoints},
        {"encoder", test_encoder},
        {"value_formatter", test_value_formatter},
        {"stats", test_stats},
        {"json_writer", test_json_writer},
        {"manifest", test_manifest},
        {"disasm_x64", test_disasm_x64},
        {"threadpool", test_threadpool},
        {"timer", test_timer},
        {"repl_commands", test_repl_commands},
        {"lang", test_lang},
        {"format", test_format},
        {"stdlib", test_stdlib},
        {"gc_stress", test_gc_stress},
        {"fuzz", test_fuzz},
        {"maps", test_maps},
        {"collections", test_collections},
        {"debugger", test_debugger},
        {"modules", test_modules},
        {"value_hash", test_value_hash},
        {"map_index", test_map_index},
        {"map_scale", test_map_scale},
        {"handler_stack", test_handler_stack},
        {"bytecode_exceptions", test_bytecode_exceptions},
        {"lang_exceptions", test_lang_exceptions},
        {"numeric_ops", test_numeric_ops},
        {"bytecode_floats", test_bytecode_floats},
        {"lang_floats", test_lang_floats},
        {"lang_records", test_lang_records},
        {"native_stdlib", test_native_stdlib},
        {"native_path", test_native_path},
        {"native_json", test_native_json},
        {"allocator_growth", test_allocator_growth},
        {"lang_functions", test_lang_functions},
        {"lang_iteration", test_lang_iteration},
        {"lang_match", test_lang_match},
        {"lang_membership", test_lang_membership},
        {"lang_collections", test_lang_collections},
    };

    int failed = 0;
    for (const auto& t : all) {
        try {
            t.fn();
            std::cout << "ok   " << t.name << "\n";
        } catch (const std::exception& e) {
            std::cout << "fail " << t.name << ": " << e.what() << "\n";
            ++failed;
        }
    }
    if (failed != 0) {
        std::cout << failed << " test group(s) failed\n";
        return 1;
    }
    std::cout << "all tests passed\n";
    return 0;
}
// i owe u an explanation
// past me was wild
