#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::platform;

namespace {

// A fresh directory under the temp folder for each test that needs one.
String makeTestDirectory(const char* name) {
    String temp;
    knownFolderPath(KnownFolder::Temp, temp);
    String directory = pathJoin(temp, "NothonicsTests");
    directory = pathJoin(directory, name);
    deleteDirectory(directory.cStr(), true);
    createDirectory(directory.cStr(), true);
    return directory;
}

bool writeText(const String& path, const char* text) {
    return writeFile(path.cStr(), text, StringView(text).size()) == FileError::None;
}

} // namespace

// --- Paths -----------------------------------------------------------------------------------

NT_TEST(Path, Components) {
    NT_EXPECT(pathFileName("dir/sub/file.tar.gz") == "file.tar.gz");
    NT_EXPECT(pathFileName("dir\\file.txt") == "file.txt");
    NT_EXPECT(pathFileName("dir/") == "");
    NT_EXPECT(pathFileName("C:/") == "");
    NT_EXPECT(pathExtension("dir/file.tar.gz") == ".gz");
    NT_EXPECT(pathExtension("dir/.hidden") == "");
    NT_EXPECT(pathExtension("dir.d/file") == "");
    NT_EXPECT(pathStem("dir/file.tar.gz") == "file.tar");
    NT_EXPECT(pathStem(".hidden") == ".hidden");
    NT_EXPECT(pathParent("a/b/c") == "a/b");
    NT_EXPECT(pathParent("a/b/c/") == "a/b");
    NT_EXPECT(pathParent("a") == "");
    NT_EXPECT(pathParent("/a") == "/");
    NT_EXPECT(pathParent("C:/a") == "C:/");
    NT_EXPECT(pathParent("C:/") == "C:/");
    NT_EXPECT(pathParent("//server/share/x") == "//server/share/");
    NT_EXPECT(pathIsAbsolute("/x") && pathIsAbsolute("C:/x") && pathIsAbsolute("c:\\x") && pathIsAbsolute("//s/h/x"));
    NT_EXPECT(!pathIsAbsolute("x/y") && !pathIsAbsolute("C:x") && !pathIsAbsolute(""));
}

NT_TEST(Path, Normalize) {
    NT_EXPECT(pathNormalize("a//b/./c/") == "a/b/c");
    NT_EXPECT(pathNormalize("a\\b\\..\\c") == "a/c");
    NT_EXPECT(pathNormalize("../a/../../b") == "../../b");
    NT_EXPECT(pathNormalize("/../a") == "/a");
    NT_EXPECT(pathNormalize("C:\\x\\..\\..\\y") == "C:/y");
    NT_EXPECT(pathNormalize("a/..") == ".");
    NT_EXPECT(pathNormalize("") == "");
    NT_EXPECT(pathNormalize("/") == "/");
    NT_EXPECT(pathNormalize("\\\\server\\share\\a\\..") == "//server/share/");
    NT_EXPECT(pathJoin("a/b", "c/d") == "a/b/c/d");
    NT_EXPECT(pathJoin("a/b", "/c") == "/c");
    NT_EXPECT(pathJoin("a/b", "../c") == "a/c");
    NT_EXPECT(pathJoin("", "c") == "c");
    NT_EXPECT(pathReplaceExtension("dir/file.txt", ".png") == "dir/file.png");
    NT_EXPECT(pathReplaceExtension("dir/file.txt", "png") == "dir/file.png");
    NT_EXPECT(pathReplaceExtension("dir/file.txt", "") == "dir/file");
    NT_EXPECT(pathRelative("/a/b/c/d", "/a/b") == "c/d");
    NT_EXPECT(pathRelative("/a/x", "/a/b/c") == "../../x");
    NT_EXPECT(pathRelative("/a/b", "/a/b") == ".");
    NT_EXPECT(pathRelative("D:/x", "C:/x") == "D:/x");
    NT_EXPECT(pathEqual("a/./b//", "a\\b"));
}

