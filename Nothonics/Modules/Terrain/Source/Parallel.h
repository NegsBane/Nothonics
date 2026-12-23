#pragma once

#include <Nothonics/Jobs/Jobs.h>

namespace nt::terrain {

// Calls body(begin, end) for parts of [0, rows), on many threads if there are any and it is worth it.
template <typename Body>
void forRows(u32 rows, Body&& body) {
    if (rows >= 64 && jobs::isInitialized()) jobs::parallelFor(rows, 16, body, jobs::Priority::Normal, "Terrain rows");
    else body(0u, rows);
}

} // namespace nt::terrain
