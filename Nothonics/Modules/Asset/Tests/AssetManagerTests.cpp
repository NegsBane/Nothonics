#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::asset;

namespace {

String makeTestDirectory(const char* name) {
    String temp;
    platform::knownFolderPath(platform::KnownFolder::Temp, temp);
    const String directory = platform::pathJoin(platform::pathJoin(temp, "NothonicsAssetTests"), name);
    platform::deleteDirectory(directory.cStr(), true);
    platform::createDirectory(directory.cStr(), true);
    return directory;
}

void writeText(const String& directory, const char* name, StringView text) {
    const String path = platform::pathJoin(directory, name);
    platform::createDirectory(String(platform::pathParent(path)).cStr());
    platform::writeFile(path.cStr(), text.data(), text.size());
}

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

struct JobSystem {
    JobSystem() { jobs::initialize(); }
    ~JobSystem() { jobs::shutdown(); }
};

// A number per line: "= 5" sets it, "+ name" adds another Sum, "file name" adds the number in a plain file.
struct Sum {
    i32 own = 0;
    i32 total = 0;
    Array<AssetHandle<Sum>> parts;
};
i32 g_finished = 0, g_unloaded = 0;
Atomic<i32> g_loaderRuns{0};

i32 parseNumber(StringView text) {
    i32 value = 0;
    for (const char c : text) {
        if (c >= '0' && c <= '9') value = value * 10 + (c - '0');
    }
    return value;
}

bool loadSum(Sum& sum, LoadContext& context) {
    g_loaderRuns.fetchAdd(1);
    StringView text(reinterpret_cast<const char*>(context.data().data()), context.data().size());
    bool complete = true;
    while (!text.empty()) {
        const usize end = text.find('\n');
        const StringView line = text.substr(0, end);
        text = end == StringView::kNotFound ? StringView() : text.substr(end + 1);
        if (line.startsWith("= ")) sum.own += parseNumber(line);
        else if (line.startsWith("+ ")) sum.parts.push(context.require<Sum>(context.besides(line.substr(2)).view()));
        else if (line.startsWith("file ")) {
            Span<const u8> data;
            if (context.file(line.substr(5), data)) sum.own += parseNumber({reinterpret_cast<const char*>(data.data()), data.size()});
            else complete = false;
        } else if (!line.empty()) {
            return context.fail("line not understood");
        }
    }
    return complete;
}

bool finishSum(Sum& sum, void*) {
    ++g_finished;
    sum.total = sum.own;
    for (const AssetHandle<Sum>& part : sum.parts) {
        if (part.get()) sum.total += part.get()->total;
    }
    return sum.total != 13;
}

void unloadSum(Sum&, void*) { ++g_unloaded; }

void setUp(AssetManager& assets) {
    g_finished = g_unloaded = 0;
    g_loaderRuns.store(0);
    registerLoaders(assets);
    assets.registerLoader<Sum>({.load = &loadSum, .finish = &finishSum, .unload = &unloadSum, .memoryUse = [](const Sum&) -> u64 { return 100; }, .user = nullptr});
}

i32 totalOf(const AssetHandle<Sum>& sum) { return sum.get() ? sum.get()->total : -1; }

} // namespace

NT_TEST(AssetId, OneSpellingPerPath) {
    NT_EXPECT(assetId("Textures/Rock.png").valid());
    NT_EXPECT(assetId("Textures/Rock.png") == assetId("./Textures\\Sand/../Rock.png"));
    NT_EXPECT(!(assetId("Textures/Rock.png") == assetId("Textures/rock.png")));
    const char* const rejected[] = {"", ".", "..", "../secret", "a/../../secret", "/etc", "C:/Windows", "C:x"};
    for (const char* bad : rejected) NT_EXPECT(!assetId(bad).valid());
}

