#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Platform/FileSystem.h>

// Loading files on the job system's IO thread, so blocking reads never occupy a worker.
//
//   jobs::FileLoad level;
//   level.path = String("levels/forest.bin");
//   jobs::Counter loaded;
//   jobs::loadFile(level, &loaded);
//   ... jobs::waitForCounter(loaded);   // a job waiting here is parked, not blocking a worker
//   use(level.data);
namespace nt::jobs {

struct FileLoad {
    String path;
    Array<u8> data;
    platform::FileError error = platform::FileError::None;
};

// Reads the whole file into request.data on the IO thread. `request` must stay alive until the
// counter says it is done.
void loadFile(FileLoad& request, Counter* counter);

} // namespace nt::jobs
