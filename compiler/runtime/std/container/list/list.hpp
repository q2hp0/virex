#ifndef GOCPP_STD_CONTAINER_LIST_LIST_HPP
#define GOCPP_STD_CONTAINER_LIST_LIST_HPP

// container/list support for c++ emitted by the go to c++ compiler.
//
// the list keeps a circular doubly linked list with a sentinel root element,
// which is how go's own container/list works. elements are heap allocated and
// their addresses stay stable until they are removed, so the *list.Element
// handles the generated code passes around remain valid.
//
// a list value owns its sentinel, so it must not be copied once it holds
// elements; go's List has the same restriction. the generated code always uses
// *list.List through New or takes the address of an addressable value.


#include <cstdint>

namespace gocpp {

struct GoList;

struct ListElement {
    ListElement* next = nullptr;
    ListElement* prev = nullptr;
    GoList* list = nullptr;
    Any value;
};

struct GoList {
    ListElement root;
    std::int64_t len = 0;

    GoList() {
        root.next = &root;
        root.prev = &root;
    }
};

inline void list_check(const GoList* l) {
    if (l == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline void list_element_check(const ListElement* e) {
    if (e == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline GoList* list_new() {
    return new GoList();
}

inline GoList* list_init(GoList& l) {
    l.root.next = &l.root;
    l.root.prev = &l.root;
    l.len = 0;
    return &l;
}

inline GoList* list_init(GoList* l) {
    list_check(l);
    return list_init(*l);
}

inline std::int64_t list_len(const GoList& l) {
    return l.len;
}

inline std::int64_t list_len(const GoList* l) {
    list_check(l);
    return l->len;
}

inline ListElement* list_front(GoList& l) {
    return l.len == 0 ? nullptr : l.root.next;
}

inline ListElement* list_front(GoList* l) {
    list_check(l);
    return list_front(*l);
}

inline ListElement* list_back(GoList& l) {
    return l.len == 0 ? nullptr : l.root.prev;
}

inline ListElement* list_back(GoList* l) {
    list_check(l);
    return list_back(*l);
}

// insert_value links a fresh element next to at. before selects the side, so
// the four insertion entry points share one implementation.
inline ListElement* list_insert_value(GoList& l, const Any& v, ListElement* at,
                                      bool before) {
    ListElement* e = new ListElement();
    e->value = v;
    e->list = &l;
    if (before) {
        e->prev = at->prev;
        e->next = at;
        at->prev->next = e;
        at->prev = e;
    } else {
        e->next = at->next;
        e->prev = at;
        at->next->prev = e;
        at->next = e;
    }
    l.len += 1;
    return e;
}

inline ListElement* list_push_front(GoList& l, const Any& v) {
    return list_insert_value(l, v, l.root.next, true);
}

inline ListElement* list_push_front(GoList* l, const Any& v) {
    list_check(l);
    return list_push_front(*l, v);
}

inline ListElement* list_push_back(GoList& l, const Any& v) {
    return list_insert_value(l, v, &l.root, true);
}

inline ListElement* list_push_back(GoList* l, const Any& v) {
    list_check(l);
    return list_push_back(*l, v);
}

inline ListElement* list_insert_before(GoList& l, const Any& v,
                                       ListElement* mark) {
    if (mark == nullptr || mark->list != &l) {
        return nullptr;
    }
    return list_insert_value(l, v, mark, true);
}

inline ListElement* list_insert_before(GoList* l, const Any& v,
                                       ListElement* mark) {
    list_check(l);
    return list_insert_before(*l, v, mark);
}

inline ListElement* list_insert_after(GoList& l, const Any& v,
                                      ListElement* mark) {
    if (mark == nullptr || mark->list != &l) {
        return nullptr;
    }
    return list_insert_value(l, v, mark, false);
}

inline ListElement* list_insert_after(GoList* l, const Any& v,
                                      ListElement* mark) {
    list_check(l);
    return list_insert_after(*l, v, mark);
}

// unlink detaches e without freeing it. go keeps the element value readable
// through Remove's return, and Next/Prev stop at a detached element.
inline void list_unlink(GoList& l, ListElement* e) {
    e->prev->next = e->next;
    e->next->prev = e->prev;
    e->next = nullptr;
    e->prev = nullptr;
    e->list = nullptr;
    l.len -= 1;
}

inline Any list_remove(GoList& l, ListElement* e) {
    if (e == nullptr || e->list != &l) {
        return Any();
    }
    Any v = e->value;
    list_unlink(l, e);
    return v;
}

inline Any list_remove(GoList* l, ListElement* e) {
    list_check(l);
    return list_remove(*l, e);
}

inline void list_move_to_front(GoList& l, ListElement* e) {
    if (e == nullptr || e->list != &l || l.root.next == e) {
        return;
    }
    list_unlink(l, e);
    e->list = &l;
    e->prev = &l.root;
    e->next = l.root.next;
    l.root.next->prev = e;
    l.root.next = e;
    l.len += 1;
}

inline void list_move_to_front(GoList* l, ListElement* e) {
    list_check(l);
    list_move_to_front(*l, e);
}

inline void list_move_to_back(GoList& l, ListElement* e) {
    if (e == nullptr || e->list != &l || l.root.prev == e) {
        return;
    }
    list_unlink(l, e);
    e->list = &l;
    e->next = &l.root;
    e->prev = l.root.prev;
    l.root.prev->next = e;
    l.root.prev = e;
    l.len += 1;
}

inline void list_move_to_back(GoList* l, ListElement* e) {
    list_check(l);
    list_move_to_back(*l, e);
}

inline void list_move_before(GoList& l, ListElement* e, ListElement* mark) {
    if (e == nullptr || e->list != &l || mark == nullptr
        || mark->list != &l || e == mark) {
        return;
    }
    list_unlink(l, e);
    e->list = &l;
    e->prev = mark->prev;
    e->next = mark;
    mark->prev->next = e;
    mark->prev = e;
    l.len += 1;
}

inline void list_move_before(GoList* l, ListElement* e, ListElement* mark) {
    list_check(l);
    list_move_before(*l, e, mark);
}

inline void list_move_after(GoList& l, ListElement* e, ListElement* mark) {
    if (e == nullptr || e->list != &l || mark == nullptr
        || mark->list != &l || e == mark) {
        return;
    }
    list_unlink(l, e);
    e->list = &l;
    e->next = mark->next;
    e->prev = mark;
    mark->next->prev = e;
    mark->next = e;
    l.len += 1;
}

inline void list_move_after(GoList* l, ListElement* e, ListElement* mark) {
    list_check(l);
    list_move_after(*l, e, mark);
}

inline void list_push_back_list(GoList& l, GoList* other) {
    list_check(other);
    ListElement* e = other->root.next;
    while (e != &other->root) {
        ListElement* next = e->next;
        list_push_back(l, e->value);
        e = next;
    }
}

inline void list_push_back_list(GoList* l, GoList* other) {
    list_check(l);
    list_push_back_list(*l, other);
}

inline void list_push_front_list(GoList& l, GoList* other) {
    list_check(other);
    ListElement* e = other->root.prev;
    while (e != &other->root) {
        ListElement* prev = e->prev;
        list_push_front(l, e->value);
        e = prev;
    }
}

inline void list_push_front_list(GoList* l, GoList* other) {
    list_check(l);
    list_push_front_list(*l, other);
}

inline ListElement* list_element_next(ListElement& e) {
    if (e.list == nullptr || e.next == &e.list->root) {
        return nullptr;
    }
    return e.next;
}

inline ListElement* list_element_next(ListElement* e) {
    list_element_check(e);
    return list_element_next(*e);
}

inline ListElement* list_element_prev(ListElement& e) {
    if (e.list == nullptr || e.prev == &e.list->root) {
        return nullptr;
    }
    return e.prev;
}

inline ListElement* list_element_prev(ListElement* e) {
    list_element_check(e);
    return list_element_prev(*e);
}

// the exported Value field of an element. the checker maps the field selector
// to these helpers so a nil element still panics with go's message.
inline Any list_element_value(const ListElement& e) {
    return e.value;
}

inline Any list_element_value(const ListElement* e) {
    list_element_check(e);
    return e->value;
}

inline void list_element_set_value(ListElement& e, const Any& v) {
    e.value = v;
}

inline void list_element_set_value(ListElement* e, const Any& v) {
    list_element_check(e);
    e->value = v;
}

inline void write_value(std::ostream& out, const GoList&) {
    out << "{}";
}

} // namespace gocpp

#endif // GOCPP_STD_CONTAINER_LIST_LIST_HPP
