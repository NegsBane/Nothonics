#include "Objects.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>

// The functions that every script has. Docs/Scripting.md describes them.

namespace nt::script {

namespace {

constexpr f64 kToRadians = 0.017453292519943295;

// Those that call functions of the script are scripts themselves, so that these can wait.
constexpr const char* kLibrary = R"(
fn waitUntil(condition) { while not condition() { wait() } }
fn after(seconds, f) => run(fn() { wait(seconds); f() })
fn every(seconds, f) => run(fn() { while true { wait(seconds); f() } })
fn each(list, f) { for i, item in list { f(item) } }
fn map(list, f) {
    let out = []
    for item in list { out.add(f(item)) }
    return out
}
fn filter(list, f) {
    let out = []
    for item in list { if f(item) { out.add(item) } }
    return out
}
fn any(list, f) {
    for item in list { if f(item) { return true } }
    return false
}
fn all(list, f) {
    for item in list { if not f(item) { return false } }
    return true
}
fn firstWhere(list, f) {
    for item in list { if f(item) { return item } }
}
fn reduce(list, f, start = null) {
    let result = start
    for item in list { result = f(result, item) }
    return result
}
fn best(list, f) {
    let found = null
    let most = null
    for item in list {
        let value = f(item)
        if most == null or value > most { found = item; most = value }
    }
    return found
}
fn sort(list, before = null) {
    if before == null { return sortValues(list) }
    let from = list
    let to = list.copy()
    let size = list.size
    let width = 1
    while width < size {
        for start in 0..size step width * 2 {
            let a = start
            let middle = min(start + width, size)
            let b = middle
            let end = min(start + width * 2, size)
            for i in start..end {
                if a < middle and (b >= end or not before(from[b], from[a])) { to[i] = from[a]; a += 1 }
                else { to[i] = from[b]; b += 1 }
            }
        }
        let other = from
        from = to
        to = other
        width *= 2
    }
    if from != list { for i in 0..size { list[i] = from[i] } }
    return list
}
)";

// From the end, if it is negative; inside of 0 to size
u32 placeIn(Call& call, u32 i, u32 size) {
    const f64 at = floor(call.number(i));
    return static_cast<u32>(clamp(at < 0.0 ? at + static_cast<f64>(size) : at, 0.0, static_cast<f64>(size)));
}

template <f64 (*F)(f64)>
Value apply(Call& call) { return Value(F(call.number(0))); }

Value choose(Call& call, bool most) {
    const Value* best = nullptr;
    const Value* values = call.args;
    u32 count = call.count;
    if (count == 1 && call.args[0].is(Type::List)) values = call.args[0].list()->values.data(), count = call.args[0].list()->values.size();
    for (u32 i = 0; i < count; ++i) {
        if (!values[i].isNumber()) return call.fail("%s compares numbers, not %s", call.name, nameOf(values[i].type()));
        if (!best || (most ? values[i].number() > best->number() : values[i].number() < best->number())) best = &values[i];
    }
    return best ? *best : Value();
}

f64 rounded(f64 value, i32 digits) {
    const f64 scale = pow(10.0, static_cast<f64>(clamp(digits, -300, 300)));
    const f64 result = floor(value * scale + 0.5) / scale;
    return result - result == 0.0 ? result : value; // too large to have such digits
}

Text* pieceOf(Vm& vm, StringView whole, usize from, usize size) { return vm.text(whole.substr(from, size)).text(); }

} // namespace

