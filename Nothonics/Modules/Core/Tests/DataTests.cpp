#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Reflection.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace demo {

enum class Quality : u8 { Low, Medium, High };

struct Color {
    f32 r = 0, g = 0, b = 0;
};

struct Settings {
    bool fullscreen = false;
    i32 width = 1280;
    u16 refreshRate = 60;
    f32 volume = 0.8f;
    f64 gravity = 9.80665;
    Quality quality = Quality::Medium;
    String playerName;
    Color tint;
};

} // namespace demo

NT_REFLECT_ENUM_BEGIN(demo::Quality)
    NT_REFLECT_ENUM_VALUE(Low)
    NT_REFLECT_ENUM_VALUE(Medium)
    NT_REFLECT_ENUM_VALUE(High)
NT_REFLECT_ENUM_END()

NT_REFLECT_STRUCT_BEGIN(demo::Color)
    NT_REFLECT_FIELD(r, nt::attr::range(0, 1))
    NT_REFLECT_FIELD(g, nt::attr::range(0, 1))
    NT_REFLECT_FIELD(b, nt::attr::range(0, 1))
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(demo::Settings)
    NT_REFLECT_FIELD(fullscreen)
    NT_REFLECT_FIELD(width, nt::attr::range(320, 7680), nt::attr::units("px"))
    NT_REFLECT_FIELD(refreshRate)
    NT_REFLECT_FIELD(volume, nt::attr::range(0, 1), nt::attr::tooltip("Master volume"))
    NT_REFLECT_FIELD(gravity)
    NT_REFLECT_FIELD(quality)
    NT_REFLECT_FIELD(playerName)
    NT_REFLECT_FIELD(tint)
NT_REFLECT_STRUCT_END()

NT_TEST(Reflection, DescribesTypes) {
    const TypeInfo& type = typeOf<demo::Settings>();
    NT_EXPECT(type.name == "demo::Settings");
    NT_EXPECT_EQ(type.kind, TypeKind::Struct);
    NT_EXPECT_EQ(type.fields.size(), 8u);
    NT_EXPECT_EQ(type.size, static_cast<u32>(sizeof(demo::Settings)));

    const FieldInfo* volume = type.findField("volume");
    NT_REQUIRE(volume != nullptr);
    NT_EXPECT(volume->type == &typeOf<f32>());
    const Attribute* range = volume->findAttribute("range");
    NT_REQUIRE(range != nullptr);
    NT_EXPECT_EQ(range->number1, 1.0);
    NT_EXPECT(volume->findAttribute("tooltip")->text == "Master volume");
    NT_EXPECT(type.findField("refreshRate")->attributes.empty());

    demo::Settings settings;
    *static_cast<f32*>(volume->pointer(&settings)) = 0.25f;
    NT_EXPECT_EQ(settings.volume, 0.25f);

    const TypeInfo& quality = typeOf<demo::Quality>();
    NT_EXPECT_EQ(quality.kind, TypeKind::Enum);
    NT_EXPECT(quality.enumName(2) == "High");
    i64 value = 0;
    NT_EXPECT(quality.enumValue("Low", value) && value == 0);
    NT_EXPECT(typeOf<demo::Color>().findField("g")->type->kind == TypeKind::Float);
}

NT_TEST(BinaryStream, RoundTrip) {
    BinaryWriter writer;
    writer.write<u32>(0xDEADBEEF);
    writer.write<f64>(3.5);
    writer.writeVarU64(300);
    writer.writeVarI64(-2);
    writer.writeString("hello");
    NT_EXPECT_EQ(writer.size(), 4u + 8u + 2u + 1u + 6u);

    BinaryReader reader(writer.bytes());
    NT_EXPECT_EQ(reader.read<u32>(), 0xDEADBEEFu);
    NT_EXPECT_EQ(reader.read<f64>(), 3.5);
    NT_EXPECT_EQ(reader.readVarU64(), 300u);
    NT_EXPECT_EQ(reader.readVarI64(), -2);
    NT_EXPECT(reader.readString() == "hello");
    NT_EXPECT(reader.atEnd());
    NT_EXPECT(!reader.failed());
    NT_EXPECT_EQ(reader.read<u32>(), 0u); // past the end
    NT_EXPECT(reader.failed());
}