NT_TEST(Package, RoundTrip) {
    const String path = platform::pathJoin(makeTestDirectory("Package"), "Test.ntpak");
    String longText;
    for (u32 i = 0; i < 500; ++i) longText.append("all work and no play ");
    PackageWriter writer;
    NT_REQUIRE(writer.open(path.cStr()));
    NT_EXPECT(writer.add("Text/Long.txt", bytesOf(longText.view())));
    NT_EXPECT(writer.add("Text/Copy.txt", bytesOf(longText.view())));
    NT_EXPECT(writer.add("Short.txt", bytesOf("abc")));
    NT_EXPECT(writer.add("Empty", {}));
    NT_EXPECT(!writer.add("./Short.txt", bytesOf("again")));
    NT_EXPECT(!writer.add("../Outside.txt", bytesOf("no")));
    NT_EXPECT(!platform::fileExists(path.cStr())); // not before it is complete
    NT_REQUIRE(writer.finish());

    Package package;
    NT_REQUIRE(package.open(path.cStr()));
    NT_EXPECT_EQ(package.count(), 4u);
    Array<u8> data;
    const char* const longNames[] = {"Text/Long.txt", "Text/Copy.txt"};
    for (const char* name : longNames) {
        const u32 index = package.find(assetId(name));
        NT_REQUIRE(index != Package::kNotFound);
        NT_EXPECT(package.name(index) == name);
        NT_EXPECT(package.read(index, data));
        NT_EXPECT(StringView(reinterpret_cast<const char*>(data.data()), data.size()) == longText.view());
    }
    NT_EXPECT(package.read(package.find(assetId("Short.txt")), data) && data.size() == 3);
    NT_EXPECT(package.read(package.find(assetId("Empty")), data) && data.empty());
    NT_EXPECT_EQ(package.find(assetId("Missing")), Package::kNotFound);
    package.close();

    Array<u8> file;
    platform::readFile(path.cStr(), file);
    NT_EXPECT(file.size() < longText.size()); // compressed, and the copy stored once
    // Damage is noticed: in the index when opening, in the data when reading.
    test::fuzz(file.span(), [&](Span<const u8> damaged) {
        Array<u8> copy;
        copy.resize(static_cast<u32>(damaged.size()));
        if (!damaged.empty()) __builtin_memcpy(copy.data(), damaged.data(), damaged.size());
        Package p;
        if (!p.open(move(copy))) return;
        for (u32 i = 0; i < p.count(); ++i) p.read(i, data);
    });
    file[40] = static_cast<u8>(file[40] ^ 1);
    NT_REQUIRE(package.open(move(file)));
    NT_EXPECT(!package.read(package.find(assetId("Text/Long.txt")), data));
}

NT_TEST(AssetManager, LoadsSharesAndUnloads) {
    const String directory = makeTestDirectory("Shares");
    writeText(directory, "Hello.txt", "hello");
    writeText(directory, "Sums/One.sum", "= 1");
    JobSystem system;
    AssetManager assets;
    setUp(assets);
    NT_REQUIRE(assets.mountDirectory(directory));
#if !NT_PLATFORM_WEB // there it would be a folder on the server
    NT_EXPECT(!assets.mountDirectory("no/such/folder"));
#endif

    AssetHandle<Blob> hello = assets.load<Blob>("Hello.txt");
    NT_EXPECT(hello.state() == AssetState::Loading && hello.get() == nullptr);
    AssetHandle<Sum> one = assets.load<Sum>("Sums/One.sum");
    AssetHandle<Sum> same = assets.load<Sum>("Sums/../Sums/One.sum");
    NT_EXPECT(one == same);
    NT_EXPECT_EQ(assets.loadingCount(), 2u);
    NT_REQUIRE(assets.finishLoading());
    NT_REQUIRE(hello.ready());
    NT_EXPECT(hello.get()->text() == "hello");
    NT_EXPECT_EQ(totalOf(one), 1);
    NT_EXPECT_EQ(g_loaderRuns.load(), 1);
    NT_EXPECT_EQ(assets.assetCount(), 2u);
    NT_EXPECT(assets.load<Sum>(assetId("Sums/One.sum")) == one);

    same.reset();
    assets.update();
    NT_EXPECT_EQ(g_unloaded, 0);
    one.reset();
    assets.update();
    NT_EXPECT_EQ(g_unloaded, 1);
    NT_EXPECT_EQ(assets.assetCount(), 1u);
    // Dropped while it is still loading
    assets.load<Sum>("Sums/One.sum");
    NT_EXPECT(assets.finishLoading());
    for (u32 i = 0; i < 3; ++i) assets.update();
    NT_EXPECT_EQ(assets.assetCount(), 1u);

    assets.shutdown();
    NT_EXPECT(hello.state() == AssetState::Empty && hello.get() == nullptr);
}

