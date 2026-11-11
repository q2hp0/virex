#include "test_harness.h"

#include "debugger/hexdump.h"
#include <cstdint>
#include <string>

void test_hexdump() {
    using namespace virex;

    std::uint8_t data[] = {0x00, 0x01, 0x02, 0x41, 0x42, 0x43};
    std::string out = hexdump(data, sizeof(data));

    require(!out.empty(), "produced some output");
    require(out.find("41 42 43") != std::string::npos, "hex bytes show up");
    require(out.find("ABC") != std::string::npos, "ascii column shows printable chars");
    require(out.find("00000000") != std::string::npos, "offset column present");
}
// copied this idk from where
// trust me bro