// --- Files -----------------------------------------------------------------------------------

NT_TEST(FileSystem, ReadWriteSeek) {
    const String directory = makeTestDirectory("ReadWrite");
    const String path = pathJoin(directory, "data.bin");

    File file;
    NT_REQUIRE(file.open(path.cStr(), FileAccess::ReadWrite, FileOpen::CreateNew) == FileError::None);
    NT_EXPECT_EQ(file.write("hello, world", 12), 12u);
    NT_EXPECT_EQ(file.size(), 12u);
    NT_EXPECT_EQ(file.position(), 12u);
    NT_EXPECT(file.seek(7));
    char buffer[16] = {};
    NT_EXPECT_EQ(file.read(buffer, 16), 5u); // short read at the end
    NT_EXPECT(StringView(buffer, 5) == "world");
    NT_EXPECT_EQ(file.writeAt("H", 1, 0), 1u);
    NT_EXPECT_EQ(file.readAt(buffer, 5, 0), 5u);
    NT_EXPECT(StringView(buffer, 5) == "Hello");
    NT_EXPECT(file.seek(-5, SeekOrigin::End));
    NT_EXPECT_EQ(file.position(), 7u);
    NT_EXPECT(file.resize(5));
    NT_EXPECT_EQ(file.size(), 5u);
    NT_EXPECT(file.flush());
    file.close();

    NT_EXPECT(file.open(path.cStr(), FileAccess::Write, FileOpen::CreateNew) == FileError::AlreadyExists);
    NT_EXPECT(file.open(pathJoin(directory, "missing").cStr(), FileAccess::Read) == FileError::NotFound);
    NT_EXPECT(file.open(directory.cStr(), FileAccess::Read) == FileError::IsDirectory);

    String text;
    NT_EXPECT(readTextFile(path.cStr(), text) == FileError::None);
    NT_EXPECT(text == "Hello");
    NT_EXPECT(writeFileAtomic(path.cStr(), "replaced", 8) == FileError::None);
    NT_EXPECT(readTextFile(path.cStr(), text) == FileError::None);
    NT_EXPECT(text == "replaced");
    Array<u8> bytes;
    NT_EXPECT(readFile(path.cStr(), bytes) == FileError::None);
    NT_EXPECT_EQ(bytes.size(), 8u);
    deleteDirectory(directory.cStr(), true);
}

namespace {
struct WalkResult {
    u32 files = 0;
    u32 directories = 0;
    bool sawDeepFile = false;
};

bool countEntries(const char* relativePath, const DirectoryEntry& entry, void* user) {
    WalkResult* result = static_cast<WalkResult*>(user);
    (entry.isDirectory ? result->directories : result->files) += 1;
    if (pathEqual(relativePath, "a/b/deep.txt")) {
        result->sawDeepFile = entry.size == 4;
    }
    return true;
}
} // namespace