NT_TEST(AssetManager, ReportsFailures) {
    const String directory = makeTestDirectory("Failures");
    writeText(directory, "Bad.sum", "what");
    writeText(directory, "Unlucky.sum", "= 13");
    writeText(directory, "A.sum", "+ B.sum");
    writeText(directory, "B.sum", "= 2\n+ C.sum");
    writeText(directory, "C.sum", "= 3\n+ A.sum");
    writeText(directory, "Self.sum", "+ Self.sum");
    writeText(directory, "Tolerant.sum", "= 4\n+ Bad.sum");
    writeText(directory, "Picture.png", "not a picture");
    JobSystem system;
    AssetManager assets;
    setUp(assets);
    NT_REQUIRE(assets.mountDirectory(directory));
    NT_EXPECT(!assets.load<Sum>("../Bad.sum"));
    NT_EXPECT(!assets.load<i32>("Bad.sum")); // no loader
    const AssetHandle<Sum> unlucky = assets.load<Sum>("Unlucky.sum");
    NT_REQUIRE(assets.finishLoading(20.0));
    NT_EXPECT_EQ(g_unloaded, 1); // it had been given to `finish`
    const AssetHandle<Sum> missing = assets.load<Sum>("Missing.sum"), bad = assets.load<Sum>("Bad.sum");
    const AssetHandle<Sum> a = assets.load<Sum>("A.sum"), self = assets.load<Sum>("Self.sum"), tolerant = assets.load<Sum>("Tolerant.sum");
    const AssetHandle<Image> picture = assets.load<Image>("Picture.png");
    NT_REQUIRE(assets.finishLoading(20.0));
    NT_EXPECT(missing.state() == AssetState::Failed && bad.state() == AssetState::Failed && picture.state() == AssetState::Failed);
    NT_EXPECT(unlucky.state() == AssetState::Failed && unlucky.get() == nullptr);
    NT_EXPECT(self.state() == AssetState::Failed);
    NT_EXPECT(a.state() != AssetState::Loading); // the circle is broken somewhere
    NT_EXPECT_EQ(totalOf(tolerant), 4);
}

NT_TEST(AssetManager, DependenciesAndFilesComeFirst) {
    const String directory = makeTestDirectory("Dependencies");
    writeText(directory, "Sums/Top.sum", "= 1\n+ Middle.sum\n+ Deep/Leaf.sum");
    writeText(directory, "Sums/Middle.sum", "= 10\n+ Deep/Leaf.sum\nfile Number.txt\nfile Deep/Number.txt");
    writeText(directory, "Sums/Deep/Leaf.sum", "= 100");
    writeText(directory, "Sums/Number.txt", "1000");
    writeText(directory, "Sums/Deep/Number.txt", "5000");
    for (u32 threaded = 0; threaded < 2; ++threaded) {
        if (threaded) jobs::initialize();
        {
            AssetManager assets;
            setUp(assets);
            NT_REQUIRE(assets.mountDirectory(directory));
            const AssetHandle<Sum> top = assets.load<Sum>("Sums/Top.sum");
            NT_REQUIRE(assets.finishLoading());
            NT_EXPECT_EQ(totalOf(top), 1 + (10 + 100 + 6000) + 100);
            NT_EXPECT_EQ(g_finished, 3);
            NT_EXPECT_EQ(g_loaderRuns.load(), 4); // Middle twice: both files were asked for at once
            NT_EXPECT_EQ(assets.assetCount(), 3u);
        }
        NT_EXPECT_EQ(g_unloaded, 3);
        if (threaded) jobs::shutdown();
    }
}

