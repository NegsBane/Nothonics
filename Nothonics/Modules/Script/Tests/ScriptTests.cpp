#include <Nothonics/Core/Log.h>
#include <Nothonics/Script/Vm.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::script;

namespace {

// Writes down what scripts print and which errors they have.
struct Recorder final : Host {
    String printed, errors;
    f64 health = 100.0; // of entity 7
    void print(StringView text) override {
        if (!printed.empty()) printed += "|";
        printed += text;
    }
    void error(Module*, StringView message) override {
        if (!errors.empty()) errors += "\n";
        errors += message;
    }
    bool get(Vm&, const Value& object, StringView name, Value& value) override {
        if (object.bits() != 7 || name != "health") return false;
        value = Value(health);
        return true;
    }
    bool set(Vm&, const Value& object, StringView name, const Value& value) override {
        if (object.bits() != 7 || name != "health") return false;
        health = value.isNumber() ? value.number() : 0.0;
        return true;
    }
    void describe(const Value& value, String& out) override { out.appendFormat("entity %u", static_cast<u32>(value.bits())); }
};

struct Machine {
    Recorder host;
    Vm vm;
    explicit Machine(const VmDesc& desc = {}) : vm(&host, desc) {}

    Module* load(StringView source, const Vm::ModuleDesc& desc = {}) {
        Compiled compiled;
        CompileError error;
        if (!compile(source, "Test", compiled, &error)) {
            host.errors.appendFormat("%u:%u: %s", error.line, error.column, error.message.cStr());
            return nullptr;
        }
        Module* module = vm.make(vm.load(compiled), desc);
        if (module) vm.keep(Vm::value(module));
        return module;
    }
    // What a script prints
    String run(StringView source) {
        host.printed.clear();
        host.errors.clear();
        load(source);
        return host.errors.empty() ? host.printed : host.errors;
    }
    bool prints(StringView source, StringView expected) {
        const String result = run(source);
        if (result == expected) return true;
        NT_LOG_ERROR("ScriptTests", "%.*s\n  gives:    %s\n  expected: %.*s", static_cast<int>(source.size()), source.data(), result.cStr(), static_cast<int>(expected.size()), expected.data());
        return false;
    }
};

} // namespace

NT_TEST(Script, Values) {
    Machine m;
    NT_EXPECT(m.prints("print(1, 2.5, -3, 1e30, 0.1 + 0.2, 0xff, 1_000)", "1 2.5 -3 1e+30 0.3 255 1000"));
    NT_EXPECT(m.prints("print(1 + 2 * 3, (1 + 2) * 3, 10 / 4, 7 % 3, -7 % 3, 7.5 % 2, 2 - 3 - 4)", "7 9 2.5 1 2 1.5 -5"));
    NT_EXPECT(m.prints("let a = 5\nprint(a + 2, a - 2, a * 2, a / 2, a % 3, -a)", "7 3 10 2.5 2 -5"));
    NT_EXPECT(m.prints("print(\"a\" + 1, 2 + \"b\", \"x{1 + 1}y{\"in{3}ner\"}z\", \"\\{\\}\\u{e4}\\n\".size)", "a1 2b x2yin3nerz 5"));
    NT_EXPECT(m.prints("print(\"{1 / 3:2} {2:1}\")", "0.33 2.0"));
    NT_EXPECT(m.prints("print(null, true, false, not null, not 0)", "null true false true false"));
    NT_EXPECT(m.prints("print(1 == 1, 1 == \"1\", \"ab\" == \"a\" + \"b\", null == false, 1 != 2, [1] == [1], vec(1,2,3) == vec(1,2,3))", "true false true false true false true"));
    NT_EXPECT(m.prints("print(1 < 2, 2 <= 2, 3 > 4, 4 >= 5, \"a\" < \"b\", \"b\" <= \"a\")", "true true false false true false"));
    NT_EXPECT(m.prints("print(true and 1, false and 1, null or 2, 3 or 4, null ?? 5, false ?? 6)", "1 false 2 3 5 false"));
    NT_EXPECT(m.prints("let a = 3\nprint(a > 2 ? \"big\" : \"small\", a > 5 ? 1 : a > 1 ? 2 : 3)", "big 2"));
    NT_EXPECT(m.prints("let v = vec(1, 2, 3)\nprint(v, v + vec(1, 1, 1), v * 2, 2 * v, v / 2, -v, v.x + v.z, v * v)", "(1, 2, 3) (2, 3, 4) (2, 4, 6) (2, 4, 6) (0.5, 1, 1.5) (-1, -2, -3) 4 (1, 4, 9)"));
    NT_EXPECT(m.prints("print(type(null), type(1), type(\"\"), type([]), type({}), type(vec()), type(0..1), type(print), type(true))", "null number text list map vector range function bool"));
}

