#pragma once

#include <Nothonics/Core/Types.h>

// OS page allocation. Reserve claims address space; commit backs it with memory.
// On the Web, WebAssembly memory can only grow: reserve grows it, commit and decommit do nothing, and
// released pages are kept for later reservations. Those are not zeroed, unlike new pages.
namespace nt::vm {

usize pageSize();

// Returns page-aligned address space for `bytes` (rounded up to whole pages), or nullptr.
void* reserve(usize bytes);
bool commit(void* address, usize bytes);
void decommit(void* address, usize bytes);
void release(void* address, usize bytes);

// reserve + commit.
void* allocate(usize bytes);

} // namespace nt::vm