NT_TEST(AssetManager, PackagesAndMountOrder) {
    const String directory = makeTestDirectory("Mounts");
    writeText(directory, "Loose/OnlyLoose.sum", "= 1");
    writeText(directory, "Loose/Both.sum", "= 2");
    const String path = platform::pathJoin(directory, "Game.ntpak");
    PackageWriter writer;
    NT_REQUIRE(writer.open(path.cStr()));
    writer.add("Both.sum", bytesOf("= 20"));
    writer.add("OnlyPackage.sum", bytesOf("= 30\nfile Number.txt"));
    writer.add("Number.txt", bytesOf("5"));
    NT_REQUIRE(writer.finish());
    JobSystem system;
    const String loose = platform::pathJoin(directory, "Loose");
    for (u32 packageLast = 0; packageLast < 2; ++packageLast) {
        AssetManager assets;
        setUp(assets);
        if (packageLast) NT_REQUIRE(assets.mountDirectory(loose));
        NT_REQUIRE(assets.mountPackage(path));
        if (!packageLast) NT_REQUIRE(assets.mountDirectory(loose));
        const AssetHandle<Sum> onlyLoose = assets.load<Sum>("OnlyLoose.sum"), both = assets.load<Sum>("Both.sum");
        const AssetHandle<Sum> onlyPackage = assets.load<Sum>(assetId("OnlyPackage.sum")); // the package knows the name
        NT_REQUIRE(assets.finishLoading());
        NT_EXPECT_EQ(totalOf(onlyLoose), 1);
        NT_EXPECT_EQ(totalOf(both), packageLast ? 20 : 2);
        NT_EXPECT_EQ(totalOf(onlyPackage), 35);
    }
#if !NT_PLATFORM_WEB
    AssetManager assets;
    NT_REQUIRE(assets.mountDirectory(loose));
    NT_EXPECT(assets.findPath(assetId("Both.sum")).empty());
    assets.scan();
    NT_EXPECT(assets.findPath(assetId("Both.sum")) == "Both.sum");
#endif
}

namespace {

// 40 files of 10 to 20 KB that do not get smaller, "Level0/A00.txt" to "Level3/D09.txt", each a number and noise.
String fileName(u32 i) { return String::format("Level%u/%c%02u.txt", i / 10, static_cast<char>('A' + i / 10), i % 10); }
void fileData(u32 i, u32 number, Array<u8>& out) {
    Pcg32 random(i + 1);
    out.clear();
    const String text = String::format("%u ", number);
    for (const char c : text.view()) out.push(static_cast<u8>(c));
    const u32 size = 10000 + random.nextU32() % 10000;
    while (out.size() < size) out.push(static_cast<u8>(random.nextU32() % 160 + 64));
}
bool writeParts(const String& path, u32 changed) {
    PackageWriter writer;
    if (!writer.open(path.cStr(), 64 * 1024)) return false;
    Array<u8> data;
    for (u32 i = 0; i < 40; ++i) {
        fileData(i, i == changed ? 1000 : i, data);
        if (!writer.add(fileName(i).view(), data.span())) return false;
    }
    return writer.finish();
}
i32 numberIn(const AssetHandle<Blob>& blob) {
    if (!blob.get()) return -1;
    const StringView text = blob.get()->text();
    return parseNumber(text.substr(0, text.find(' ')));
}

} // namespace

