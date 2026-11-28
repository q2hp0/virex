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
        {"native_net", test_native_net},
        {"native_http", test_native_http},
        {"native_process", test_native_process},
        {"native_encoding", test_native_encoding},
        {"native_crypto", test_native_crypto},
        {"native_bits", test_native_bits},
        {"native_math", test_native_math},
        {"native_fs", test_native_fs},
        {"native_sys", test_native_sys},
        {"native_text", test_native_text},
        {"native_encoding_extra", test_native_encoding_extra},
        {"native_data", test_native_data},
        {"native_net_extra", test_native_net_extra},
        {"native_http_extra", test_native_http_extra},
        {"native_time", test_native_time},
        {"native_glob", test_native_glob},
        {"native_term", test_native_term},
        {"native_regex", test_native_regex},
        {"sandbox", test_sandbox},
        {"native_random", test_native_random},
        {"native_color", test_native_color},
        {"native_semver", test_native_semver},
        {"native_duration", test_native_duration},
        {"native_binary", test_native_binary},
        {"native_uuid", test_native_uuid},
        {"native_toml", test_native_toml},
        {"native_compress", test_native_compress},
        {"native_error", test_native_error_objects},
        {"native_error_capture", test_native_error_capture},
        {"native_error_uncaught", test_native_error_uncaught},
        {"native_tar", test_native_tar},
        {"native_xml", test_native_xml},
        {"native_geo", test_native_geo},
        {"native_units", test_native_units},
        {"native_validate", test_native_validate},
        {"native_matrix", test_native_matrix},
        {"native_stats", test_native_stats},
        {"allocator_growth", test_allocator_growth},
        {"lang_functions", test_lang_functions},
        {"lang_iteration", test_lang_iteration},
        {"lang_match", test_lang_match},
        {"lang_membership", test_lang_membership},
        {"lang_collections", test_lang_collections},
        {"lang_syntax", test_lang_syntax},
        {"diff", test_diff},
        {"patch", test_patch},
        {"lsp_json", test_lsp_json},
        {"lsp_transport", test_lsp_transport},
        {"lsp_uri", test_lsp_uri},
        {"lsp_document", test_lsp_document},
        {"lsp_symbols", test_lsp_symbols},
        {"lsp_diagnostics", test_lsp_diagnostics},
        {"lsp_completion", test_lsp_completion},
        {"lsp_server", test_lsp_server},
        {"lsp_definition_cross_file", test_lsp_definition_cross_file},
        {"lsp_references_cross_file", test_lsp_references_cross_file},
        {"lsp_code_lens", test_lsp_code_lens},
        {"lsp_range_formatting", test_lsp_range_formatting},
        {"lsp_features", test_lsp_features},
        {"lsp_call_hierarchy", test_lsp_call_hierarchy},
        {"lsp_implementation", test_lsp_implementation},
        {"lsp_type_definition", test_lsp_type_definition},
        {"lsp_semantic_delta", test_lsp_semantic_delta},
        {"lsp_formatter", test_lsp_formatter},
        {"lsp_editor_assets", test_lsp_editor_assets},
        {"task_scheduler", test_task_scheduler},
        {"task_runtime", test_task_runtime},
        {"task_channels", test_task_channels},
        {"native_task", test_native_task},
        {"type_descriptor", test_type_descriptor},
        {"type_checker", test_type_checker},
        {"type_annotations", test_type_annotations},
        {"type_records", test_type_records},
        {"type_interfaces", test_type_interfaces},
        {"type_modules", test_type_modules},
        {"golden", test_golden},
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
