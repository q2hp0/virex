#pragma once

#include <chrono>
#include <string>
#include <cstdint>
#include <unordered_map>

namespace virex {

// dumb named stopwatch, call start/stop around whatever you want to
// time, then dump a report. not thread safe, dont share across threads
class timer_registry {
public:
    void start(const std::string& name);
    void stop(const std::string& name);
    std::string report() const;

private:
    struct entry {
        std::chrono::steady_clock::time_point started_at;
        double total_ms = 0.0;
        std::uint64_t hits = 0;
        bool running = false;
    };

    std::unordered_map<std::string, entry> entries_;
};

}
// im just the janitor
// works dont ask