struct Library {
    static void math(Vm& vm) {
        vm.define("pi", Value(3.141592653589793));
        vm.define("infinity", Value(__builtin_inf()));
        vm.define("abs", &apply<&nt::abs>, 1, 1);
        vm.define("floor", &apply<&nt::floor>, 1, 1);
        vm.define("ceil", &apply<&nt::ceil>, 1, 1);
        vm.define("sqrt", &apply<&nt::sqrt>, 1, 1);
        vm.define("exp", &apply<&nt::exp>, 1, 1);
        vm.define("log", &apply<&nt::ln>, 1, 1);
        vm.define("round", [](Call& c) { return Value(rounded(c.number(0), c.has(1) ? c.whole(1) : 0)); }, 1, 2);
        vm.define("sign", [](Call& c) { const f64 x = c.number(0); return Value(x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0); }, 1, 1);
        vm.define("pow", [](Call& c) { return Value(pow(c.number(0), c.number(1))); }, 2, 2);
        vm.define("min", [](Call& c) { return choose(c, false); }, 1, kAnyCount);
        vm.define("max", [](Call& c) { return choose(c, true); }, 1, kAnyCount);
        vm.define("clamp", [](Call& c) {
            const f64 low = c.number(1), high = c.number(2);
            return Value(max(low, min(high, c.number(0))));
        }, 3, 3);
        // Angles are in degrees, as everywhere in scenes.
        vm.define("sin", [](Call& c) { return Value(sin(c.number(0) * kToRadians)); }, 1, 1);
        vm.define("cos", [](Call& c) { return Value(cos(c.number(0) * kToRadians)); }, 1, 1);
        vm.define("tan", [](Call& c) { return Value(tan(c.number(0) * kToRadians)); }, 1, 1);
        vm.define("asin", [](Call& c) { return Value(asin(clamp(c.number(0), -1.0, 1.0)) / kToRadians); }, 1, 1);
        vm.define("acos", [](Call& c) { return Value(acos(clamp(c.number(0), -1.0, 1.0)) / kToRadians); }, 1, 1);
        vm.define("atan", [](Call& c) { return Value((c.has(1) ? atan2(c.number(0), c.number(1)) : atan(c.number(0))) / kToRadians); }, 1, 2);
        vm.define("angleBetween", [](Call& c) { // the short way
            const f64 way = c.number(1) - c.number(0);
            return Value(way - floor((way + 180.0) / 360.0) * 360.0);
        }, 2, 2);
        vm.define("lerp", [](Call& c) {
            const f64 t = c.number(2);
            if (c.args[0].is(Type::Vector)) return Value(lerp(c.vector(0), c.vector(1), static_cast<f32>(t)));
            const f64 a = c.number(0);
            return Value(a + (c.number(1) - a) * t);
        }, 3, 3);
        vm.define("approach", [](Call& c) { // from, to, at most so far
            const f64 step = c.number(2);
            if (c.args[0].is(Type::Vector)) {
                const Vec3 from = c.vector(0), to = c.vector(1);
                const f32 far = length(to - from);
                return Value(static_cast<f64>(far) <= step ? to : from + (to - from) * (static_cast<f32>(step) / far));
            }
            const f64 from = c.number(0), to = c.number(1);
            return Value(from < to ? min(from + step, to) : max(from - step, to));
        }, 3, 3);
        vm.define("random", [](Call& c) { // 0 to 1, or from a to b
            const f64 r = c.vm.random.nextDouble();
            if (c.count == 0) return Value(r);
            const f64 from = c.count > 1 ? c.number(0) : 0.0;
            return Value(from + (c.number(c.count - 1) - from) * r);
        }, 0, 2);
        vm.define("randomInt", [](Call& c) { // both ends can come
            const i32 a = c.whole(0), b = c.whole(1);
            return Value(c.vm.random.nextInt(min(a, b), max(a, b)));
        }, 2, 2);
        vm.define("randomSeed", [](Call& c) { return c.vm.random = Random(static_cast<u64>(static_cast<i64>(clamp(c.number(0), -9e15, 9e15)))), Value(); }, 1, 1);
        vm.define("vec", [](Call& c) {
            return Value(Vec3{static_cast<f32>(c.number(0, 0.0)), static_cast<f32>(c.number(1, 0.0)), static_cast<f32>(c.number(2, 0.0))});
        }, 0, 3);
        vm.property(Type::Vector, "length", [](Call& c) { return Value(length(c.vector(0))); });
        vm.method(Type::Vector, "normalized", [](Call& c) {
            const Vec3 v = c.vector(0);
            const f32 size = length(v);
            return Value(size > 0.0f ? v / size : v);
        }, 0, 0);
        vm.method(Type::Vector, "dot", [](Call& c) { return Value(dot(c.vector(0), c.vector(1))); }, 1, 1);
        vm.method(Type::Vector, "cross", [](Call& c) { return Value(cross(c.vector(0), c.vector(1))); }, 1, 1);
        vm.method(Type::Vector, "distance", [](Call& c) { return Value(length(c.vector(1) - c.vector(0))); }, 1, 1);
        vm.property(Type::Range, "from", [](Call& c) { return Value(c.args[0].from()); });
        vm.property(Type::Range, "to", [](Call& c) { return Value(c.args[0].to()); });
    }