NT_TEST(FileSystem, Directories) {
    const String root = makeTestDirectory("Directories");
    NT_REQUIRE(createDirectory(pathJoin(root, "a/b/c").cStr(), true) == FileError::None);
    NT_EXPECT(createDirectory(pathJoin(root, "a/b").cStr(), true) == FileError::None); // already exists: fine
    NT_EXPECT(directoryExists(pathJoin(root, "a/b/c").cStr()));
    NT_EXPECT(writeText(pathJoin(root, "top.txt"), "top"));
    NT_EXPECT(writeText(pathJoin(root, "a/b/deep.txt"), "deep"));
    NT_EXPECT(fileExists(pathJoin(root, "top.txt").cStr()));
    NT_EXPECT(!fileExists(pathJoin(root, "a").cStr()));

    FileInfo info;
    NT_REQUIRE(fileInfo(pathJoin(root, "top.txt").cStr(), info) == FileError::None);
    NT_EXPECT_EQ(info.size, 3u);
    NT_EXPECT(!info.isDirectory);
    // Modification times are wall-clock (since 1970): somewhere after 2020.
    NT_EXPECT(info.modifiedTime > 1577836800ll * 1000000000ll);

    DirectoryIterator iterator;
    NT_REQUIRE(iterator.open(root.cStr()) == FileError::None);
    u32 count = 0;
    DirectoryEntry entry;
    while (iterator.next(entry)) {
        ++count;
        NT_EXPECT(StringView(entry.name) == "a" || StringView(entry.name) == "top.txt");
    }
    iterator.close();
    NT_EXPECT_EQ(count, 2u);
    NT_EXPECT(iterator.open(pathJoin(root, "top.txt").cStr()) == FileError::NotDirectory);

    WalkResult result;
    NT_EXPECT(walkDirectory(root.cStr(), true, &countEntries, &result) == FileError::None);
    NT_EXPECT_EQ(result.files, 2u);
    NT_EXPECT_EQ(result.directories, 3u);
    NT_EXPECT(result.sawDeepFile);

    NT_EXPECT(copyFile(pathJoin(root, "top.txt").cStr(), pathJoin(root, "copy.txt").cStr()) == FileError::None);
    NT_EXPECT(copyFile(pathJoin(root, "top.txt").cStr(), pathJoin(root, "copy.txt").cStr(), false) == FileError::AlreadyExists);
    NT_EXPECT(moveFile(pathJoin(root, "copy.txt").cStr(), pathJoin(root, "a/moved.txt").cStr()) == FileError::None);
    NT_EXPECT(!fileExists(pathJoin(root, "copy.txt").cStr()));
    NT_EXPECT(fileExists(pathJoin(root, "a/moved.txt").cStr()));

    NT_EXPECT(deleteDirectory(pathJoin(root, "a").cStr()) == FileError::NotEmpty);
    NT_EXPECT(deleteFile(pathJoin(root, "a").cStr()) == FileError::IsDirectory);
    NT_EXPECT(deleteDirectory(pathJoin(root, "a").cStr(), true) == FileError::None);
    NT_EXPECT(!directoryExists(pathJoin(root, "a").cStr()));
    NT_EXPECT(deleteFile(pathJoin(root, "missing").cStr()) == FileError::NotFound);
    NT_EXPECT(deleteDirectory(root.cStr(), true) == FileError::None);

    String cwd;
    NT_EXPECT(currentDirectory(cwd) == FileError::None);
    NT_EXPECT(pathIsAbsolute(cwd));
}

NT_TEST(FileSystem, MemoryMapping) {
    const String root = makeTestDirectory("Mapping");
    const String path = pathJoin(root, "mapped.bin");
    u8 data[5000];
    for (u32 i = 0; i < 5000; ++i) data[i] = static_cast<u8>(i * 7);
    NT_REQUIRE(writeFile(path.cStr(), data, sizeof(data)) == FileError::None);
    {
        MappedFile mapped;
        NT_REQUIRE(mapped.open(path.cStr()) == FileError::None);
        NT_EXPECT_EQ(mapped.size(), 5000u);
        NT_EXPECT(mapped.mutableData() == nullptr);
        bool same = true;
        for (u32 i = 0; i < 5000; ++i) same = same && mapped.data()[i] == data[i];
        NT_EXPECT(same);
    }
    {
        MappedFile mapped;
        NT_REQUIRE(mapped.open(path.cStr(), MapAccess::ReadWrite) == FileError::None);
        NT_REQUIRE(mapped.mutableData() != nullptr);
        mapped.mutableData()[10] = 0xAB;
    }
    Array<u8> bytes;
    NT_REQUIRE(readFile(path.cStr(), bytes) == FileError::None);
    NT_EXPECT_EQ(bytes[10], 0xABu);
    NT_EXPECT_EQ(bytes[11], data[11]);

    NT_REQUIRE(writeFile(path.cStr(), "", 0) == FileError::None);
    MappedFile empty;
    NT_EXPECT(empty.open(path.cStr()) == FileError::None);
    NT_EXPECT_EQ(empty.size(), 0u);
    empty.close();
    MappedFile missing;
    NT_EXPECT(missing.open(pathJoin(root, "missing").cStr()) == FileError::NotFound);
    deleteDirectory(root.cStr(), true);
}

