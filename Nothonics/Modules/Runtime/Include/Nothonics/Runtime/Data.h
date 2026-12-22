#pragma once

// A value of any kind, for what is only known when the game runs: properties of scripts, saved values.
//
// In files: null, true, 3.5, "text", [1, 2, 3] for a vector, {"entity": "id"}, [..] for other lists, {"name": value} for maps.
// Lists of just three numbers are {"list": [1, 2, 3]}, and maps whose keys are no texts {"pairs": [[key, value], ...]}.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/ECS/Component.h>
#include <Nothonics/Math/Vector.h>

namespace nt::runtime {

struct Data {
    enum class Kind : u8 { Null, Bool, Number, Vector, Text, Entity, List, Map };
    Kind kind = Kind::Null;
    bool flag = false;
    f64 number = 0.0;
    Vec3 vector{};
    ecs::Entity entity;
    String text;
    Array<Data> items; // of a List; the values of a Map
    Array<Data> keys;  // of a Map

    bool isNull() const { return kind == Kind::Null; }
    static Data of(bool flag) {
        Data d;
        d.kind = Kind::Bool, d.flag = flag;
        return d;
    }
    static Data of(f64 number) {
        Data d;
        d.kind = Kind::Number, d.number = number;
        return d;
    }
    static Data of(Vec3 vector) {
        Data d;
        d.kind = Kind::Vector, d.vector = vector;
        return d;
    }
    static Data of(StringView text) {
        Data d;
        d.kind = Kind::Text, d.text = text;
        return d;
    }
    static Data of(ecs::Entity entity) {
        Data d;
        d.kind = Kind::Entity, d.entity = entity;
        return d;
    }
    // Of a map with this text as its key; null: there is none
    const Data* find(StringView key) const {
        for (u32 i = 0; i < keys.size(); ++i) {
            if (keys[i].kind == Kind::Text && keys[i].text == key) return &items[i];
        }
        return nullptr;
    }
    void set(StringView key, Data value) { // makes it a map
        kind = Kind::Map;
        for (u32 i = 0; i < keys.size(); ++i) {
            if (keys[i].kind == Kind::Text && keys[i].text == key) return void(items[i] = move(value));
        }
        keys.push(of(key));
        items.push(move(value));
    }
};

} // namespace nt::runtime