    static void texts(Vm& vm) {
        vm.define("text", [](Call& c) { // with so many decimals
            String out;
            if (c.has(1) && c.args[0].isNumber()) out.appendFormat("%.*f", static_cast<int>(clamp(c.whole(1), 0, 17)), c.args[0].number());
            else c.vm.print(c.args[0], out);
            return c.vm.text(out.view());
        }, 1, 2);
        vm.define("number", [](Call& c) { // null: it is none
            f64 value = 0.0;
            if (c.args[0].isNumber()) return c.args[0];
            return c.args[0].is(Type::Text) && parseF64(c.args[0].view().trimmed(), value) ? Value(value) : Value();
        }, 1, 1);
        vm.define("character", [](Call& c) {
            char bytes[4];
            return c.vm.text({bytes, encodeUtf8(static_cast<char32_t>(max(c.whole(0), 0)), bytes)});
        }, 1, 1);
        // Sizes and places are in bytes: letters beyond a to z can take several. Loops go through whole characters.
        vm.property(Type::Text, "size", [](Call& c) { return Value(c.args[0].text()->size); });
        const auto letters = [](Call& c, char from, char to, i32 by) {
            String out(c.text(0));
            for (u32 i = 0; i < out.size(); ++i) {
                if (out[i] >= from && out[i] <= to) out[i] = static_cast<char>(out[i] + by);
            }
            return c.vm.text(out.view());
        };
        static const auto change = letters;
        vm.method(Type::Text, "upper", [](Call& c) { return change(c, 'a', 'z', -32); }, 0, 0);
        vm.method(Type::Text, "lower", [](Call& c) { return change(c, 'A', 'Z', 32); }, 0, 0);
        vm.method(Type::Text, "trim", [](Call& c) { return c.vm.text(c.text(0).trimmed()); }, 0, 0);
        vm.method(Type::Text, "contains", [](Call& c) { return Value(c.text(0).contains(c.text(1))); }, 1, 1);
        vm.method(Type::Text, "startsWith", [](Call& c) { return Value(c.text(0).startsWith(c.text(1))); }, 1, 1);
        vm.method(Type::Text, "endsWith", [](Call& c) { return Value(c.text(0).endsWith(c.text(1))); }, 1, 1);
        vm.method(Type::Text, "find", [](Call& c) { // null: it is not there
            const usize at = c.text(0).find(c.text(1), c.has(2) ? placeIn(c, 2, c.args[0].text()->size) : 0);
            return at == StringView::kNotFound ? Value() : Value(static_cast<f64>(at));
        }, 1, 2);
        vm.method(Type::Text, "slice", [](Call& c) {
            const StringView all = c.text(0);
            const u32 from = placeIn(c, 1, static_cast<u32>(all.size())), to = c.has(2) ? placeIn(c, 2, static_cast<u32>(all.size())) : static_cast<u32>(all.size());
            return Value(pieceOf(c.vm, all, from, to > from ? to - from : 0));
        }, 1, 2);
        vm.method(Type::Text, "repeat", [](Call& c) {
            const StringView one = c.text(0);
            const u32 times = static_cast<u32>(max(c.whole(1), 0));
            if (!c.vm.room(static_cast<u64>(one.size()) * times * 2)) return Value();
            String out;
            out.reserve(static_cast<u32>(one.size()) * times);
            for (u32 i = 0; i < times && !one.empty(); ++i) out += one;
            return c.vm.text(out.view());
        }, 1, 1);
        vm.method(Type::Text, "replace", [](Call& c) {
            const StringView all = c.text(0), what = c.text(1), with = c.text(2);
            if (what.empty()) return c.args[0];
            u64 count = 0;
            for (usize at = all.find(what); at != StringView::kNotFound; at = all.find(what, at + what.size())) ++count;
            if (count == 0) return c.args[0];
            if (!c.vm.room((all.size() + count * with.size()) * 2)) return Value();
            String out;
            usize done = 0;
            for (usize at = all.find(what); at != StringView::kNotFound; at = all.find(what, done)) {
                out += all.substr(done, at - done);
                out += with;
                done = at + what.size();
            }
            out += all.substr(done);
            return c.vm.text(out.view());
        }, 2, 2);
        vm.method(Type::Text, "split", [](Call& c) {
            const StringView all = c.text(0), by = c.has(1) ? c.text(1) : StringView(" ");
            List* out = c.vm.list();
            if (by.empty() || !c.vm.room(all.size() / by.size() * 64)) return c.vm.failed() ? Value() : c.fail("split needs a text to look for");
            usize done = 0;
            for (usize at = all.find(by); at != StringView::kNotFound; at = all.find(by, done)) {
                out->values.push(Value(pieceOf(c.vm, all, done, at - done)));
                done = at + by.size();
            }
            out->values.push(Value(pieceOf(c.vm, all, done, all.size() - done)));
            return Value(out);
        }, 0, 1);
    }

