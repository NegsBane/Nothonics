#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Types.h>

namespace nt {

// Link fields embedded in an element. Derive from IntrusiveListNode<T, Tag> once per list the
// element can be in (use a different Tag for each).
template <typename T, typename Tag = void>
class IntrusiveListNode {
public:
    IntrusiveListNode() = default;
    IntrusiveListNode(const IntrusiveListNode&) {} // copies are not linked
    IntrusiveListNode& operator=(const IntrusiveListNode&) { return *this; } // NOLINT(bugprone-unhandled-self-assignment): links are not copied
    ~IntrusiveListNode() { NT_ASSERT(!isLinked(), "Destroying an element that is still in a list"); }

    bool isLinked() const { return m_next != nullptr; }

private:
    template <typename, typename>
    friend class IntrusiveList;

    IntrusiveListNode* m_previous = nullptr;
    IntrusiveListNode* m_next = nullptr;
};

// A doubly-linked list whose links live inside the elements: no allocation, O(1) insert and
// remove of a known element. The list does not own its elements. Not copyable or movable.
template <typename T, typename Tag = void>
class IntrusiveList {
    using Node = IntrusiveListNode<T, Tag>;

public:
    IntrusiveList() {
        m_root.m_previous = &m_root;
        m_root.m_next = &m_root;
    }
    IntrusiveList(const IntrusiveList&) = delete;
    IntrusiveList& operator=(const IntrusiveList&) = delete;
    ~IntrusiveList() {
        clear();
        m_root.m_previous = nullptr; // the sentinel links to itself; unlink it before it is destroyed
        m_root.m_next = nullptr;
    }

    bool empty() const { return m_root.m_next == &m_root; }
    u32 size() const { return m_size; }

    T& front() {
        NT_ASSERT(!empty(), "front() on an empty IntrusiveList");
        return toElement(m_root.m_next);
    }
    T& back() {
        NT_ASSERT(!empty(), "back() on an empty IntrusiveList");
        return toElement(m_root.m_previous);
    }

    void pushFront(T& element) { insertAfter(&m_root, toNode(element)); }
    void pushBack(T& element) { insertAfter(m_root.m_previous, toNode(element)); }
    void insertBefore(T& position, T& element) { insertAfter(toNode(position)->m_previous, toNode(element)); }
    void insertAfter(T& position, T& element) { insertAfter(toNode(position), toNode(element)); }

    void remove(T& element) {
        Node* node = toNode(element);
        NT_ASSERT(node->isLinked(), "Removing an element that is not in a list");
        node->m_previous->m_next = node->m_next;
        node->m_next->m_previous = node->m_previous;
        node->m_previous = nullptr;
        node->m_next = nullptr;
        --m_size;
    }

    T& popFront() {
        T& element = front();
        remove(element);
        return element;
    }

    T& popBack() {
        T& element = back();
        remove(element);
        return element;
    }

    // Unlinks every element.
    void clear() {
        while (!empty()) {
            popFront();
        }
    }

    class Iterator {
    public:
        explicit Iterator(Node* node) : m_node(node) {}
        T& operator*() const { return toElement(m_node); }
        T* operator->() const { return &toElement(m_node); }
        Iterator& operator++() {
            m_node = m_node->m_next;
            return *this;
        }
        bool operator!=(const Iterator& other) const { return m_node != other.m_node; }

    private:
        Node* m_node;
    };

    // Removing the current element while iterating invalidates the iterator.
    Iterator begin() { return Iterator(m_root.m_next); }
    Iterator end() { return Iterator(&m_root); }

private:
    static Node* toNode(T& element) { return static_cast<Node*>(&element); }
    static T& toElement(Node* node) { return *static_cast<T*>(node); }

    void insertAfter(Node* position, Node* node) {
        NT_ASSERT(!node->isLinked(), "Element is already in a list");
        node->m_previous = position;
        node->m_next = position->m_next;
        position->m_next->m_previous = node;
        position->m_next = node;
        ++m_size;
    }

    Node m_root;
    u32 m_size = 0;
};

} // namespace nt