NT_TEST(Script, Statements) {
    Machine m;
    NT_EXPECT(m.prints("let s = 0\nfor i in 0..5 { s += i }\nprint(s)\nfor i in 5..0 step -2 { print(i) }\nfor i in 3..3 { print(\"no\") }", "10|5|3|1"));
    NT_EXPECT(m.prints("let i = 0\nwhile true {\n i += 1\n if i == 2 { continue }\n if i > 4 { break }\n print(i)\n}", "1|3|4"));
    NT_EXPECT(m.prints("for x in [1, 2, 3] { if x == 2 { continue }\n print(x) }\nfor i, x in [\"a\", \"b\"] { print(i, x) }", "1|3|0 a|1 b"));
    NT_EXPECT(m.prints("for k, v in {a: 1, \"b c\": 2, [3]: 4} { print(k, v) }\nfor v in {x: 9} { print(v) }", "a 1|b c 2|3 4|9"));
    NT_EXPECT(m.prints("for c in \"a\\u{e4}b\" { print(c) }\nlet r = 2..4\nfor i, x in r { print(i, x) }\nprint(r, r.from, r.to)", "a|\xC3\xA4|b|0 2|1 3|2..4 2 4"));
    NT_EXPECT(m.prints("if false { print(1) } else if null { print(2) } else { print(3) }\nif not (1 == 2) and 3 > 2 { print(4) }", "3|4"));
    NT_EXPECT(m.prints("let a = 1\n{ let a = 2\n print(a) }\nprint(a)", "2|1"));
    NT_EXPECT(m.prints("let l = [1, 2, 3]\nl[0] = 5\nl[-1] += 10\nl[1] *= 2\nprint(l, l.size, l.first, l.last)", "[5, 4, 13] 3 5 13"));
    NT_EXPECT(m.prints("let o = {pos: vec(1, 2, 3), in: {n: 1}}\no.pos.x = 5\no.pos.y += 5\no.in.n -= 3\no[\"new\"] = 1\nprint(o, o.none)", "{pos: (5, 7, 3), in: {n: -2}, new: 1} null"));
    NT_EXPECT(m.prints("fn f() { let v = vec(1, 1, 1)\n v.z = 4\n let l = [v]\n l[0].x = 9\n print(v, l) }\nf()", "(1, 1, 4) [(9, 1, 4)]"));
    NT_EXPECT(m.prints("let v = vec(0, 0, 0)\nv.y -= 2; print(v)\nlet o = null\nprint(o?.x, o?.f(), o?.x ?? 3)", "(0, -2, 0)|null null 3"));
    NT_EXPECT(m.prints("/* a /* comment */ // more\nprint(1) // end\n\n;;print(2)", "1|2"));
    String many = "let l = [";
    for (u32 i = 0; i < 100; ++i) many.appendFormat("%u, ", i);
    many += "]\nprint(l.size, l[99])";
    NT_EXPECT(m.prints(many.view(), "100 99"));
}

