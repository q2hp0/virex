#pragma once

#include <cstdint>

namespace gocpp {

// container/ring: a circular list (ring) where every element is a ring node.
// operations on a ring r operate on r.Next() in the usual Go API style:
// New(n) creates a ring of n elements, r is any one of them. An empty ring is
// represented as nullptr in Go (Len()==0), but we model rings as heap-allocated
// nodes and treat nullptr as empty.

struct GoRing {
    GoRing* next = nullptr;
    GoRing* prev = nullptr;
    Any value;
};

inline GoRing* ring_new(std::int64_t n) {
    if (n <= 0) {
        return nullptr;
    }
    GoRing* r = new GoRing();
    GoRing* p = r;
    for (std::int64_t i = 1; i < n; i++) {
        GoRing* q = new GoRing();
        p->next = q;
        q->prev = p;
        p = q;
    }
    p->next = r;
    r->prev = p;
    return r;
}

inline std::int64_t ring_len(GoRing* r) {
    if (r == nullptr) return 0;
    std::int64_t n = 0;
    GoRing* p = r;
    do {
        n++;
        p = p->next;
    } while (p != r);
    return n;
}

inline GoRing* ring_next(GoRing* r) {
    if (r == nullptr) return nullptr;
    return r->next;
}

inline GoRing* ring_prev(GoRing* r) {
    if (r == nullptr) return nullptr;
    return r->prev;
}

inline GoRing* ring_move(GoRing* r, std::int64_t n) {
    if (r == nullptr) return nullptr;
    if (n < 0) {
        for (; n < 0; n++) r = r->prev;
    } else {
        for (; n > 0; n--) r = r->next;
    }
    return r;
}

// Link connects ring r with ring s such that r.Next() becomes s and returns the
// original r.Next(). r must not be empty; if s is empty, r is unchanged and
// r.Next() is returned.
inline GoRing* ring_link(GoRing* r, GoRing* s) {
    GoRing* n = r->next;
    if (s != nullptr) {
        GoRing* p = s->prev;
        r->next = s;
        s->prev = r;
        n->prev = p;
        p->next = n;
    }
    return n;
}

// Unlink removes n % r.Len() elements from the ring r, starting at r.Next().
// If n % r.Len() == 0, r remains unchanged. The result is the removed subring.
inline GoRing* ring_unlink(GoRing* r, std::int64_t n) {
    if (n <= 0 || r == nullptr) return nullptr;
    return ring_link(r, ring_move(r, n + 1));
}

// Do calls function f on each element of the ring, in forward order.
template <typename F>
inline void ring_do(GoRing* r, F f) {
    if (r == nullptr) return;
    GoRing* p = r;
    do {
        f(p->value);
        p = p->next;
    } while (p != r);
}

} // namespace gocpp
