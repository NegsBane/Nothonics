#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

// Version 1 had a height, version 2 added a name, version 3 has the height in centimeters.
bool addName(Span<const u8> older, Array<u8>& newer) {
    BinaryReader in(older);
    BinaryWriter out;
    out.write(in.read<f32>());
    out.writeString("Oak");
    for (const u8 b : out.bytes()) newer.push(b);
    return !in.failed();
}
bool toCentimeters(Span<const u8> older, Array<u8>& newer) {
    BinaryReader in(older);
    BinaryWriter out;
    out.write(static_cast<u32>(in.read<f32>() * 100.0f + 0.5f));
    out.writeString(in.readString());
    for (const u8 b : out.bytes()) newer.push(b);
    return !in.failed();
}
constexpr FileUpgrade kUpgrades[] = {&addName, &toCentimeters};
constexpr FileFormat kTree{fileType("TREE"), 3, 1, kUpgrades};

} // namespace

NT_TEST(VersionedFile, UpgradesOlderFiles) {
    Array<u8> files[3];
    BinaryWriter first, second, third;
    first.write(2.5f);
    second.write(2.5f), second.writeString("Oak");
    third.write(250u), third.writeString("Oak");
    writeVersionedFile({kTree.type, 1, 1, {}}, first.bytes(), files[0]);
    writeVersionedFile({kTree.type, 2, 2, {}}, second.bytes(), files[1]);
    writeVersionedFile(kTree, third.bytes(), files[2]);
    for (u32 i = 0; i < 3; ++i) {
        NT_EXPECT_EQ(versionOfFile(files[i].span()), i + 1);
        NT_EXPECT(isVersionedFile(kTree, files[i].span()));
        VersionedFile file;
        String error;
        NT_REQUIRE(file.open(kTree, files[i].span(), &error));
        BinaryReader in(file.content());
        NT_EXPECT_EQ(in.read<u32>(), 250u);
        NT_EXPECT(in.readString() == "Oak" && in.atEnd() && !in.failed());
    }
}

NT_TEST(VersionedFile, RefusesOthers) {
    BinaryWriter content;
    content.write(1.0f);
    Array<u8> file;
    VersionedFile opened;
    String error;
    writeVersionedFile({kTree.type, 4, 4, {}}, content.bytes(), file);
    NT_EXPECT(!opened.open(kTree, file.span(), &error) && error.view().contains("newer"));
    writeVersionedFile({kTree.type, 1, 1, {}}, content.bytes(), file);
    NT_EXPECT(!opened.open({kTree.type, 2, 2, {}}, file.span(), &error) && error.view().contains("too old"));
    NT_EXPECT(!opened.open({fileType("ROCK"), 1, 1, {}}, file.span(), &error));
    file.back() ^= 1;
    NT_EXPECT(!opened.open(kTree, file.span(), &error) && error == "damaged");
    file.pop();
    NT_EXPECT(!opened.open(kTree, file.span(), &error) && error == "cut off");
    writeVersionedFile({kTree.type, 1, 1, {}}, {}, file); // the upgrade notices
    NT_EXPECT(!opened.open(kTree, file.span(), &error) && opened.content().empty());
    writeVersionedFile(kTree, content.bytes(), file);
    test::fuzz(file.span(), [](Span<const u8> damaged) {
        VersionedFile f;
        f.open(kTree, damaged);
    });
}
