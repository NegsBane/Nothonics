#include <Nothonics/Customization/Traits.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::custom;

namespace {
constexpr const char* kPeople = R"({"species": {"human": {"name": "Human", "sexes": ["female", "male"]}, "drake": {"name": "Drake", "sexes": ["male"], "age": {"adult": 10, "old": 50, "max": 70}}}})";
constexpr const char* kBody = R"({"category": {"id": "body", "name": "Body"}, "groups": [{"id": "all", "name": "All"}], "features": [
    {"id": "body.height", "name": "Height", "group": "all", "kind": "slider", "min": 150, "max": 200, "default": 170, "step": 1, "for": [{"sex": "male", "default": 180}, {"species": "drake", "max": 230, "default": 200}]},
    {"id": "body.tail", "name": "Tail", "group": "all", "kind": "choice", "default": "none", "only": ["drake"], "choices": [{"id": "none"}, {"id": "long"}, {"id": "club"}], "for": [{"species": "drake", "default": "long"}]},
    {"id": "body.tailSize", "name": "Tail size", "group": "all", "kind": "slider", "min": -1, "max": 1, "default": 0, "only": ["drake"], "when": [{"id": "body.tail", "not": "none"}]},
    {"id": "body.color", "name": "Color", "group": "all", "kind": "color", "default": "#f1c7a5"},
    {"id": "body.marks", "name": "Marks", "group": "all", "kind": "layers", "max": 2, "fields": [{"id": "design", "name": "Design", "kind": "choice", "default": "dot", "choices": [{"id": "dot"}, {"id": "bar"}]}, {"id": "size", "name": "Size", "kind": "slider", "min": 0, "max": 2, "default": 1}]}]})";

bool fill(Catalog& catalog, const char* more = nullptr) { return catalog.add(kPeople) && catalog.add(kBody) && (!more || catalog.add(more)) && catalog.finish(); }
} // namespace

NT_TEST(Customization, EachSpeciesHasItsOwnRanges) {
    Catalog catalog;
    NT_REQUIRE(fill(catalog));
    const u32 height = catalog.find(Name("body.height")), tail = catalog.find(Name("body.tail"));
    const Sheet& woman = *catalog.sheet(Name("human"), Name("female")), &man = *catalog.sheet(Name("human"), Name("male")), &drake = *catalog.sheet(Name("drake"), Name("female"));
    NT_EXPECT(woman.features[height].number == 170.0 && man.features[height].number == 180.0 && drake.features[height].number == 200.0 && drake.features[height].max == 230.0);
    NT_EXPECT(!woman.features[tail].available && woman.features[tail].choice == Name("none") && drake.features[tail].available && drake.features[tail].choice == Name("long"));
    NT_EXPECT(drake.sex == Name("male") && !catalog.sheet(Name("ghost"), Name("male")));
}

NT_TEST(Customization, AConfigurationKeepsOnlyWhatIsRight) {
    Catalog catalog;
    NT_REQUIRE(fill(catalog));
    Config config;
    NT_EXPECT(config.parse(R"({"v": 1, "species": "human", "sex": "male", "seed": 5, "set": {"body.height": 900, "body.tail": "club", "body.color": "red", "nose": 1,
        "body.marks": [{"design": "bar", "size": -4}, {"design": "none"}, {}]}})", catalog));
    NT_EXPECT_EQ(config.set.size(), 2u); // the height, moved into its range, and two marks
    const Traits traits(catalog, config);
    NT_EXPECT(traits.number("body.height") == 200.0f && traits.share("body.height") == 1.0f && traits.is("body.tail", "none") && traits.color("body.color") == 0xF1C7A5u);
    NT_REQUIRE(traits.layers("body.marks").size() == 2);
    NT_EXPECT(textOf(traits.layers("body.marks")[0], "design") == "bar" && numberOf(traits.layers("body.marks")[0], "size") == 0.0f && numberOf(traits.layers("body.marks")[1], "size") == 1.0f);
    Config again;
    NT_EXPECT(again.parse(config.toJson(catalog).view(), catalog) && again.toJson(catalog) == config.toJson(catalog));
}

NT_TEST(Customization, WhatStandsOnSomethingFallsWithIt) {
    Catalog catalog;
    NT_REQUIRE(fill(catalog));
    Config config;
    NT_REQUIRE(config.parse(R"({"species": "drake", "sex": "male", "set": {"body.tailSize": 0.5}})", catalog));
    NT_EXPECT(Traits(catalog, config).number("body.tailSize") == 0.5f);
    config.change(Name("body.tail")).text = "none";
    NT_EXPECT(Traits(catalog, config).number("body.tailSize") == 0.0f);
}

NT_TEST(Customization, AGameTurnsThingsOff) {
    Catalog catalog;
    NT_REQUIRE(fill(catalog, R"({"disable": ["body.tail:club", "body.color"]})"));
    const Sheet& drake = *catalog.sheet(Name("drake"), Name("male"));
    NT_EXPECT(!drake.features[catalog.find(Name("body.color"))].available);
    const Feature& tail = drake.features[catalog.find(Name("body.tail"))];
    NT_EXPECT(tail.options.size() == 2 && !tail.option(Name("club")));
}

NT_TEST(Customization, AGameAddsAndChanges) {
    Catalog catalog;
    NT_REQUIRE(fill(catalog, R"({"species": {"satyr": {"name": "Satyr", "like": "drake", "sexes": ["female", "male"]}}, "disable": ["body"], "enable": ["body.tail", "body.height"],
        "change": {"body.height": {"max": 210}, "body.tail": {"choices+": [{"id": "leaf", "only": ["satyr"]}], "for": [{"species": "satyr", "default": "leaf"}]}}})"));
    const Sheet& satyr = *catalog.sheet(Name("satyr"), Name("female"));
    const Feature& tail = satyr.features[catalog.find(Name("body.tail"))];
    NT_EXPECT(tail.available && tail.choice == Name("leaf") && tail.options.size() == 4 && !catalog.sheet(Name("drake"), Name("male"))->features[catalog.find(Name("body.tail"))].option(Name("leaf")));
    NT_EXPECT(satyr.features[catalog.find(Name("body.height"))].max == 210.0 && !satyr.features[catalog.find(Name("body.color"))].available);
    Config config;
    NT_REQUIRE(config.parse(R"({"species": "satyr", "sex": "female"})", catalog));
    const Traits traits(catalog, config);
    NT_EXPECT(traits.isSpecies("satyr") && traits.isSpecies("drake") && !traits.isSpecies("human"));
}

NT_TEST(Customization, AScopeCoversItsFeatures) {
    Catalog catalog;
    NT_REQUIRE(fill(catalog));
    const Feature& tail = catalog.sheet(Name("drake"), Name("male"))->features[catalog.find(Name("body.tail"))];
    NT_EXPECT(covers(Name("*"), tail) && covers(Name("body"), tail) && covers(Name("body/all"), tail) && covers(Name("body.tail"), tail));
    NT_EXPECT(!covers(Name("body/al"), tail) && !covers(Name("bod"), tail) && !covers(Name("body.tailSize"), tail) && !covers(Name("body/all/"), tail));
}