NT_TEST(FileSystem, KnownFolders) {
    setApplicationName("NothonicsTests");
    String path;
    NT_REQUIRE(knownFolderPath(KnownFolder::UserData, path) == FileError::None);
    NT_EXPECT(directoryExists(path.cStr()));
#if !NT_PLATFORM_WEB
    NT_EXPECT(pathFileName(path) == "NothonicsTests"); // the Web has one application per page: /persistent
#endif
    NT_REQUIRE(knownFolderPath(KnownFolder::Cache, path) == FileError::None);
    NT_EXPECT(directoryExists(path.cStr()));
    NT_REQUIRE(knownFolderPath(KnownFolder::Temp, path) == FileError::None);
    NT_EXPECT(directoryExists(path.cStr()));
    NT_REQUIRE(knownFolderPath(KnownFolder::Executable, path) == FileError::None);
    NT_EXPECT(directoryExists(path.cStr()));
#if NT_PLATFORM_WINDOWS
    // Clean up the folders this test created.
    knownFolderPath(KnownFolder::UserData, path);
    deleteDirectory(path.cStr(), true);
    knownFolderPath(KnownFolder::Cache, path);
    deleteDirectory(String(pathParent(path)).cStr(), true);
#endif
    setApplicationName("Nothonics");
}

// --- File watching ---------------------------------------------------------------------------

NT_ASYNC_TEST(FileSystem, Watcher) {
    static String root;
    static FileWatcher watcher;
    static Array<FileChange> changes;
    auto saw = [](FileChangeType type, const char* name) {
        for (const FileChange& change : changes) {
            if (change.type == type && pathEqual(change.path, name)) return true;
        }
        return false;
    };
    switch (step) {
    case 0:
        root = makeTestDirectory("Watcher");
        createDirectory(pathJoin(root, "sub").cStr());
        changes.clear();
        NT_REQUIRE_ASYNC(watcher.start(root.cStr(), true) == FileError::None);
        return false;
    case 1:
        writeText(pathJoin(root, "sub/new.txt"), "x");
        return false;
    default:
        break;
    }
    watcher.poll(changes);
    // Give the OS up to 5 seconds to report each change (the Web reports them at once).
    static u32 phase = 0;
    static Instant phaseStart;
    if (step == 2) {
        phaseStart = Instant::now();
    }
    const bool waiting = phaseStart.elapsed().seconds() < 5.0;
    if (step == 2 || (!saw(FileChangeType::Added, "sub/new.txt") && waiting)) {
        return false;
    }
    if (phase == 0) {
        NT_EXPECT(saw(FileChangeType::Added, "sub/new.txt"));
        moveFile(pathJoin(root, "sub/new.txt").cStr(), pathJoin(root, "sub/renamed.txt").cStr());
        phase = 1;
        phaseStart = Instant::now();
        return false;
    }
    if (phase == 1) {
        if (!saw(FileChangeType::Renamed, "sub/renamed.txt") && waiting) return false;
        NT_EXPECT(saw(FileChangeType::Renamed, "sub/renamed.txt"));
        for (const FileChange& change : changes) {
            if (change.type == FileChangeType::Renamed) NT_EXPECT(pathEqual(change.oldPath, "sub/new.txt"));
        }
        deleteFile(pathJoin(root, "sub/renamed.txt").cStr());
        phase = 2;
        phaseStart = Instant::now();
        return false;
    }
    if (!saw(FileChangeType::Removed, "sub/renamed.txt") && waiting) return false;
    NT_EXPECT(saw(FileChangeType::Removed, "sub/renamed.txt"));
    watcher.stop();
    NT_EXPECT(!watcher.isWatching());
    deleteDirectory(root.cStr(), true);
    changes.clear();
    return true;
}