NT_TEST(Script, Functions) {
    Machine m;
    NT_EXPECT(m.prints("print(fib(20))\nfn fib(n) => n < 2 ? n : fib(n - 1) + fib(n - 2)", "6765"));
    NT_EXPECT(m.prints("fn f(a, b = a * 2, c = null) { return [a, b, c] }\nprint(f(1), f(1, 5), f(1, null, 3))", "[1, 2, null] [1, 5, null] [1, 2, 3]"));
    NT_EXPECT(m.prints("fn counter() { let n = 0\n return fn() { n += 1\n return n } }\nlet a = counter()\nlet b = counter()\na(); a()\nprint(a(), b())", "3 1"));
    NT_EXPECT(m.prints("let all = []\nfor i in 0..3 { all.add(fn() => i) }\nfor x in [7, 8] { all.add(fn() => x) }\nprint(all.map(fn(f) => f()))", "[0, 1, 2, 7, 8]"));
    // Through several functions
    NT_EXPECT(m.prints("fn a(x) { return fn(y) { return fn(z) { x += 1\n return x + y + z } } }\nlet f = a(1)(10)\nprint(f(100), f(100))", "112 113"));
    NT_EXPECT(m.prints("fn outer() { fn even(n) => n == 0 ? true : odd(n - 1)\n fn helper(n) { return n == 0 ? 0 : 1 + helper(n - 1) }\n return helper(5) }\nfn odd(n) => false\nprint(outer())", "5"));
    NT_EXPECT(m.prints("let enemy = {hp: 10}\nenemy.hit = fn(n) { enemy.hp -= n }\nenemy.hit(3)\nprint(enemy.hp)", "7"));
    NT_EXPECT(m.prints("fn nothing() { }\nfn early(x) { if x { return }\n return 1 }\nprint(nothing(), early(true), early(false))", "null null 1"));
    NT_EXPECT(m.prints("let f = [fn(x) => x + 1, fn(x) => x * 2]\nprint(f[1](f[0](4)), (fn() => 3)())", "10 3"));
}

