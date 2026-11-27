#ifndef GOCPP_STD_SYNC_SYNC_HPP
#define GOCPP_STD_SYNC_SYNC_HPP

// sync package runtime support for c++ emitted by the go to c++ compiler.

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <utility>
#include <vector>

namespace gocpp {

// sync
// ---------------------------------------------------------------------------

// the sync package types map onto the c++ standard primitives. the state lives
// behind a shared pointer so copying the handle shares the same lock, which is
// what a goroutine capture needs: a go statement copies its operands, and the
// copy must still guard the one lock the program uses. sharing is also safer
// than go's undefined behaviour when a sync value is copied.
struct GoMutexState {
    std::mutex mu;
};

struct GoMutex {
    std::shared_ptr<GoMutexState> st = std::make_shared<GoMutexState>();

    void Lock() { st->mu.lock(); }

    void Unlock() { st->mu.unlock(); }

    bool TryLock() { return st->mu.try_lock(); }
};

struct GoRWMutexState {
    std::shared_mutex mu;
};

struct GoRWMutex {
    std::shared_ptr<GoRWMutexState> st = std::make_shared<GoRWMutexState>();

    void Lock() { st->mu.lock(); }

    void Unlock() { st->mu.unlock(); }

    void RLock() { st->mu.lock_shared(); }

    void RUnlock() { st->mu.unlock_shared(); }

    bool TryLock() { return st->mu.try_lock(); }

    bool TryRLock() { return st->mu.try_lock_shared(); }
};

struct GoWaitGroupState {
    std::mutex mu;
    std::condition_variable cv;
    std::int64_t count = 0;
};

struct GoWaitGroup {
    std::shared_ptr<GoWaitGroupState> st = std::make_shared<GoWaitGroupState>();

    void Add(std::int64_t delta) {
        std::unique_lock<std::mutex> lock(st->mu);
        if (delta < 0 && st->count + delta < 0) {
            panic("sync: negative WaitGroup counter");
        }
        st->count += delta;
        if (st->count == 0) {
            st->cv.notify_all();
        }
    }

    void Done() { Add(-1); }

    void Wait() {
        std::unique_lock<std::mutex> lock(st->mu);
        st->cv.wait(lock, [this] { return st->count == 0; });
    }
};

struct GoOnceState {
    std::once_flag flag;
};

struct GoOnce {
    std::shared_ptr<GoOnceState> st = std::make_shared<GoOnceState>();

    void Do(const std::function<void()>& fn) { std::call_once(st->flag, fn); }
};

// sync.Map is a concurrent map. the subset keeps a flat vector of entries
// behind one mutex: go's implementation is an optimisation for read-heavy
// workloads, not an observable difference for a single-process program.
// Range copies the entries first so the callback may call back into the map.
struct GoSyncMapState {
    std::mutex mu;
    std::vector<std::pair<Any, Any>> entries;
};

struct GoSyncMap {
    std::shared_ptr<GoSyncMapState> st = std::make_shared<GoSyncMapState>();

    static std::size_t find_entry(
        const std::vector<std::pair<Any, Any>>& entries, const Any& key) {
        std::size_t i = 0;
        while (i < entries.size()) {
            if (entries[i].first == key) {
                return i;
            }
            i += 1;
        }
        return entries.size();
    }

    void Store(const Any& key, const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            st->entries.push_back(std::make_pair(key, value));
        } else {
            st->entries[i].second = value;
        }
    }

