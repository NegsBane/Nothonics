#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Name.h>

namespace nt {
namespace {

class NameTable {
public:
    u32 intern(StringView text) {
        if (text.empty()) {
            return 0;
        }
        SpinLockGuard guard(m_lock);
        if (const u32* existing = m_ids.find(text)) {
            return *existing;
        }
        const StringView stored = store(text);
        m_texts.push(stored);
        const u32 id = m_texts.size(); // ids start at 1
        m_ids.insert(stored, id);
        return id;
    }

    StringView text(u32 id) {
        if (id == 0) {
            return {"", 0};
        }
        SpinLockGuard guard(m_lock);
        return m_texts[id - 1];
    }

    u32 count() {
        SpinLockGuard guard(m_lock);
        return m_texts.size();
    }

private:
    static constexpr usize kBlockSize = 64 * 1024;

    // Copies text into a block that is never freed or moved, so views stay valid.
    StringView store(StringView text) {
        const usize needed = text.size() + 1;
        if (m_blockUsed + needed > m_blockSize) {
            m_blockSize = needed > kBlockSize ? needed : kBlockSize;
            m_block = static_cast<char*>(heapAllocator().allocate(m_blockSize, kDefaultAlignment));
            NT_VERIFY(m_block != nullptr, "Name storage allocation failed");
            m_blockUsed = 0;
        }
        char* destination = m_block + m_blockUsed;
        copyMemory(destination, text.data(), text.size());
        destination[text.size()] = '\0';
        m_blockUsed += needed;
        return {destination, text.size()};
    }

    SpinLock m_lock;
    HashMap<StringView, u32> m_ids;
    Array<StringView> m_texts;
    char* m_block = nullptr;
    usize m_blockSize = 0;
    usize m_blockUsed = 0;
};

// Created on first use and intentionally never destroyed, so names stay valid during shutdown.
NameTable& table() {
    static NameTable* instance = newObject<NameTable>(heapAllocator());
    return *instance;
}

} // namespace

Name::Name(StringView text) : m_id(table().intern(text)) {}

StringView Name::view() const { return table().text(m_id); }

const char* Name::cStr() const { return view().data(); }

u32 Name::count() { return table().count(); }

} // namespace nt