NT_TEST(Package, InParts) {
    const String directory = makeTestDirectory("Parts");
    const String path = platform::pathJoin(directory, "Web.ntpak");
    NT_REQUIRE(writeParts(path, kMaxU32));
    Package package;
    String error;
    NT_REQUIRE(package.open(path.cStr(), &error));
    NT_EXPECT_EQ(package.count(), 40u);
    NT_EXPECT(package.partCount() >= 6 && package.partCount() <= 20);
    Array<String> before;
    for (u32 p = 0; p < package.partCount(); ++p) {
        NT_EXPECT(package.partSize(p) <= 96 * 1024 && package.partSize(p) > 0);
        before.push(package.partPath(p));
        platform::FileInfo info;
        NT_EXPECT(platform::fileInfo(platform::pathJoin(directory, before.back()).cStr(), info) == platform::FileError::None);
        NT_EXPECT_EQ(info.size, static_cast<u64>(package.partSize(p)));
    }
    Array<u8> data, expected;
    for (u32 i = 0; i < 40; ++i) {
        fileData(i, i, expected);
        const u32 index = package.find(assetId(fileName(i).view()));
        NT_REQUIRE(index != Package::kNotFound);
        NT_EXPECT(package.read(index, data) && data.size() == expected.size() && __builtin_memcmp(data.data(), expected.data(), data.size()) == 0);
    }
    // Another version with one other file: all parts but one keep their names, and the old one is gone.
    package.close();
    NT_REQUIRE(writeParts(path, 17));
    NT_REQUIRE(package.open(path.cStr(), &error));
    u32 same = 0;
    for (u32 p = 0; p < package.partCount(); ++p) {
        for (const String& old : before) same += old == package.partPath(p);
    }
    NT_EXPECT(same >= package.partCount() - 2);
    u32 left = 0;
    for (const String& old : before) left += platform::fileExists(platform::pathJoin(directory, old).cStr());
    NT_EXPECT_EQ(left, same);
    // Damaged indexes are noticed.
    Array<u8> file;
    platform::readFile(path.cStr(), file);
    for (u32 i = 0; i < 64; ++i) {
        Array<u8> damaged = file;
        damaged[i * (file.size() / 64)] ^= 0x10;
        Package other;
        NT_EXPECT(!other.open(move(damaged)));
    }
}

NT_TEST(AssetManager, PartsArriveWhenTheyAreNeeded) {
    const String directory = makeTestDirectory("Streamed");
    const String path = platform::pathJoin(directory, "Web.ntpak");
    NT_REQUIRE(writeParts(path, kMaxU32));
    JobSystem system;
    {
        AssetManagerDesc desc;
        desc.partMemory = 200 * 1024; // two or three
        AssetManager assets(desc);
        setUp(assets);
        NT_REQUIRE(assets.mountPackage(path));
        const AssetHandle<Blob> one = assets.load<Blob>("Level1/B03.txt");
        assets.update();
        NT_EXPECT(assets.downloads().wanted > 0 && assets.downloads().wanted < 100 * 1024); // only its own part
        NT_REQUIRE(assets.finishLoading());
        NT_EXPECT_EQ(numberIn(one), 13);
        assets.update();
        NT_EXPECT(assets.downloads().finished());
        // All, several times over: parts come and go.
        for (u32 round = 0; round < 3; ++round) {
            Array<AssetHandle<Blob>> all;
            for (u32 i = 0; i < 40; ++i) all.push(assets.load<Blob>(fileName(i).view()));
            NT_REQUIRE(assets.finishLoading());
            for (u32 i = 0; i < 40; ++i) NT_EXPECT_EQ(numberIn(all[i]), static_cast<i32>(i));
        }
    }
}

namespace {

struct PartRepair {
    String directory, path, lostPath, hurtPath;
    Array<u8> lostData, hurtData;
    JobSystem system;
    UniquePtr<AssetManager> assets;
    AssetHandle<Blob> first, middle, last;
    Instant start;
    bool repaired = false, lostIsBack = false;
};

} // namespace