NT_TEST(Script, Library) {
    Machine m;
    NT_EXPECT(m.prints("print(abs(-2), floor(2.7), ceil(2.1), round(2.5), round(2.345, 2), sqrt(16), pow(2, 10), sign(-3), min(3, 1, 2), max([4, 9, 2]), clamp(5, 0, 3))", "2 2 3 3 2.35 4 1024 -1 1 9 3"));
    NT_EXPECT(m.prints("print(round(sin(90), 6), round(cos(180), 6), round(atan(1, 1), 6), angleBetween(350, 10), angleBetween(10, 350))", "1 -1 45 20 -20"));
    NT_EXPECT(m.prints("print(lerp(0, 10, 0.25), lerp(vec(0,0,0), vec(2,4,6), 0.5), approach(1, 5, 3), approach(5, 1, 10), approach(vec(0,0,0), vec(0,0,9), 2))", "2.5 (1, 2, 3) 4 1 (0, 0, 2)"));
    NT_EXPECT(m.prints("let v = vec(3, 4, 0)\nprint(v.length, v.normalized(), v.dot(vec(1, 0, 0)), v.cross(vec(0, 0, 1)), v.distance(vec(0, 0, 0)))", "5 (0.6, 0.8, 0) 3 (4, -3, 0) 5"));
    NT_EXPECT(m.prints("let ok = true\nfor i in 0..200 { let r = random(2, 3)\n let n = randomInt(1, 6)\n ok = ok and r >= 2 and r < 3 and n >= 1 and n <= 6 and n == floor(n) }\nprint(ok)", "true"));
    NT_EXPECT(m.prints("let t = \"  Hello World \".trim()\nprint(t.upper(), t.lower(), t.contains(\"lo W\"), t.find(\"o\"), t.find(\"z\"), t.slice(0, 5), t.slice(-5), t.replace(\"o\", \"00\"), t.split(), \"ab\".repeat(3))",
                      "HELLO WORLD hello world true 4 null Hello World Hell00 W00rld [\"Hello\", \"World\"] ababab"));
    NT_EXPECT(m.prints("print(number(\" 12.5 \"), number(\"x\"), text(1.005, 1), text([1]), \"a\".startsWith(\"a\"), \"ab\".endsWith(\"b\"))", "12.5 null 1.0 [1] true true"));
    NT_EXPECT(m.prints("let l = [3, 1, 2]\nl.sort()\nl.add(4)\nl.insert(0, 9)\nprint(l, l.remove(1), l.remove(77), l.removeAt(0), l.pop(), l, l.contains(3), l.find(3), l.find(5))",
                      "[2, 3] true false 9 4 [2, 3] true 1 null"));
    NT_EXPECT(m.prints("let l = [5, 3, 8, 1, 9, 2]\nprint(l.copy().sort(fn(a, b) => a > b), l.map(fn(x) => x * 2), l.filter(fn(x) => x > 4), l.any(fn(x) => x == 8), l.all(fn(x) => x > 1), l.reduce(fn(a, b) => a + b, 0), l.best(fn(x) => -x), l.firstWhere(fn(x) => x < 3))",
                      "[9, 8, 5, 3, 2, 1] [10, 6, 16, 2, 18, 4] [5, 8, 9] true false 28 1 1"));
    // Equal ones keep their order.
    NT_EXPECT(m.prints("let l = []\nfor i in 0..50 { l.add({k: i % 3, i: i}) }\nl.sort(fn(a, b) => a.k < b.k)\nlet ok = true\nfor i in 1..50 { let a = l[i - 1]\n let b = l[i]\n ok = ok and (a.k < b.k or (a.k == b.k and a.i < b.i)) }\nprint(ok)", "true"));
    NT_EXPECT(m.prints("print([\"b\", \"a\"].sort(), [1, 2, 3].reverse(), [1, 2, 3, 4].slice(1, -1), [1, 2].join(\", \"), [1].addAll([2, 3]), [[1, 2]])", "[\"a\", \"b\"] [3, 2, 1] [2, 3] 1, 2 [1, 2, 3] [[1, 2]]"));
    NT_EXPECT(m.prints("let d = {a: 1, b: 2}\nd.remove(\"a\")\nd.c = 3\nprint(d, d.keys(), d.values(), d.has(\"b\"), d.has(\"a\"), d.get(\"z\", 5), d.size)", "{b: 2, c: 3} [\"b\", \"c\"] [2, 3] true false 5 2"));
    NT_EXPECT(m.prints("let d = {}\nfor i in 0..1000 { d[i] = i * i }\nfor i in 0..1000 step 2 { d.remove(i) }\nlet s = 0\nfor k, v in d { s += v - k * k }\nprint(d.size, d[999], d[998], s)", "500 998001 null 0"));
    NT_EXPECT(m.prints("let l = [1]\nl.add(l)\nlet d = {l: l}\nl.add(d)\nprint(l.size, text(l).startsWith(\"[1, [1, [1, [1, [...]\"))", "3 true"));
}

