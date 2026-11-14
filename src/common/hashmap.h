#pragma once

#include <cstddef>
#include <vector>
#include <functional>

namespace virex {

// dumb and simple open addressing map, not fancy, just works
template <typename k, typename v>
class hashmap {
public:
    hashmap() : buckets_(16) {}

    // grow before inserting, otherwise a full table turns the probe into an infinite walk
    void put(const k& key, const v& val) {
        if (count_ * 2 >= buckets_.size()) grow();
        std::size_t idx = slot_for(key);
        if (!buckets_[idx].used) count_++;
        buckets_[idx] = {true, key, val};
    }

    bool get(const k& key, v& out) const {
        std::size_t idx = find_slot(key);
        if (idx == buckets_.size()) return false;
        out = buckets_[idx].val;
        return true;
    }

    bool has(const k& key) const {
        return find_slot(key) != buckets_.size();
    }

    void erase(const k& key) {
        std::size_t idx = find_slot(key);
        if (idx == buckets_.size()) return;

        // mark it free, then rebuild the rest of the cluster from scratch.
        // this is slower than backshift deletion but much harder to get
        // subtly wrong, and maps here stay small.
        buckets_[idx].used = false;
        count_--;

        // copy the cluster out and rebuild it, so this map never has tombstones to skip
        std::vector<entry> survivors;
        survivors.reserve(count_);
        for (auto& e : buckets_) {
            if (e.used) survivors.push_back(e);
        }
        buckets_.assign(buckets_.size(), entry{});
        count_ = 0;
        for (auto& e : survivors) put(e.key, e.val);
    }

    std::size_t size() const { return count_; }

    template <typename fn>
    void for_each(fn f) const {
        for (auto& e : buckets_) {
            if (e.used) f(e.key, e.val);
        }
    }

private:
    struct entry {
        bool used = false;
        k key{};
        v val{};
    };

    std::vector<entry> buckets_;
    std::size_t count_ = 0;

    std::size_t hash_of(const k& key) const {
        return std::hash<k>{}(key);
    }

    std::size_t slot_for(const k& key) {
        std::size_t idx = hash_of(key) % buckets_.size();
        while (buckets_[idx].used && !(buckets_[idx].key == key)) {
            idx = (idx + 1) % buckets_.size();
        }
        return idx;
    }

    std::size_t find_slot(const k& key) const {
        std::size_t idx = hash_of(key) % buckets_.size();
        std::size_t start = idx;
        while (buckets_[idx].used) {
            if (buckets_[idx].key == key) return idx;
            idx = (idx + 1) % buckets_.size();
            if (idx == start) break;
        }
        return buckets_.size();
    }

    void grow() {
        std::vector<entry> old = buckets_;
        buckets_.assign(old.size() * 2, entry{});
        count_ = 0;
        for (auto& e : old) {
            if (e.used) put(e.key, e.val);
        }
    }
};

}