// One part is missing, and one damaged. (Trying again takes some seconds. Across frames, because browsers fetch between them.)
NT_ASYNC_TEST(AssetManager, PartsAreTriedAgain) {
    static PartRepair* r = nullptr;
    const auto finish = [&] {
        r->first = r->middle = r->last = {};
        r->assets.reset();
        deleteObject(heapAllocator(), r);
        r = nullptr;
        return true;
    };
    if (step == 0) {
        r = newObject<PartRepair>(heapAllocator());
        r->directory = makeTestDirectory("Repaired");
        r->path = platform::pathJoin(r->directory, "Web.ntpak");
        Package package;
        if (!NT_EXPECT(writeParts(r->path, kMaxU32) && package.open(r->path.cStr()))) return finish();
        const u32 lost = package.partOf(package.find(assetId(fileName(0).view()))), hurt = package.partOf(package.find(assetId(fileName(39).view())));
        r->lostPath = platform::pathJoin(r->directory, package.partPath(lost));
        r->hurtPath = platform::pathJoin(r->directory, package.partPath(hurt));
        platform::readFile(r->lostPath.cStr(), r->lostData);
        platform::readFile(r->hurtPath.cStr(), r->hurtData);
        platform::deleteFile(r->lostPath.cStr());
        Array<u8> wrong = r->hurtData;
        wrong[wrong.size() / 2] ^= 1;
        platform::writeFile(r->hurtPath.cStr(), wrong.data(), wrong.size());
        r->assets = makeUnique<AssetManager>();
        setUp(*r->assets);
        if (!NT_EXPECT(r->assets->mountPackage(r->path))) return finish();
        r->first = r->assets->load<Blob>(fileName(0).view());
        r->middle = r->assets->load<Blob>(fileName(20).view());
        r->last = r->assets->load<Blob>(fileName(39).view());
        r->start = Instant::now();
        return false;
    }
    jobs::runMainThreadJobs(); // as in every frame of a game: without threads, the jobs run here
    r->assets->update();
    if (!r->repaired && r->start.elapsed().seconds() > 0.2) { // the damaged one is good at the next try
        platform::writeFile(r->hurtPath.cStr(), r->hurtData.data(), r->hurtData.size());
        r->repaired = true;
    }
    if (r->assets->loadingCount() > 0 && r->start.elapsed().seconds() < 20.0) return false;
    if (r->lostIsBack) {
        NT_EXPECT_EQ(numberIn(r->first), 0);
        return finish();
    }
    NT_EXPECT_EQ(numberIn(r->middle), 20);
    NT_EXPECT_EQ(numberIn(r->last), 39);
    NT_EXPECT(r->first.state() == AssetState::Failed);
    platform::writeFile(r->lostPath.cStr(), r->lostData.data(), r->lostData.size());
    r->assets->reload(fileName(0).view());
    r->lostIsBack = true;
    r->start = Instant::now();
    return false;
}

NT_TEST(AssetManager, PrefetchesFolders) {
    const String directory = makeTestDirectory("Prefetch");
    const String path = platform::pathJoin(directory, "Web.ntpak");
    NT_REQUIRE(writeParts(path, kMaxU32));
    AssetManager assets;
    setUp(assets);
    NT_REQUIRE(assets.mountPackage(path));
    assets.prefetch("Level2");
    const u64 wanted = assets.downloads().wanted;
    NT_EXPECT(wanted > 100 * 1024 && wanted < 400 * 1024);
    const Instant start = Instant::now();
    while (!assets.downloads().finished() && start.elapsed().seconds() < 10.0) {
        assets.update();
        platform::pollAsyncIo(0.002);
    }
    NT_EXPECT(assets.downloads().finished());
    // Its files are gone, but what is in memory is enough.
    Package package;
    NT_REQUIRE(package.open(path.cStr()));
    for (u32 p = 0; p < package.partCount(); ++p) platform::deleteFile(platform::pathJoin(directory, package.partPath(p)).cStr());
    const AssetHandle<Blob> there = assets.load<Blob>(fileName(25).view());
    NT_REQUIRE(assets.finishLoading());
    NT_EXPECT_EQ(numberIn(there), 25);
}

NT_TEST(AssetManager, MemoryBudgetKeepsUnusedAssets) {
    const String directory = makeTestDirectory("Budget");
    for (u32 i = 0; i < 4; ++i) writeText(directory, String::format("%u.sum", i).cStr(), "= 1");
    AssetManager assets({.hotReload = false, .maxReads = 1, .finishSeconds = 0.0, .memoryBudget = 250}); // two and a half Sums
    setUp(assets);
    NT_REQUIRE(assets.mountDirectory(directory));
    AssetHandle<Sum> sums[4];
    for (u32 i = 0; i < 4; ++i) sums[i] = assets.load<Sum>(String::format("%u.sum", i).view());
    NT_REQUIRE(assets.finishLoading());
    NT_EXPECT_EQ(assets.memoryUsed(), 400u);
    sums[1].reset();
    assets.update();
    NT_EXPECT_EQ(assets.memoryUsed(), 300u); // over the budget
    sums[0].reset();
    assets.update();
    NT_EXPECT_EQ(assets.memoryUsed(), 200u);
    sums[2].reset();
    sums[3].reset();
    assets.update();
    NT_EXPECT_EQ(assets.memoryUsed(), 200u); // kept
    const i32 runs = g_loaderRuns.load();
    sums[3] = assets.load<Sum>("3.sum");
    NT_EXPECT(sums[3].ready());
    NT_EXPECT_EQ(g_loaderRuns.load(), runs);
}

