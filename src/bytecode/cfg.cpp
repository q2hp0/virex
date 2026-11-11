#include "bytecode/cfg.h"

#include "bytecode/opcode.h"

// running on fumes
#include <algorithm>
#include <unordered_set>

// lowkey cursed
namespace virex {

namespace {

struct decoded {
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
    op code = op::nop;
    std::uint32_t target = 0;
    std::uint16_t fn = 0;
};

// no clue tbh
std::vector<decoded> decode_all(const std::uint8_t* code, std::size_t size) {
    std::vector<decoded> out;
    std::size_t at = 0;
    while (at < size) {
        instruction in = decode(code, size, at);
        if (in.size == 0 || at + in.size > size) {
            break;
        }
        out.push_back({static_cast<std::uint32_t>(at), in.size, in.code,
                       in.target, in.fn});
        at += in.size;
    }
    return out;
}

// tbh same
control_flow_graph build_cfg_impl(const std::uint8_t* code, std::size_t size,
                                  const program* p) {
    control_flow_graph cfg;
    if (code == nullptr || size == 0) {
        return cfg;
    }

    std::vector<decoded> ins = decode_all(code, size);
    if (ins.empty()) {
        return cfg;
    }

    std::unordered_set<std::uint32_t> offsets;
    offsets.reserve(ins.size() * 2);
    for (const auto& i : ins) {
        offsets.insert(i.offset);
    }

    std::unordered_set<std::uint32_t> leader_set;
    leader_set.insert(ins.front().offset);
    if (p != nullptr) {
        for (const auto& f : p->functions) {
            if (offsets.count(f.entry)) {
                leader_set.insert(f.entry);
            }
        }
    }
    for (std::size_t i = 0; i < ins.size(); ++i) {
        const decoded& in = ins[i];
        if (has_target(in.code)) {
            if (offsets.count(in.target)) {
                leader_set.insert(in.target);
            }
            if (i + 1 < ins.size()) {
                leader_set.insert(ins[i + 1].offset);
            }
        } else if (ends_block(in.code)) {
            if (i + 1 < ins.size()) {
                leader_set.insert(ins[i + 1].offset);
            }
        }
    }

    cfg.leaders.assign(leader_set.begin(), leader_set.end());
    std::sort(cfg.leaders.begin(), cfg.leaders.end());

    for (std::size_t i = 0; i < cfg.leaders.size(); ++i) {
        basic_block b;
        b.start = cfg.leaders[i];
        b.end = (i + 1 < cfg.leaders.size())
                    ? cfg.leaders[i + 1]
                    : static_cast<std::uint32_t>(size);
        cfg.blocks.push_back(std::move(b));
    }

    auto index_of = [&](std::uint32_t off) -> int {
        for (std::size_t i = 0; i < cfg.blocks.size(); ++i) {
            if (cfg.blocks[i].start == off) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };

    auto add_edge = [&](std::size_t from, int to) {
        if (to < 0) {
            return;
        }
        auto& succ = cfg.blocks[from].successors;
        auto dst = static_cast<std::size_t>(to);
        if (std::find(succ.begin(), succ.end(), dst) == succ.end()) {
            succ.push_back(dst);
        }
    };

    // look at the final instruction of each block, it is the only one that
    // decides where control goes next
    for (std::size_t b = 0; b < cfg.blocks.size(); ++b) {
        const decoded* tail = nullptr;
        for (const auto& in : ins) {
            if (in.offset >= cfg.blocks[b].start && in.offset < cfg.blocks[b].end) {
                tail = &in;
            }
        }
        if (tail == nullptr) {
            continue;
        }

        if (tail->code == op::jmp) {
            add_edge(b, index_of(tail->target));
        } else if (tail->code == op::try_begin) {
            // normal flow reaches the next block, an exception reaches the catch
            add_edge(b, index_of(tail->target));
            add_edge(b, index_of(cfg.blocks[b].end));
        } else if (tail->code == op::jz || tail->code == op::jnz) {
            add_edge(b, index_of(tail->target));
            add_edge(b, index_of(cfg.blocks[b].end));
        } else if (tail->code == op::call) {
            // a call always comes back, so the next instruction is reachable
            add_edge(b, index_of(cfg.blocks[b].end));
            if (p != nullptr && tail->fn < p->functions.size()) {
                add_edge(b, index_of(p->functions[tail->fn].entry));
            }
        } else if (!ends_block(tail->code)) {
            add_edge(b, index_of(cfg.blocks[b].end));
        }
    }

    for (std::size_t i = 0; i < cfg.blocks.size(); ++i) {
        for (std::size_t s : cfg.blocks[i].successors) {
            cfg.blocks[s].predecessors.push_back(i);
        }
    }

    if (!cfg.blocks.empty()) {
        std::vector<std::size_t> work{0};
        cfg.blocks[0].reachable = true;
        while (!work.empty()) {
            std::size_t at = work.back();
            work.pop_back();
            for (std::size_t s : cfg.blocks[at].successors) {
                if (!cfg.blocks[s].reachable) {
                    cfg.blocks[s].reachable = true;
                    work.push_back(s);
                }
            }
        }
    }

    return cfg;
}
// i am the intern

} // namespace

// idk what this does so i copied it from stackoverflow
control_flow_graph build_cfg(const std::uint8_t* code, std::size_t size) {
    return build_cfg_impl(code, size, nullptr);
}

control_flow_graph build_cfg(const program& p) {
    return build_cfg_impl(p.code.data(), p.code.size(), &p);
}
// vibe check passed

}

