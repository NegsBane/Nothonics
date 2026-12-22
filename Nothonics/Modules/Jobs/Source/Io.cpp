#include <Nothonics/Jobs/Io.h>

namespace nt::jobs {
namespace {
void loadFileJob(void* data) {
    FileLoad& request = *static_cast<FileLoad*>(data);
    request.error = platform::readFile(request.path.cStr(), request.data);
}
} // namespace

void loadFile(FileLoad& request, Counter* counter) { submitIo(JobDesc{&loadFileJob, &request, "loadFile"}, counter); }

} // namespace nt::jobs