NT_ASYNC_TEST(AssetManager, HotReload) {
    static AssetManager* assets;
    static String directory;
    static AssetHandle<Sum> top, broken;
    static u32 phase;
    static Instant phaseStart;
    if (step == 0) {
        directory = makeTestDirectory("HotReload");
        writeText(directory, "Top.sum", "= 1\n+ Leaf.sum");
        writeText(directory, "Leaf.sum", "= 10\nfile Number.txt");
        writeText(directory, "Number.txt", "100");
        writeText(directory, "Broken.sum", "what");
        assets = newObject<AssetManager>(heapAllocator(), AssetManagerDesc{.hotReload = true});
        setUp(*assets);
        NT_REQUIRE_ASYNC(assets->mountDirectory(directory));
        top = assets->load<Sum>("Top.sum");
        broken = assets->load<Sum>("Broken.sum");
        phase = 0;
        phaseStart = Instant::now();
        return false;
    }
    assets->update();
    const auto next = [] {
        ++phase;
        phaseStart = Instant::now();
    };
    const auto finish = [] {
        top.reset();
        broken.reset();
        deleteObject(heapAllocator(), assets);
        directory = String();
        return true;
    };
    if (phaseStart.elapsed().seconds() > 10.0) {
        NT_EXPECT(!"the change was not noticed");
        return finish();
    }
    switch (phase) {
    case 0:
        if (totalOf(top) == 111 && broken.state() == AssetState::Failed) {
            writeText(directory, "Number.txt", "200"); // reaches the top through a file and a dependency
            next();
        }
        return false;
    case 1:
        if (totalOf(top) == 211) {
            NT_EXPECT_EQ(top.version(), 2u);
            writeText(directory, "Broken.sum", "= 7");
            next();
        }
        return false;
    case 2:
        if (totalOf(broken) == 7) {
            writeText(directory, "Broken.sum", "what again");
            next();
        }
        return false;
    default:
        if (phaseStart.elapsed().seconds() < 0.5) return false;
        NT_EXPECT_EQ(totalOf(broken), 7); // a mistake leaves the old one in place
        return finish();
    }
}

NT_TEST(AssetManager, HandlesFromManyThreads) {
    const String directory = makeTestDirectory("Threads");
    for (u32 i = 0; i < 16; ++i) writeText(directory, String::format("%u.sum", i).cStr(), "= 1");
    JobSystem system;
    AssetManager assets;
    setUp(assets);
    NT_REQUIRE(assets.mountDirectory(directory));
    struct Shared {
        AssetManager* assets;
        Atomic<u32> wrong{0};
    } shared{&assets};
    jobs::Counter done;
    for (u32 j = 0; j < 32; ++j) {
        jobs::submit({[](void* data) {
                          Shared& s = *static_cast<Shared*>(data);
                          for (u32 i = 0; i < 400; ++i) {
                              AssetHandle<Sum> sum = s.assets->load<Sum>(String::format("%u.sum", i % 16).view());
                              AssetHandle<Sum> copy = sum; // NOLINT(performance-unnecessary-copy-initialization): counts references
                              if (!copy || copy.state() == AssetState::Failed) s.wrong.fetchAdd(1u);
                          }
                      },
                      &shared, "handles"},
                     &done);
    }
    while (done.value() > 0) {
        assets.update();
        jobs::runMainThreadJobs();
    }
    jobs::waitForCounter(done);
    NT_EXPECT(assets.finishLoading());
    NT_EXPECT_EQ(shared.wrong.load(), 0u);
    for (u32 i = 0; i < 3; ++i) assets.update();
    NT_EXPECT_EQ(assets.assetCount(), 0u);
    NT_EXPECT_EQ(assets.memoryUsed(), 0u);
}