// --- Asynchronous IO -------------------------------------------------------------------------

NT_ASYNC_TEST(AsyncIo, WriteThenRead) {
    static String path;
    static AsyncFile file;
    static AsyncOperation write, read, beyond;
    static u8 source[100000];
    static u8 target[100000];
    static AsyncLoad load;
    pollAsyncIo(0.001);
    if (step == 0) {
        path = pathJoin(makeTestDirectory("Async"), "async.bin");
        for (u32 i = 0; i < sizeof(source); ++i) source[i] = static_cast<u8>(i ^ (i >> 8));
        NT_REQUIRE_ASYNC(file.open(path.cStr(), FileAccess::ReadWrite, FileOpen::CreateOrTruncate) == FileError::None);
        NT_EXPECT(asyncWrite(file, source, sizeof(source), 0, write));
        NT_EXPECT(write.pending()); // never completes inside the call
        return false;
    }
    if (write.pending()) {
        return false;
    }
    if (read.status == AsyncStatus::Idle) {
        NT_EXPECT(write.status == AsyncStatus::Completed);
        NT_EXPECT_EQ(write.bytesTransferred, sizeof(source));
        NT_EXPECT_EQ(file.size(), sizeof(source));
        NT_EXPECT(asyncRead(file, target, sizeof(target), 0, read));
        NT_EXPECT(asyncRead(file, target, 10, sizeof(source) + 50, beyond)); // past the end
        return false;
    }
    if (read.pending() || beyond.pending()) {
        return false;
    }
    if (load.status() == AsyncStatus::Idle) {
        NT_EXPECT(read.status == AsyncStatus::Completed);
        NT_EXPECT_EQ(read.bytesTransferred, sizeof(target));
        bool same = true;
        for (u32 i = 0; i < sizeof(source); ++i) same = same && source[i] == target[i];
        NT_EXPECT(same);
        NT_EXPECT(beyond.status == AsyncStatus::Completed);
        NT_EXPECT_EQ(beyond.bytesTransferred, 0u);
        file.close();
        NT_EXPECT(load.begin(path.cStr()));
        return false;
    }
    if (load.status() == AsyncStatus::Pending) {
        return false;
    }
    NT_EXPECT(load.status() == AsyncStatus::Completed);
    NT_EXPECT_EQ(load.data().size(), sizeof(source));
    NT_EXPECT(load.data().size() == sizeof(source) && load.data()[12345] == source[12345]);
    NT_EXPECT_EQ(pendingAsyncIo(), 0u);

#if !NT_PLATFORM_WEB // (the Web falls back to fetch for missing files; see WebFetch)
    AsyncLoad missing;
    NT_EXPECT(!missing.begin(String(pathJoin(pathParent(path), "missing.bin")).cStr()));
    NT_EXPECT(missing.status() == AsyncStatus::Failed && missing.error() == FileError::NotFound);
#endif
    deleteDirectory(String(pathParent(path)).cStr(), true);
    return true;
}

