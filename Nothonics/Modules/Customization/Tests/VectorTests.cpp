#include <Nothonics/Core/Log.h>
#include <Nothonics/Customization/Chance.h>
#include <Nothonics/Customization/Editor.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Test/Test.h>

// The same cases for the engine and for web pages (Web/test.cjs): what goes in, what is done, and what comes out. The engine says
// what is right. After a change that is meant:
//   CustomizationTests --filter=Vectors.Fill --argument=<…/Tests/vectors/cases.json>
// writes what comes out now into the file; then look at the difference.

using namespace nt;
using namespace nt::custom;

namespace {

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
constexpr char kCases[] = {
#embed "vectors/cases.json"
};
#pragma clang diagnostic pop

struct Runner {
    const Catalog& catalog;
    const JsonValue& in;
    JsonWriter& out;

    Config config() const {
        Config read;
        read.read(in["config"], catalog);
        return read;
    }
    Array<Name> list(const char* key) const {
        Array<Name> all;
        for (const JsonValue& one : in[key].items()) all.push(Name(one.asString()));
        return all;
    }
    Name name(const char* key) const { return Name(in[key].asString()); }
    void ids(const char* key, Span<const Name> all) {
        out.key(key).beginArray();
        for (const Name one : all) out.string(one.view());
        out.endArray();
    }
    void fired(Span<const Fired> all) {
        out.key("fired").beginArray();
        for (const Fired& one : all) out.beginObject().key("rule").string(one.rule->id.view()).key("back").boolean(one.back), ids("changed", one.changed.span()), out.endObject();
        out.endArray();
    }
    void person(const Config& one) { one.write(out.key("config"), catalog); }
    static JsonWriter& rounded(JsonWriter& writer, f64 number) { return writer.number(floor(number * 10000.0 + 0.5) / 10000.0); }

    void edit() {
        Editor editor(catalog, config());
        out.beginArray();
        for (const JsonValue& step : in["steps"].items()) {
            const StringView what = step[0u].asString();
            const Name id(step[1u].asString());
            bool done = true;
            if (what == "set") {
                const u32 place = catalog.find(id);
                Value value;
                done = place != kNoFeature && readValue(step[2u], editor.sheet().features[place], value) && editor.set(id, move(value));
            } else if (what == "reset") editor.reset(id);
            else if (what == "begin") editor.begin();
            else if (what == "end") editor.end();
            else if (what == "cancel") editor.cancel();
            else if (what == "undo") done = editor.undo();
            else if (what == "redo") done = editor.redo();
            else if (what == "add") done = editor.addLayer(id, readLayer(step[2u], editor.sheet().features[catalog.find(id)])) >= 0;
            else if (what == "copy") done = editor.copyLayer(id, static_cast<u32>(step[2u].asInt())) >= 0;
            else if (what == "remove") done = editor.removeLayer(id, static_cast<u32>(step[2u].asInt()));
            else if (what == "move") done = editor.moveLayer(id, static_cast<u32>(step[2u].asInt()), static_cast<i32>(step[3u].asInt())) >= 0;
            else if (what == "layer") done = editor.setLayer(id, static_cast<u32>(step[2u].asInt()), Name(step[3u].asString()), step[4u].asNumber(), step[4u].asString());
            else if (what == "lock") editor.lock(id, step[2u].asBool(true));
            else if (what == "random") {
                RandomOptions options;
                options.seed = static_cast<u32>(step[2u].asInt());
                if (!id.isEmpty()) options.scope = {&id, 1};
                editor.random(options);
            } else if (what == "preset") {
                for (const Preset& one : catalog.presets()) {
                    if (one.id == id) editor.preset(one);
                }
            } else if (what == "become") done = editor.become(id, Name(step[2u].asString()));
            else if (what == "saved") editor.markSaved();
            out.beginObject().key("done").boolean(done), person(editor.config()), fired(editor.fired().span()), ids("lost", editor.lost().span());
            out.key("undo").string(editor.undoName()).key("redo").string(editor.redoName()).key("unsaved").boolean(editor.changedSinceSaved()).endObject();
        }
        out.endArray();
    }