NT_TEST(Json, ParseDocument) {
    JsonDocument document;
    const char* text = R"({
        "name": "Nothonics", "version": 1.5, "tags": ["engine", "c++", "\u00e9\ud83d\ude00"],
        "nested": {"empty": [], "flag": true, "nothing": null},
        "escapes": "line\nbreak \"quoted\" \\ slash\/"
    })";
    NT_REQUIRE(document.parse(text));
    const JsonValue& root = document.root();
    NT_EXPECT(root.isObject());
    NT_EXPECT_EQ(root.size(), 5u);
    NT_EXPECT(root["name"].asString() == "Nothonics");
    NT_EXPECT_EQ(root["version"].asNumber(), 1.5);
    NT_EXPECT_EQ(root["tags"].size(), 3u);
    NT_EXPECT(root["tags"][1].asString() == "c++");
    NT_EXPECT(root["tags"][2].asString() == "\xC3\xA9\xF0\x9F\x98\x80");
    NT_EXPECT(root["nested"]["flag"].asBool());
    NT_EXPECT(root["nested"]["nothing"].isNull());
    NT_EXPECT_EQ(root["nested"]["empty"].size(), 0u);
    NT_EXPECT(root["escapes"].asString() == "line\nbreak \"quoted\" \\ slash/");
    NT_EXPECT(root["missing"].isNull());
    NT_EXPECT(root["tags"][99].isNull());
}

NT_TEST(Json, Errors) {
    JsonDocument document;
    NT_EXPECT(!document.parse("{\"a\": 1,}"));
    NT_EXPECT(!document.parse("[1, 2"));
    NT_EXPECT(!document.parse("01"));
    NT_EXPECT(!document.parse("\"tab\there\""));
    NT_EXPECT(!document.parse("{} extra"));
    NT_EXPECT(!document.parse("{\n  \"a\": tru\n}"));
    NT_EXPECT_EQ(document.error().line, 2u);
    NT_EXPECT(document.root().isNull());
    NT_EXPECT(document.parse("  -0.5e2 "));
    NT_EXPECT_EQ(document.root().asNumber(), -50.0);
}

NT_TEST(Json, WriterOutput) {
    String text;
    JsonWriter writer(text);
    writer.beginObject()
        .key("a").integer(1)
        .key("b").beginArray().boolean(true).null().number(0.1).number(__builtin_inf()).endArray()
        .key("s").string("say \"hi\"\n")
        .key("e").beginObject().endObject()
        .endObject();
    NT_EXPECT(writer.isComplete());
    NT_EXPECT(text == R"({"a":1,"b":[true,null,0.1,null],"s":"say \"hi\"\n","e":{}})");

    String pretty;
    JsonWriter prettyWriter(pretty, true);
    prettyWriter.beginArray().integer(1).integer(2).endArray();
    NT_EXPECT(pretty == "[\n  1,\n  2\n]");
}

NT_TEST(Json, ReflectionRoundTrip) {
    demo::Settings settings;
    settings.fullscreen = true;
    settings.width = 2560;
    settings.volume = 0.1f;
    settings.quality = demo::Quality::High;
    settings.playerName = "Ada";
    settings.tint = demo::Color{1.0f, 0.5f, 0.25f};

    String text;
    JsonWriter writer(text);
    writeJson(writer, settings);
    NT_EXPECT(text.view().contains("\"volume\":0.1,"));
    NT_EXPECT(text.view().contains("\"quality\":\"High\""));
    NT_EXPECT(text.view().contains("\"tint\":{\"r\":1,\"g\":0.5,\"b\":0.25}"));

    JsonDocument document;
    NT_REQUIRE(document.parse(text));
    demo::Settings loaded;
    NT_EXPECT(readJson(document.root(), loaded));
    NT_EXPECT(loaded.fullscreen);
    NT_EXPECT_EQ(loaded.width, 2560);
    NT_EXPECT_EQ(loaded.volume, 0.1f);
    NT_EXPECT_EQ(loaded.gravity, 9.80665);
    NT_EXPECT(loaded.quality == demo::Quality::High);
    NT_EXPECT(loaded.playerName == "Ada");
    NT_EXPECT_EQ(loaded.tint.b, 0.25f);

    // Partial input leaves other fields alone; wrong types are reported.
    NT_REQUIRE(document.parse(R"({"width": 800, "fullscreen": "yes"})"));
    NT_EXPECT(!readJson(document.root(), loaded));
    NT_EXPECT_EQ(loaded.width, 800);
    NT_EXPECT(loaded.fullscreen);
}

NT_TEST(Json, DamagedInput) {
    const StringView text = "{\"a\":[1,2.5e3,true,null,\"x\\u00e9\\n\"],\"b\":{\"c\":-1}}";
    test::fuzz({reinterpret_cast<const u8*>(text.data()), text.size()}, [](Span<const u8> bytes) {
        JsonDocument document;
        document.parse(StringView(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
        document.root()["a"][0u].asInt();
    });
    JsonDocument huge;
    NT_REQUIRE(huge.parse("[1e300, -1e300, 7.9]"));
    NT_EXPECT_EQ(huge.root()[0u].asInt(-1), i64{-1});
    NT_EXPECT_EQ(huge.root()[1u].asInt(-1), i64{-1});
    NT_EXPECT_EQ(huge.root()[2u].asInt(-1), i64{7});
}