NT_TEST(Script, Errors) {
    Machine m;
    const auto fails = [&](StringView source, StringView expected) {
        const String result = m.run(source);
        if (result.view().contains(expected)) return true;
        NT_LOG_ERROR("ScriptTests", "%.*s\n  gives: %s", static_cast<int>(source.size()), source.data(), result.cStr());
        return false;
    };
    // While it is read
    NT_EXPECT(fails("let a = 1\nprint(b)", "Test:2: there is no \"b\""));
    NT_EXPECT(fails("let a = 1\nb = 2", "2:1: there is no variable \"b\""));
    NT_EXPECT(fails("let = 3", "1:5: after \"let\""));
    NT_EXPECT(fails("print(1", "not closed with )"));
    NT_EXPECT(fails("print(\"abc)", "not closed with \""));
    NT_EXPECT(fails("fn f() { print(1)", "not closed with }"));
    NT_EXPECT(fails("1 + 2", "does nothing"));
    NT_EXPECT(fails("let a = 1 let b = 2", "end of the line"));
    NT_EXPECT(fails("if 1 && 2 { }", "write \"and\""));
    NT_EXPECT(fails("fn f() { }\nf = 2", "cannot be changed"));
    NT_EXPECT(fails("let a = 1\nlet a = 2", "two \"a\""));
    NT_EXPECT(fails("break", "no loop"));
    NT_EXPECT(fails("print(1 < 2 < 3)", "two values at a time"));
    NT_EXPECT(fails("fn f() { let self = 1 }", "is the name of what the script belongs to"));
    NT_EXPECT(fails("let self = 1", "two \"self\""));
    // While it runs, with the way there
    NT_EXPECT(fails("fn a(x) {\n  return x.y.z\n}\nfn b() {\n  a({})\n}\nb()", "Test:2: this is null: it has no \"z\"\n    in a, Test:2\n    in b, Test:5\n    in the script, Test:7"));
    NT_EXPECT(fails("print(1 + null)", "there is no a number + null"));
    NT_EXPECT(fails("print([1][1])", "no item 1: it has 1"));
    NT_EXPECT(fails("print(1 < \"a\")", "no order"));
    NT_EXPECT(fails("let x = 3\nx()", "a number cannot be called"));
    NT_EXPECT(fails("let x = {}\nx.go()", "has no \"go\" to call"));
    NT_EXPECT(fails("fn f(a) { }\nf()", "f needs 1 value, not 0"));
    NT_EXPECT(fails("sqrt(\"4\")", "value 1 of sqrt must be a number, not a text"));
    NT_EXPECT(fails("print([1].map())", "map needs 1 value, not 0"));
    NT_EXPECT(fails("assert(1 == 2, \"broken\")", "broken"));
    NT_EXPECT(fails("fn f() { wait(1) }\nf()", "only functions can wait"));
    // These would never end.
    NT_EXPECT(fails("while true { }", "takes too long"));
    NT_EXPECT(fails("fn f() => f()\nf()", "too many calls"));
    NT_EXPECT(fails("[1].each(fn(x) { while true { } })", "takes too long"));
    // The machine goes on.
    NT_EXPECT(m.prints("print(1)", "1"));
}

NT_TEST(Script, Memory) {
    VmDesc desc;
    desc.maxMemory = 8u << 20;
    Machine m(desc);
    NT_EXPECT(m.run("let l = []\nwhile true { l.add([1, 2, 3]) }").view().contains("too much memory"));
    NT_EXPECT(m.run("let s = \"abcdefgh\"\nwhile true { s = s + s }").view().contains("too much memory"));
    NT_EXPECT(m.run("let s = \"abcdefgh\".repeat(1000000000)").view().contains("too much memory"));
    NT_EXPECT(m.run("let s = \"a\".repeat(1000000)\nprint(s.replace(\"a\", s).size)").view().contains("too much memory"));
    // Much garbage, little memory
    NT_EXPECT(m.prints("let keep = {}\nfor i in 0..200000 { keep[i % 50] = [i, \"text {i}\", {n: i}, fn() => i] }\nlet s = 0\nfor k, v in keep { s += v[0] - v[2].n + v[3]() - number(v[1].slice(5)) }\nprint(s, keep.size)", "0 50"));
    NT_EXPECT(m.vm.collections() > 3);
    m.vm.collect();
    for (u32 i = 0; i < 100; ++i) m.vm.update(0.01);
    m.vm.collect();
    m.vm.update(0.0);
    NT_LOG_INFO("ScriptTests", "%llu bytes after all", static_cast<unsigned long long>(m.vm.memory()));
    NT_EXPECT(m.vm.memory() < 1u << 20);
}