    // False: there is no such thing to do
    bool run(StringView op) {
        if (op == "chance") {
            Chance chance(static_cast<u32>(in["seed"].asInt()), in["name"].asString());
            out.beginArray();
            for (u32 i = 0; i < 4; ++i) out.number(chance.next());
            out.number(chance.bell()).integer(chance.below(7)).endArray();
        } else if (op == "problems") {
            out.beginArray();
            for (const String& one : catalog.problems()) out.string(one.view());
            out.endArray();
        } else if (op == "sheet") {
            const Sheet& sheet = *catalog.sheet(name("species"), name("sex"));
            out.beginObject().key("categories").beginArray();
            for (const Category& one : catalog.categories()) out.string(one.id.view());
            out.endArray().key("features").beginArray();
            for (const Feature& f : sheet.features) {
                out.beginObject().key("id").string(f.id.view()).key("name").string(f.name).key("available").boolean(f.available).key("min").number(f.min).key("max").number(f.max).key("default");
                writeValue(out, f, usual(f));
                out.key("options").beginArray();
                for (const Option& one : f.options) out.string(one.id.view());
                out.endArray().key("swatches").beginArray();
                for (const u32 one : f.swatches) out.string(writeColor(one).view());
                out.endArray().endObject();
            }
            out.endArray().endObject();
        } else if (op == "read") config().write(out, catalog);
        else if (op == "traits") {
            const Config one = config();
            const Traits traits(catalog, one);
            out.beginObject().key("values").beginObject();
            for (u32 i = 0; i < traits.values().size(); ++i) {
                const Feature& f = traits.sheet().features[i];
                if (!same(traits.values()[i], usual(f))) writeValue(out.key(f.id.view()), f, traits.values()[i]);
            }
            out.endObject().key("shares").beginObject();
            for (u32 i = 0; i < traits.values().size(); ++i) {
                const Feature& f = traits.sheet().features[i];
                if (f.kind == Kind::Slider && traits.values()[i].number != f.number) out.key(f.id.view()).number(shareOf(f, traits.values()[i].number));
            }
            rounded(out.endObject().key("aged"), traits.aged()).endObject();
        } else if (op == "settle") {
            Config one = config();
            const Array<Name> changed = list("changed"), fixed = list("fixed");
            const Array<Fired> did = settle(one, catalog, changed.span(), fixed.span());
            out.beginObject(), person(one), fired(did.span()), out.endObject();
        } else if (op == "whyNot") {
            constexpr const char* kKinds[] = {"missing", "needs", "rule"};
            out.beginArray();
            for (const Reason& one : whyNot(config(), catalog, name("feature"), name("option"))) {
                out.beginObject().key("kind").string(kKinds[static_cast<u32>(one.kind)]).key("text").string(one.text.view()).key("rule").string(one.rule.view()), ids("changed", one.changed.span()), out.endObject();
            }
            out.endArray();
        } else if (op == "validate") {
            out.beginArray();
            for (const Issue& one : validate(in["config"], catalog)) out.beginObject().key("fault").string(faultName(one.fault)).key("id").string(one.id.view()).key("text").string(one.text.view()).endObject();
            out.endArray();
        } else if (op == "convert") {
            Config one = config();
            Changed changed;
            convert(one, catalog, name("species"), name("sex"), &changed);
            out.beginObject(), person(one), fired(changed.fired.span()), ids("lost", changed.lost.span()), out.endObject();
        } else if (op == "presets") {
            out.beginArray();
            for (const Preset* const one : presetsFor(catalog, name("species"), name("sex"), name("kind"))) out.string(one->id.view());
            out.endArray();
        } else if (op == "preset") {
            Config one = config();
            const Preset own = readPreset(in["own"]);
            const Preset* preset = &own;
            for (const Preset& known : catalog.presets()) {
                if (known.id == name("preset")) preset = &known;
            }
            const bool before = wears(one, catalog, *preset);
            const Array<Fired> did = applyPreset(one, catalog, *preset);
            out.beginObject(), person(one), fired(did.span()), out.key("before").boolean(before).key("after").boolean(wears(one, catalog, *preset)).endObject();
        } else if (op == "makePreset") {
            const String json = makePreset(config(), catalog, in["id"].asString(), in["name"].asString(), name("scope")), code = toCode(json.view());
            JsonDocument again;
            const bool right = fromCode(code.view(), again);
            writeJson(out.beginObject().key("json"), again.root());
            out.key("code").string(code.view()).key("right").boolean(right).endObject();
        } else if (op == "random") {
            Config one = config();
            const Array<Name> scope = list("scope"), locks = list("locks");
            randomize(one, catalog, RandomOptions{static_cast<u32>(in["seed"].asInt()), in["strength"].asNumber(0.5), scope.span(), locks.span(), &in["constraints"]});
            one.write(out, catalog);
        } else if (op == "editor") edit();
        else return false;
        return true;
    }
};

bool fill(Catalog& catalog, const JsonValue& root) {
    for (const JsonValue& file : root["files"].items()) {
        String text;
        JsonWriter writer(text);
        writeJson(writer, file);
        if (!catalog.add(text.view())) return false;
    }
    catalog.finish(); // what is wrong in it is one of the cases
    return true;
}

} // namespace