    static u32 indexOf(const List& list, const Value& value) {
        for (u32 i = 0; i < list.values.size(); ++i) {
            if (list.values[i] == value) return i;
        }
        return kMaxU32;
    }

    static void lists(Vm& vm) {
        const auto list = [&vm](const char* name, NativeFunction f, u32 least, u32 most) { vm.method(Type::List, name, f, least, most); };
        vm.property(Type::List, "size", [](Call& c) { return Value(c.args[0].list()->values.size()); });
        // Null, if it is empty
        vm.property(Type::List, "first", [](Call& c) { const Array<Value>& v = c.args[0].list()->values; return v.empty() ? Value() : v.front(); });
        vm.property(Type::List, "last", [](Call& c) { const Array<Value>& v = c.args[0].list()->values; return v.empty() ? Value() : v.back(); });
        list("add", [](Call& c) { return c.args[0].list()->values.push(c.args[1]), c.args[1]; }, 1, 1);
        list("addAll", [](Call& c) {
            Array<Value>& to = c.args[0].list()->values;
            const List* from = c.list(1);
            const u32 count = from ? from->values.size() : 0; // it can be the same one
            if (!c.vm.room(static_cast<u64>(count) * sizeof(Value) * 2)) return Value();
            for (u32 i = 0; i < count; ++i) to.push(Value(from->values[i]));
            return c.args[0];
        }, 1, 1);
        list("insert", [](Call& c) {
            Array<Value>& v = c.args[0].list()->values;
            const u32 at = placeIn(c, 1, v.size());
            v.push({});
            for (u32 i = v.size() - 1; i > at; --i) v[i] = v[i - 1];
            v[at] = c.args[2];
            return Value();
        }, 2, 2);
        list("remove", [](Call& c) { // the first one like this; false: there is none
            List& l = *c.args[0].list();
            const u32 at = indexOf(l, c.args[1]);
            if (at != kMaxU32) l.values.removeAt(at);
            return Value(at != kMaxU32);
        }, 1, 1);
        list("removeAt", [](Call& c) {
            Array<Value>& v = c.args[0].list()->values;
            const u32 at = placeIn(c, 1, v.size());
            if (at >= v.size()) return c.fail("the list has no item %d: it has %u", c.whole(1), v.size());
            const Value removed = v[at];
            v.removeAt(at);
            return removed;
        }, 1, 1);
        list("pop", [](Call& c) {
            Array<Value>& v = c.args[0].list()->values;
            if (v.empty()) return Value();
            const Value last = v.back();
            v.pop();
            return last;
        }, 0, 0);
        list("clear", [](Call& c) { return c.args[0].list()->values.clear(), Value(); }, 0, 0);
        list("contains", [](Call& c) { return Value(indexOf(*c.args[0].list(), c.args[1]) != kMaxU32); }, 1, 1);
        list("find", [](Call& c) { // where it is, or null
            const u32 at = indexOf(*c.args[0].list(), c.args[1]);
            return at == kMaxU32 ? Value() : Value(at);
        }, 1, 1);
        list("copy", [](Call& c) {
            List* out = c.vm.list();
            out->values = c.args[0].list()->values;
            return Value(out);
        }, 0, 0);
        list("slice", [](Call& c) {
            const Array<Value>& v = c.args[0].list()->values;
            const u32 from = placeIn(c, 1, v.size()), to = c.has(2) ? placeIn(c, 2, v.size()) : v.size();
            List* out = c.vm.list();
            for (u32 i = from; i < to; ++i) out->values.push(v[i]);
            return Value(out);
        }, 1, 2);
        list("reverse", [](Call& c) {
            Array<Value>& v = c.args[0].list()->values;
            for (u32 i = 0; i < v.size() / 2; ++i) swap(v[i], v[v.size() - 1 - i]);
            return c.args[0];
        }, 0, 0);
        list("shuffle", [](Call& c) {
            Array<Value>& v = c.args[0].list()->values;
            for (u32 i = v.size(); i > 1; --i) swap(v[i - 1], v[c.vm.random.nextBelow(i)]);
            return c.args[0];
        }, 0, 0);
        list("pick", [](Call& c) { // any one of them
            const Array<Value>& v = c.args[0].list()->values;
            return v.empty() ? Value() : v[c.vm.random.nextBelow(v.size())];
        }, 0, 0);
        list("join", [](Call& c) {
            const StringView between = c.has(1) ? c.text(1) : StringView();
            const Array<Value>& v = c.args[0].list()->values;
            u64 size = between.size() * v.size();
            for (const Value& item : v) size += item.view().size();
            if (!c.vm.room(size * 2)) return Value();
            String out;
            for (u32 i = 0; i < v.size(); ++i) {
                if (i) out += between;
                c.vm.print(v[i], out);
            }
            return c.vm.text(out.view());
        }, 0, 1);
        vm.define("sortValues", [](Call& c) {
            List* l = c.list(0);
            if (!l || l->values.empty()) return c.args[0];
            const Type type = l->values[0].type();
            if (type != Type::Number && type != Type::Text) return c.fail("sort needs a function that says which one comes first: list.sort(fn(a, b) => a.size < b.size)");
            for (const Value& v : l->values) {
                if (!v.is(type)) return c.fail("%s and %s have no order", nameOf(type), nameOf(v.type()));
            }
            if (type == Type::Number) sort(l->values.span(), [](const Value& a, const Value& b) { // what is no number comes last
                    return a.number() < b.number() || (b.number() != b.number() && a.number() == a.number());
                });
            else sort(l->values.span(), [](const Value& a, const Value& b) { return a.view().compare(b.view()) < 0; });
            return c.args[0];
        }, 1, 1);

        const auto map = [&vm](const char* name, NativeFunction f, u32 least, u32 most) { vm.method(Type::Map, name, f, least, most); };
        vm.property(Type::Map, "size", [](Call& c) { return Value(c.args[0].map()->size()); });
        static constexpr auto collect = [](Call& c, bool keys) {
            List* out = c.vm.list();
            Value key, value;
            for (u32 at = 0; c.args[0].map()->next(at, key, value);) out->values.push(keys ? key : value);
            return Value(out);
        };
        map("keys", [](Call& c) { return collect(c, true); }, 0, 0);
        map("values", [](Call& c) { return collect(c, false); }, 0, 0);
        map("has", [](Call& c) { return Value(c.args[0].map()->find(c.args[1]) != nullptr); }, 1, 1);
        map("get", [](Call& c) {
            const Value* v = c.args[0].map()->find(c.args[1]);
            return v ? *v : c.arg(2);
        }, 1, 2);
        map("remove", [](Call& c) { return Value(c.args[0].map()->remove(c.args[1])); }, 1, 1);
        map("clear", [](Call& c) { return c.args[0].map()->clear(), Value(); }, 0, 0);
        map("copy", [](Call& c) {
            Map* out = c.vm.map();
            Value key, value;
            for (u32 at = 0; c.args[0].map()->next(at, key, value);) out->set(key, value);
            return Value(out);
        }, 0, 0);
    }

