#include "common/timer.h"

#include <sstream>

namespace virex {

// starting a timer that is already running silently discards the previous sample
void timer_registry::start(const std::string& name) {
    entry& e = entries_[name];
    e.started_at = std::chrono::steady_clock::now();
    e.running = true;
}

void timer_registry::stop(const std::string& name) {
    auto it = entries_.find(name);
    if (it == entries_.end() || !it->second.running) return;

    auto now = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(now - it->second.started_at).count();
    it->second.total_ms += ms;
    it->second.hits++;
    it->second.running = false;
}

// unordered_map order means the report rearranges itself between runs
std::string timer_registry::report() const {
    std::ostringstream ss;
    for (auto& kv : entries_) {
        ss << kv.first << ": " << kv.second.total_ms << "ms over "
           << kv.second.hits << " run(s)\n";
    }
    return ss.str();
}

}
