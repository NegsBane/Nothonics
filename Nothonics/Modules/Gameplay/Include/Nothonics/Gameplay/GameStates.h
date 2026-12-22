#pragma once

// What the game is doing: title, playing, paused, game over. States lie on top of each other: a menu on the level that waits
// below it.
//
//   struct Pause : GameState {
//       void onEnter() override { engine.setPaused(true); }
//       void onLeave() override { engine.setPaused(false); }
//       void onUpdate(f64 dt) override { if (resume.clicked()) states().pop(); }
//   };
//   GameStates states;
//   states.push(makeUnique<Title>());
//   each frame: states.update(dt);
//
// Changes happen at the end of an update, or at the start of the next one, so that no state is removed while it runs.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/UniquePtr.h>

namespace nt::gameplay {

class GameStates;

class GameState {
public:
    virtual ~GameState() = default;

    virtual void onEnter() {}
    virtual void onLeave() {}
    // Another one was put on top, or taken away again.
    virtual void onCover() {}
    virtual void onUncover() {}
    virtual void onUpdate(f64 deltaSeconds) { NT_UNUSED(deltaSeconds); }

    // What is below goes on: for displays over a game that runs.
    virtual bool updatesBelow() const { return false; }

    GameStates& states() const { return *m_states; }
    bool onTop() const;

private:
    friend class GameStates;
    GameStates* m_states = nullptr;
};

// The sole owner of a state. A UniquePtr has to know the exact type of its object; this one remembers how to destroy it.
class GameStatePtr {
public:
    GameStatePtr() = default;
    GameStatePtr(nullptr_t) {}
    template <typename T>
        requires(__is_base_of(GameState, T))
    GameStatePtr(UniquePtr<T>&& state) : m_allocator(state.allocator()), m_destroy([](Allocator& allocator, GameState* s) { deleteObject(allocator, static_cast<T*>(s)); }) {
        m_state = state.release();
    }
    GameStatePtr(GameStatePtr&& other) noexcept : m_state(other.m_state), m_allocator(other.m_allocator), m_destroy(other.m_destroy) { other.m_state = nullptr; }
    GameStatePtr& operator=(GameStatePtr&& other) noexcept {
        if (this != &other) {
            reset();
            m_state = other.m_state;
            m_allocator = other.m_allocator;
            m_destroy = other.m_destroy;
            other.m_state = nullptr;
        }
        return *this;
    }
    GameStatePtr(const GameStatePtr&) = delete;
    GameStatePtr& operator=(const GameStatePtr&) = delete;
    ~GameStatePtr() { reset(); }

    void reset() {
        if (m_state) m_destroy(*m_allocator, m_state);
        m_state = nullptr;
    }
    GameState* get() const { return m_state; }
    GameState* operator->() const { return m_state; }
    explicit operator bool() const { return m_state != nullptr; }

private:
    GameState* m_state = nullptr;
    Allocator* m_allocator = nullptr;
    void (*m_destroy)(Allocator&, GameState*) = nullptr;
};

class GameStates {
public:
    GameStates() = default;
    ~GameStates();
    GameStates(const GameStates&) = delete;
    GameStates& operator=(const GameStates&) = delete;

    void push(GameStatePtr state); // on top
    void pop(u32 count = 1);
    void change(GameStatePtr state); // instead of the one on top
    void reset(GameStatePtr state);  // instead of all
    void clear();

    // From the lowest one that runs to the top.
    void update(f64 deltaSeconds);
    void applyChanges(); // at once: at the end of the game

    GameState* top() const { return m_stack.empty() ? nullptr : m_stack.back().get(); }
    u32 count() const { return m_stack.size(); }
    GameState* at(u32 index) const { return m_stack[index].get(); } // 0: the lowest
    bool changing() const { return !m_changes.empty(); }

private:
    struct Change {
        u32 remove = 0;
        GameStatePtr add;
    };
    Array<GameStatePtr> m_stack;
    Array<Change> m_changes;
    bool m_applying = false;
};

} // namespace nt::gameplay