NT_ASYNC_TEST(AsyncIo, PersistentStorage) {
    static AsyncOperation load, save;
    static u32 callbacks = 0;
    pollAsyncIo(0.001);
    if (step == 0) {
        load.onComplete = [](AsyncOperation&, void*) { ++callbacks; };
        NT_EXPECT(beginPersistentLoad(load));
        return false;
    }
    if (load.pending()) {
        return false;
    }
    if (save.status == AsyncStatus::Idle) {
        NT_EXPECT(load.status == AsyncStatus::Completed);
        NT_EXPECT_EQ(callbacks, 1u);
        String folder;
        NT_EXPECT(knownFolderPath(KnownFolder::UserData, folder) == FileError::None);
        NT_EXPECT(writeText(pathJoin(folder, "persistent-test.txt"), "kept"));
        NT_EXPECT(beginPersistentSave(save));
        return false;
    }
    if (save.pending()) {
        return false;
    }
    NT_EXPECT(save.status == AsyncStatus::Completed);
    String folder;
    knownFolderPath(KnownFolder::UserData, folder);
    deleteFile(pathJoin(folder, "persistent-test.txt").cStr());
    const char* backend = persistentStorageBackend();
    NT_EXPECT(backend != nullptr && backend[0] != '\0');
    return true;
}

// An operation can go before the browser is done.
NT_ASYNC_TEST(AsyncIo, PersistentStorageWithoutOwner) {
    static u32 before = 0;
    static AsyncOperation after;
    pollAsyncIo();
    if (step == 0) {
        before = pendingAsyncIo();
        AsyncOperation gone;
        NT_EXPECT(beginPersistentSave(gone));
        releasePersistent(gone);
        NT_EXPECT(!gone.pending() && pendingAsyncIo() == before);
        releasePersistent(gone); // nothing to do
        NT_EXPECT(beginPersistentLoad(after)); // ends after the other one
        return false;
    }
    if (after.pending()) return false;
    NT_EXPECT(after.status == AsyncStatus::Completed);
    return true;
}

#if NT_PLATFORM_WEB

// fetch(): a data: URL works from any page (file:// pages cannot fetch files).
NT_ASYNC_TEST(AsyncIo, WebFetch) {
    static AsyncLoad good, bad;
    pollAsyncIo();
    if (step == 0) {
        NT_EXPECT(good.begin("data:text/plain,hello%20fetch"));
        NT_EXPECT(bad.begin("no-such-file-anywhere.bin"));
        return false;
    }
    if (good.status() == AsyncStatus::Pending || bad.status() == AsyncStatus::Pending) {
        return false;
    }
    NT_EXPECT(good.status() == AsyncStatus::Completed);
    NT_EXPECT_EQ(good.httpStatus(), 200);
    NT_EXPECT(StringView(reinterpret_cast<const char*>(good.data().data()), good.data().size()) == "hello fetch");
    NT_EXPECT(bad.status() == AsyncStatus::Failed);
    return true;
}

// Saved /persistent files come back after they are deleted from memory and loaded again.
NT_ASYNC_TEST(AsyncIo, WebPersistenceRoundTrip) {
    static AsyncOperation save, load;
    pollAsyncIo();
    if (step == 0) {
        createDirectory("/persistent/saves");
        NT_EXPECT(writeFile("/persistent/saves/slot1.dat", "level 7", 7) == FileError::None);
        NT_EXPECT(beginPersistentSave(save));
        return false;
    }
    if (save.pending()) {
        return false;
    }
    if (load.status == AsyncStatus::Idle) {
        NT_EXPECT(save.status == AsyncStatus::Completed);
        NT_EXPECT(deleteDirectory("/persistent/saves", true) == FileError::None);
        NT_EXPECT(!fileExists("/persistent/saves/slot1.dat"));
        NT_EXPECT(beginPersistentLoad(load));
        return false;
    }
    if (load.pending()) {
        return false;
    }
    NT_EXPECT(load.status == AsyncStatus::Completed);
    const StringView backend = persistentStorageBackend();
    consolePrint(ConsoleStream::Output, "    persistent storage: %s\n", persistentStorageBackend());
    if (backend != "none") {
        String text;
        NT_EXPECT(readTextFile("/persistent/saves/slot1.dat", text) == FileError::None);
        NT_EXPECT(text == "level 7");
    }
    // Leave the store empty for the next run.
    deleteDirectory("/persistent/saves", true);
    static AsyncOperation cleanup;
    beginPersistentSave(cleanup);
    return true;
}

#endif
