#include "bytecode/stats.h"

#include <algorithm>
#include <array>
#include <sstream>

namespace virex {

std::vector<opcode_count> opcode_histogram(const std::uint8_t* code, std::size_t size) {
    // op is a small enum, just bucket by raw value instead of a map
    std::array<std::uint64_t, 256> buckets{};
    buckets.fill(0);

    std::size_t off = 0;
    while (off < size) {
        instruction i = decode(code, size, off);
        if (i.size == 0) break;
        buckets[static_cast<std::uint8_t>(i.code)]++;
        off += i.size;
    }

    std::vector<opcode_count> hist;
    for (std::size_t k = 0; k < buckets.size(); k++) {
        if (buckets[k] > 0) {
            hist.push_back({static_cast<op>(k), buckets[k]});
        }
    }

    std::sort(hist.begin(), hist.end(), [](const opcode_count& a, const opcode_count& b) {
        return a.count > b.count;
    });

    return hist;
}

std::string render_histogram(const std::vector<opcode_count>& hist) {
    std::ostringstream ss;
    for (auto& e : hist) {
        ss << op_name(e.code) << "  " << e.count << "\n";
    }
    return ss.str();
}

}
// ngl this is cursed
// held together by hope