NT_TEST(Script, Waiting) {
    Machine m;
    Module* script = m.load("fn go(n) {\n for i in 0..n { print(i)\n wait(1) }\n return \"end\" }\n"
                            "fn both() { let t = run(go, 2)\n print(\"after\", t.done)\n waitUntil(fn() => t.done)\n print(\"over\", t.result) }\n"
                            "fn halt() { let t = run(fn() { while true { print(\"tick\")\n wait() } })\n wait(0.05)\n stop(t)\n print(\"stopped\") }\n"
                            "fn deep() { [1, 2].each(fn(x) { wait(1)\n print(x) })\n print(\"done\") }\n"
                            "fn bad() { wait(1)\n null.x() }\n"
                            "fn later() { let n = 0\n let t = every(1, fn() { n += 1\n print(n) })\n after(3.5, fn() { stop(t)\n print(\"off\") }) }");
    NT_REQUIRE(script);
    Vm& vm = m.vm;
    const auto call = [&](const char* name) { return vm.call(vm.function(script, name), {}, script); };
    NT_EXPECT(call("both") == Outcome::Waiting);
    NT_EXPECT(m.host.printed == "0|after false");
    vm.update(0.5);
    NT_EXPECT(m.host.printed == "0|after false");
    vm.update(0.6);
    NT_EXPECT(m.host.printed == "0|after false|1");
    vm.update(1.1);
    vm.update(0.0);
    NT_EXPECT(m.host.printed == "0|after false|1|over end");
    NT_EXPECT_EQ(vm.waiting(), 0u);
    m.host.printed.clear();
    NT_EXPECT(call("halt") == Outcome::Waiting);
    for (u32 i = 0; i < 10; ++i) vm.update(0.02);
    NT_EXPECT(m.host.printed == "tick|tick|tick|stopped" || m.host.printed == "tick|tick|tick|tick|stopped");
    NT_EXPECT_EQ(vm.waiting(), 0u);
    m.host.printed.clear();
    call("deep");
    for (u32 i = 0; i < 5; ++i) vm.collect(), vm.update(0.6);
    NT_EXPECT(m.host.printed == "1|2|done");
    call("bad");
    vm.update(1.0);
    NT_EXPECT(m.host.errors.view().contains("in bad"));
    m.host.printed.clear();
    call("later");
    for (u32 i = 0; i < 12; ++i) vm.update(0.5);
    NT_EXPECT(m.host.printed == "1|2|3|off");
    Value task;
    NT_EXPECT(vm.call(vm.function(script, "deep"), {}, script, &task) == Outcome::Waiting && !Vm::over(task));
    vm.keep(task);
    for (u32 i = 0; i < 3; ++i) vm.collect(), vm.update(1.0);
    NT_EXPECT(Vm::over(task));
    vm.release(task);
    // Its tasks end with it.
    call("deep");
    NT_EXPECT_EQ(vm.waiting(), 1u);
    vm.stop(script);
    NT_EXPECT_EQ(vm.waiting(), 0u);
}

NT_TEST(Script, FromOutside) {
    Machine m;
    m.vm.define("twice", [](Call& c) { return Value(c.number(0) * 2.0); }, 1, 1);
    m.vm.property(Type::Entity, "name", [](Call& c) { return c.vm.text(String::format("E%u", static_cast<u32>(c.args[0].bits())).view()); });
    m.vm.method(Type::Entity, "greet", [](Call& c) { return c.vm.text(String::format("%s to %u", String(c.text(1)).cStr(), static_cast<u32>(c.args[0].bits())).view()); }, 1, 1);
    Map* properties = m.vm.map();
    properties->set(m.vm.text("speed"), Value(9));
    Vm::ModuleDesc desc;
    desc.self = Value::entity(7);
    desc.properties = properties;
    Module* script = m.load("prop speed = 4\nprop size = speed + 1\nlet count = 0\n"
                            "fn hit(by, extra) { count += by\n self.health -= by\n return self.name + \" \" + self.greet(\"hi\") }", desc);
    NT_REQUIRE(script);
    Value value;
    NT_EXPECT(m.vm.get(script, "speed", value) && value == Value(9));
    NT_EXPECT(m.vm.get(script, "size", value) && value == Value(10));
    NT_EXPECT(Vm::defaultOf(script, 1) == Value(4));
    const Value args[] = {Value(3), Value(), Value()};
    Value result;
    NT_EXPECT(m.vm.call(m.vm.function(script, "hit"), args, script, &result) == Outcome::Done); // one more than it wants
    NT_EXPECT(result.view() == "E7 hi to 7");
    NT_EXPECT_EQ(m.host.health, 97.0);
    NT_EXPECT(m.vm.get(script, "count", value) && value == Value(3));
    NT_EXPECT(m.vm.function(script, "nothing").isNull() && m.vm.call(Value()) == Outcome::Done);
    // Scripts that use others
    struct Shared {
        Machine& m;
        Module* tools;
    } shared{m, m.load("let used = 0\nfn half(x) { used += 1\n return x / 2 }")};
    Vm::ModuleDesc second;
    second.user = &shared;
    second.import = [](void* user, StringView path) { return path == "Tools" ? static_cast<Shared*>(user)->tools : nullptr; };
    NT_EXPECT(m.load("import \"Tools\" as tools\nprint(tools.half(8), tools.used, twice(4))\ntools.used = 5\nprint(tools.used)", second));
    NT_EXPECT(m.host.printed == "4 1 8|5");
    NT_EXPECT(!m.load("import \"Missing\" as tools", second) && m.host.errors.view().contains("there is no \"Missing\""));
    m.host.errors.clear();
    NT_EXPECT(m.run("print(1)\nself.nothing").view().contains("does nothing"));
}

