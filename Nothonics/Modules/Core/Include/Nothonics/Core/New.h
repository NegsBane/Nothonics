#pragma once

#include <Nothonics/Core/Types.h>

// Placement new without <new>. A tag type keeps this overload distinct from the standard
// placement new, so translation units that also include <new> do not conflict.
namespace nt {
struct PlacementTag {};
} // namespace nt

[[nodiscard]] inline void* operator new(nt::usize, nt::PlacementTag, void* memory) noexcept { return memory; }
inline void operator delete(void*, nt::PlacementTag, void*) noexcept {}

// Constructs an object in existing memory: NT_PLACEMENT_NEW(pointer) Type(arguments...)
#define NT_PLACEMENT_NEW(memory) new (::nt::PlacementTag{}, memory)