NT_TEST(Vectors, AreAsWritten) {
    JsonDocument document;
    NT_REQUIRE(document.parse({kCases, sizeof(kCases)}));
    Catalog catalog;
    NT_REQUIRE(fill(catalog, document.root()));
    NT_EXPECT(document.root()["cases"].size() > 20);
    for (const JsonValue& one : document.root()["cases"].items()) {
        String now, then;
        JsonWriter writer(now), expected(then);
        NT_EXPECT((Runner{catalog, one["in"], writer}.run(one["op"].asString())));
        writeJson(expected, one["out"]);
        if (!NT_EXPECT(now == then)) NT_LOG_ERROR("Customization", "%s: %s\n  instead of %s", String(one["name"].asString()).cStr(), now.cStr(), then.cStr());
    }
}

NT_TEST(Vectors, Fill) {
#if NT_PLATFORM_WEB
    ntTestContext.skip("There are no files here");
#else
    const String path(nt::test::argument());
    if (path.empty()) return ntTestContext.skip("For --argument=<cases.json>: writes what comes out into it");
    String text;
    NT_REQUIRE(platform::readTextFile(path.cStr(), text) == platform::FileError::None);
    JsonDocument document;
    NT_REQUIRE(document.parse(text.view()));
    Catalog catalog;
    NT_REQUIRE(fill(catalog, document.root()));
    // One case on a line, so that a difference says which one it is
    text.clear(), text.append("{\n\"files\": [\n");
    const auto json = [&](const JsonValue& value) {
        JsonWriter writer(text);
        writeJson(writer, value);
    };
    const Span<const JsonValue> files = document.root()["files"].items(), cases = document.root()["cases"].items();
    for (u32 i = 0; i < files.size(); ++i) text.append(i ? ",\n" : ""), json(files[i]);
    text.append("\n],\n\"cases\": [\n");
    for (u32 i = 0; i < cases.size(); ++i) {
        text.append(i ? ",\n{\"name\": " : "{\"name\": "), json(cases[i]["name"]), text.append(", \"op\": "), json(cases[i]["op"]), text.append(", \"in\": "), json(cases[i]["in"]), text.append(",\n \"out\": ");
        JsonWriter writer(text);
        NT_EXPECT((Runner{catalog, cases[i]["in"], writer}.run(cases[i]["op"].asString())));
        text.append("}");
    }
    text.append("\n]\n}\n");
    NT_EXPECT(platform::writeFile(path.cStr(), text.cStr(), text.size()) == platform::FileError::None);
#endif
}