    static void general(Vm& vm) {
        vm.define("print", [](Call& c) {
            String out;
            for (u32 i = 0; i < c.count; ++i) {
                if (i) out += ' ';
                c.vm.print(c.args[i], out);
            }
            c.vm.m_host->print(out.view());
            return Value();
        }, 0, kAnyCount);
        vm.define("type", [](Call& c) {
            constexpr const char* kNames[] = {"null", "bool", "number", "vector", "range", "entity", "part", "text", "list", "map", "function", "function", "script", "task", "", ""};
            return Value(const_cast<Text*>(c.vm.name(kNames[static_cast<u32>(c.args[0].type())])));
        }, 1, 1);
        vm.define("assert", [](Call& c) {
            if (c.flag(0)) return c.args[0];
            return c.has(1) ? c.fail("%s", String(c.text(1)).cStr()) : c.fail("this should not be");
        }, 1, 2);
        vm.define("error", [](Call& c) {
            String out;
            c.vm.print(c.args[0], out);
            return c.fail("%s", out.cStr());
        }, 1, 1);
        vm.define("wait", [](Call& c) {
            const f64 seconds = c.number(0, 0.0);
            if (!c.vm.failed()) c.vm.wait(seconds);
            return Value();
        }, 0, 1);
        // Begins a function, which can wait while this one goes on.
        vm.define("run", [](Call& c) {
            if (!c.args[0].is(Type::Function)) return c.fail("run needs a function: run(blink), run(fn() { ... })");
            Task* task = c.vm.takeTask();
            task->shared = true;
            c.vm.begin(task, c.args[0], {c.args + 1, c.count - 1}, c.vm.caller());
            c.args[0] = Value(task); // so that it stays
            c.vm.run(task);
            return Value(task);
        }, 1, 17);
        vm.define("stop", [](Call& c) {
            if (c.args[0].isNull()) return Value();
            if (!c.args[0].is(Type::Task)) return c.fail("stop needs what run() has given");
            Task* task = c.args[0].task();
            Array<Task*>& waiting = c.vm.m_waiting;
            for (u32 i = 0; i < waiting.size(); ++i) {
                if (waiting[i] != task) continue;
                waiting.removeAt(i);
                c.vm.end(task, true);
                return Value();
            }
            if (task->state == Task::State::Running || task->state == Task::State::Waiting) task->state = Task::State::Stopped;
            return Value();
        }, 1, 1);
        vm.property(Type::Task, "done", [](Call& c) { return Value(c.args[0].task()->state >= Task::State::Done); });
        vm.property(Type::Task, "result", [](Call& c) { return c.args[0].task()->result; });
    }

    static void scripts(Vm& vm) {
        Compiled compiled;
        CompileError error;
        const bool ok = compile(kLibrary, "library", compiled, &error);
        NT_VERIFY(ok, "The library of scripts does not compile");
        Module* library = vm.make(vm.load(compiled));
        for (const Compiled::Global& g : compiled.globals) {
            if (g.kind != Compiled::GlobalKind::Function) continue;
            const Value f = vm.function(library, g.name.view());
            if (g.name == "waitUntil" || g.name == "after" || g.name == "every") vm.define(g.name.cStr(), f);
            else vm.addMember(Type::List, g.name.cStr()).method = f;
        }
    }
};

void Vm::defineLibrary() {
    Library::math(*this);
    Library::texts(*this);
    Library::lists(*this);
    Library::general(*this);
    Library::scripts(*this);
}

} // namespace nt::script