    std::tuple<Any, bool> Load(const Any& key) const {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return std::make_tuple(Any(), false);
        }
        return std::make_tuple(st->entries[i].second, true);
    }

    std::tuple<Any, bool> LoadOrStore(const Any& key, const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i != st->entries.size()) {
            return std::make_tuple(st->entries[i].second, true);
        }
        st->entries.push_back(std::make_pair(key, value));
        return std::make_tuple(value, false);
    }

    std::tuple<Any, bool> LoadAndDelete(const Any& key) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return std::make_tuple(Any(), false);
        }
        Any value = st->entries[i].second;
        st->entries.erase(st->entries.begin()
            + static_cast<std::ptrdiff_t>(i));
        return std::make_tuple(value, true);
    }

    void Delete(const Any& key) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i != st->entries.size()) {
            st->entries.erase(st->entries.begin()
                + static_cast<std::ptrdiff_t>(i));
        }
    }

    std::tuple<Any, bool> Swap(const Any& key, const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            st->entries.push_back(std::make_pair(key, value));
            return std::make_tuple(Any(), false);
        }
        Any previous = st->entries[i].second;
        st->entries[i].second = value;
        return std::make_tuple(previous, true);
    }

    bool CompareAndSwap(const Any& key, const Any& old_value,
                        const Any& new_value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return false;
        }
        if (!(st->entries[i].second == old_value)) {
            return false;
        }
        st->entries[i].second = new_value;
        return true;
    }

    bool CompareAndDelete(const Any& key, const Any& old_value) {
        std::lock_guard<std::mutex> lock(st->mu);
        const std::size_t i = find_entry(st->entries, key);
        if (i == st->entries.size()) {
            return false;
        }
        if (!(st->entries[i].second == old_value)) {
            return false;
        }
        st->entries.erase(st->entries.begin()
            + static_cast<std::ptrdiff_t>(i));
        return true;
    }

    void Range(const std::function<bool(Any, Any)>& fn) const {
        std::vector<std::pair<Any, Any>> snapshot;
        {
            std::lock_guard<std::mutex> lock(st->mu);
            snapshot = st->entries;
        }
        std::size_t i = 0;
        while (i < snapshot.size()) {
            if (!fn(snapshot[i].first, snapshot[i].second)) {
                return;
            }
            i += 1;
        }
    }

    void Clear() {
        std::lock_guard<std::mutex> lock(st->mu);
        st->entries.clear();
    }
};

// sync.Pool keeps a free list and an optional New constructor. the New field
// is a proxy over shared state so assigning through a copied handle updates
// the same pool, matching the shared lock and free list.
struct GoPoolNewField {
    std::shared_ptr<std::function<Any()>> fn =
        std::make_shared<std::function<Any()>>();

    GoPoolNewField() = default;

    GoPoolNewField& operator=(const std::function<Any()>& value) {
        *fn = value;
        return *this;
    }

    Any operator()() const {
        if (fn && *fn) {
            return (*fn)();
        }
        return Any();
    }

    operator std::function<Any()>() const {
        if (fn && *fn) {
            return *fn;
        }
        return std::function<Any()>();
    }

    bool is_nil() const { return !fn || !*fn; }
};

struct GoPoolState {
    std::mutex mu;
    std::vector<Any> items;
};

struct GoPool {
    std::shared_ptr<GoPoolState> st = std::make_shared<GoPoolState>();
    GoPoolNewField New;

    GoPool() = default;

    explicit GoPool(const std::function<Any()>& fn) { New = fn; }

    Any Get() {
        {
            std::lock_guard<std::mutex> lock(st->mu);
            if (!st->items.empty()) {
                Any value = st->items.back();
                st->items.pop_back();
                return value;
            }
        }
        return New();
    }

    void Put(const Any& value) {
        std::lock_guard<std::mutex> lock(st->mu);
        st->items.push_back(value);
    }
};

// sync.Cond waits on an internal condition variable and unlocks the user
// locker around the wait, which is what go's runtime does. the internal lock
// is released before re-locking the user locker so a signaler that already
// holds the user lock cannot deadlock against the woken waiter.
struct GoCondState {
    std::mutex mu;
    std::condition_variable cv;
    std::function<void()> unlock;
    std::function<void()> lock;
};

struct GoCond {
    std::shared_ptr<GoCondState> st = std::make_shared<GoCondState>();

    void Wait() {
        std::unique_lock<std::mutex> guard(st->mu);
        st->unlock();
        st->cv.wait(guard);
        guard.unlock();
        st->lock();
    }

    void Signal() {
        std::lock_guard<std::mutex> guard(st->mu);
        st->cv.notify_one();
    }

    void Broadcast() {
        std::lock_guard<std::mutex> guard(st->mu);
        st->cv.notify_all();
    }
};

inline GoCond* sync_new_cond(GoMutex* locker) {
    GoCond* cond = new GoCond();
    cond->st->lock = [locker] { locker->Lock(); };
    cond->st->unlock = [locker] { locker->Unlock(); };
    return cond;
}

inline GoCond* sync_new_cond(GoRWMutex* locker) {
    GoCond* cond = new GoCond();
    cond->st->lock = [locker] { locker->Lock(); };
    cond->st->unlock = [locker] { locker->Unlock(); };
    return cond;
}

// a sync value behind a pointer is nil-checked before dispatch: a go program
// that calls a method on a nil *sync.Mutex panics rather than crashing.
template <typename T>
inline T* sync_recv(T* p) {
    if (p == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return p;
}

} // namespace gocpp

#endif // GOCPP_STD_SYNC_SYNC_HPP
