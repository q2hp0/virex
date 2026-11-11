#pragma once

#include <cstdint>
#include <string>

void require(bool cond, const std::string& what);
void require_eq(std::int64_t got, std::int64_t want, const std::string& what);
void require_str(const std::string& got, const std::string& want, const std::string& what);

void test_value();
void test_allocator();
void test_bytecode();
void test_interp();
void test_gc();
void test_jit();
void test_hashmap();
void test_optimizer();
void test_regalloc();
void test_module();
void test_scheduler();
void test_strtab();
void test_diagnostics();
void test_ringbuffer();
void test_bitset();
void test_checksum();
void test_channel();
void test_cfg();
void test_hexdump();
void test_machine_code_buffer();
void test_small_vector();
void test_watchpoints();
void test_encoder();
void test_value_formatter();
void test_stats();
void test_json_writer();
void test_manifest();
void test_disasm_x64();
void test_threadpool();
void test_timer();
void test_repl_commands();
void test_lang();
void test_format();
void test_stdlib();
void test_gc_stress();
void test_fuzz();
void test_maps();
void test_collections();
void test_debugger();
void test_modules();
void test_value_hash();
void test_map_index();
void test_map_scale();
void test_handler_stack();
void test_bytecode_exceptions();
void test_lang_exceptions();
void test_numeric_ops();
void test_bytecode_floats();
void test_lang_floats();
void test_lang_records();
void test_native_stdlib();
void test_native_path();
void test_native_json();
void test_allocator_growth();
void test_lang_functions();
void test_lang_iteration();
void test_lang_match();
void test_lang_membership();
void test_lang_collections();
// this was a mistake lol
// somehow this works
