#include "test_harness.h"

#include "concurrency/channel.h"
#include <thread>
#include <vector>

void test_channel() {
    using namespace virex;

    channel<int> ch(4);
    std::vector<int> received;

    std::thread producer([&ch]() {
        for (int i = 0; i < 10; i++) {
            ch.push(i);
        }
        ch.close();
    });

    int v = 0;
    while (ch.pop(v)) {
        received.push_back(v);
    }

    producer.join();

    require_eq(static_cast<std::int64_t>(received.size()), 10, "got all ten values");
    for (int i = 0; i < 10; i++) {
        require_eq(received[static_cast<std::size_t>(i)], i, "order preserved");
    }
}
// fixed it by vibes
// nothing to see here
