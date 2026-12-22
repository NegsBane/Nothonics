#include <Nothonics/Gameplay/GameStates.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::gameplay {

bool GameState::onTop() const { return m_states && m_states->top() == this; }

GameStates::~GameStates() {
    clear();
    applyChanges();
}

void GameStates::push(GameStatePtr state) { m_changes.push({0, move(state)}); }
void GameStates::pop(u32 count) { m_changes.push({count, nullptr}); }
void GameStates::change(GameStatePtr state) { m_changes.push({1, move(state)}); }
void GameStates::reset(GameStatePtr state) { m_changes.push({kMaxU32, move(state)}); }
void GameStates::clear() { m_changes.push({kMaxU32, nullptr}); }

void GameStates::applyChanges() {
    if (m_applying) return; // from onEnter and such: it is the next one in the list below
    m_applying = true;
    for (u32 i = 0; i < m_changes.size(); ++i) {
        Change change = move(m_changes[i]); // the list may grow
        const u32 removed = min(change.remove, m_stack.size());
        for (u32 k = 0; k < removed; ++k) {
            const GameStatePtr state = move(m_stack.back());
            m_stack.pop();
            state->onLeave();
        }
        if (!change.add) {
            if (removed > 0 && !m_stack.empty()) m_stack.back()->onUncover();
            continue;
        }
        // What was covered by the one that is replaced stays covered.
        if (removed == 0 && !m_stack.empty()) m_stack.back()->onCover();
        GameState* const state = change.add.get();
        state->m_states = this;
        m_stack.push(move(change.add));
        state->onEnter();
    }
    m_changes.clear();
    m_applying = false;
}

void GameStates::update(f64 deltaSeconds) {
    applyChanges();
    u32 first = m_stack.size();
    while (first > 0) {
        --first;
        if (!m_stack[first]->updatesBelow()) break;
    }
    for (u32 i = first; i < m_stack.size(); ++i) m_stack[i]->onUpdate(deltaSeconds);
    applyChanges();
}

} // namespace nt::gameplay