// Whatever is in a script: no crash, and an end.
NT_TEST(Script, Fuzz) {
    const char* const samples[] = {
        "fn fib(n) => n < 2 ? n : fib(n - 1) + fib(n - 2)\nprint(fib(9), \"a{1 + 2}b\")\nfor i in 0..9 step 2 { if i > 3 and not false { break } }",
        "prop a = 1\nlet m = {x: 1, [2]: [1, 2, 3], s: \"t\"}\nm.x += 2\nm.v = vec(1, 2, 3)\nm.v.y = m[2][-1] % 2\nfor k, v in m { print(k, v) }\nwhile m.x > 0 { m.x -= 1 }",
        "fn f(a, b = 2) { let c = 0\n return fn(x) { c += x ?? b\n return c } }\nlet g = f(1)\ng(1)\nprint(g(null), [3, 1, 2].sort(fn(a, b) => a > b).map(g))\nrun(fn() { wait(1)\n print(1) })",
    };
    const char* const words[] = {"let ", "fn ", "(", ")", "{", "}", "[", "]", "=", "=>", "..", "?", ":", "??", "?.", "\"", "\n", "a", "m", "x", "1", "-", "and ", "not ", "if ", "for ", "in ", "while ", "return ", "null", ".", ",", "wait()", "self", "print"};
    Pcg32 random(5);
    VmDesc desc;
    desc.maxSteps = 20000;
    desc.maxMemory = 4u << 20;
    Machine m(desc);
    u32 ran = 0;
    for (u32 round = 0; round < 6000; ++round) {
        String source(samples[random.nextBelow(3)]);
        for (u32 changes = 1 + random.nextBelow(2); changes > 0; --changes) {
            const u32 at = random.nextBelow(source.size() + 1);
            const u32 removed = random.nextBelow(4) ? random.nextBelow(6) : 0;
            String next(source.view().substr(0, at));
            if (random.nextBelow(3)) next += words[random.nextBelow(static_cast<u32>(sizeof(words) / sizeof(words[0])))];
            else if (random.nextBelow(4) == 0) next += static_cast<char>(random.nextBelow(256));
            if (at + removed < source.size()) next += source.view().substr(at + removed);
            source = next;
        }
        Compiled compiled;
        CompileError error;
        if (!compile(source.view(), "Fuzz", compiled, &error)) {
            NT_EXPECT(!error.message.empty() && error.line > 0);
            continue;
        }
        m.host.printed.clear();
        m.host.errors.clear();
        if (m.vm.make(m.vm.load(compiled))) ++ran;
        m.vm.update(0.5);
        if (round % 50 == 0) m.vm.collect();
    }
    NT_LOG_INFO("ScriptTests", "%u of 6000 ran", ran);
    NT_EXPECT(ran > 300);
}
