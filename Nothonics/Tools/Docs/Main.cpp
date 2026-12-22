// Writes the API documentation: a page for each public header, an overview and a search that work without a server.
#include "Parser.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

using namespace nt;
using namespace nt::docs;

namespace {

constexpr const char* kStyle = R"(:root{--text:#1d2330;--soft:#5b6475;--back:#fff;--side:#f5f6f9;--line:#dfe3ea;--code:#f3f5f9;--link:#1c5fd0;--word:#8a3ea8}
@media(prefers-color-scheme:dark){:root{--text:#dfe4ee;--soft:#97a1b5;--back:#14171e;--side:#1a1e27;--line:#2c3342;--code:#1d222d;--link:#82b1ff;--word:#cf9bea}}
*{box-sizing:border-box}body{margin:0;color:var(--text);background:var(--back);font:16px/1.55 "Segoe UI",system-ui,sans-serif;display:grid;grid-template-columns:280px minmax(0,1fr)}
nav{background:var(--side);border-right:1px solid var(--line);height:100vh;position:sticky;top:0;overflow:auto;padding:20px 16px;font-size:14px}
nav h2{font-size:12px;font-weight:600;color:var(--soft);margin:18px 0 4px}nav a{display:block;padding:2px 0;overflow-wrap:anywhere}
main{padding:32px 48px 96px;max-width:1000px}h1{font-size:28px;margin:0 0 4px;overflow-wrap:anywhere}h2{font-size:20px;margin:40px 0 8px}h3{font-size:17px;margin:32px 0 6px}
a{color:var(--link);text-decoration:none}a:hover{text-decoration:underline}.path{color:var(--soft);margin:0 0 20px}
pre{background:var(--code);border:1px solid var(--line);border-radius:6px;padding:10px 14px;overflow-x:auto;margin:6px 0;font:13.5px/1.5 "Cascadia Mono",Consolas,monospace}
pre b{color:var(--word);font-weight:400}p{margin:6px 0}section{margin:22px 0;scroll-margin-top:16px}.members{border-left:2px solid var(--line);padding-left:18px}.members section{margin:12px 0}
input{width:100%;padding:8px 10px;font:inherit;color:inherit;background:var(--back);border:1px solid var(--line);border-radius:6px}input:focus{outline:2px solid var(--link)}
#found a{padding:4px 0}#found small{color:var(--soft)}dl{display:grid;grid-template-columns:max-content 1fr;gap:4px 20px}dd{margin:0;color:var(--soft)}
@media(max-width:800px){body{display:block}nav{height:auto;position:static;border:0}main{padding:20px}dl{display:block}dd{margin-bottom:8px}})";

constexpr const char* kSearch = R"(const box=document.getElementById('search'),found=document.getElementById('found'),rest=document.getElementById('rest');
box.addEventListener('input',()=>{const q=box.value.trim().toLowerCase();found.textContent='';rest.hidden=!!q;if(!q)return;
const hits=symbols.map(s=>{const n=s[0].toLowerCase(),i=n.indexOf(q);return i<0?null:[(n===q?0:i===0?1:2)*1000+n.length,s]}).filter(Boolean).sort((a,b)=>a[0]-b[0]).slice(0,40);
for(const [,s] of hits){const a=document.createElement('a');a.href=s[1];a.textContent=s[0]+' ';const m=document.createElement('small');m.textContent=s[2];a.append(m);found.append(a)}
if(!hits.length)found.textContent='Nothing has this name.'});
addEventListener('keydown',e=>{if(e.key==='/'&&document.activeElement!==box){e.preventDefault();box.focus()}});)";

struct Site {
    Array<Header> headers;
    HashMap<String, String> links; // type name to page and anchor
    String symbols;                // for the search
    u32 items = 0, documented = 0;
};

bool isWordLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

void escape(String& out, StringView text) {
    for (const char c : text) {
        if (c == '<') out.append("&lt;");
        else if (c == '>') out.append("&gt;");
        else if (c == '&') out.append("&amp;");
        else if (c == '"') out.append("&quot;");
        else out.append(c);
    }
}

String pageName(const Header& h) {
    String name(h.module);
    name.append('-');
    name.append(platform::pathStem(h.path.view()));
    name.append(".html");
    return name;
}

// Code with links to the types in it. Lines lose the indentation that all have in common.
void writeCode(const Site& site, String& out, StringView code, StringView self) {
    static constexpr StringView kWords[] = {"bool", "class", "const", "constexpr", "consteval", "enum", "explicit", "f32", "f64", "false", "i16", "i32", "i64", "i8", "inline", "noexcept", "nullptr", "operator", "override", "static", "struct", "template", "true", "typename", "u16", "u32", "u64", "u8", "union", "using", "usize", "virtual", "void", "char", "default", "auto", "NT_FORCEINLINE"};
    usize margin = 1000;
    for (usize i = 0; i < code.size(); ++i) {
        if (code[i] != '\n') continue;
        usize spaces = 0;
        while (i + 1 + spaces < code.size() && code[i + 1 + spaces] == ' ') ++spaces;
        if (i + 1 + spaces < code.size() && code[i + 1 + spaces] != '\n' && spaces < margin) margin = spaces;
    }
    out.append("<pre>");
    for (usize i = 0; i < code.size();) {
        if (code[i] == '\r') {
            ++i;
        } else if (code[i] == '\n') {
            out.append('\n');
            ++i;
            for (usize s = 0; s < margin && i < code.size() && code[i] == ' '; ++s) ++i;
        } else if (code[i] == '/' && i + 1 < code.size() && code[i + 1] == '/') {
            const usize begin = i;
            while (i < code.size() && code[i] != '\n') ++i;
            escape(out, code.substr(begin, i - begin));
        } else if (isWordLetter(code[i])) {
            const usize begin = i;
            while (i < code.size() && isWordLetter(code[i])) ++i;
            const StringView word = code.substr(begin, i - begin);
            bool known = false;
            for (const StringView w : kWords) known |= w == word;
            const String* link = known || word == self ? nullptr : site.links.find(String(word));
            if (known) out.appendFormat("<b>%s</b>", String(word).cStr());
            else if (link) out.appendFormat("<a href=\"%s\">%s</a>", link->cStr(), String(word).cStr());
            else out.append(word);
        } else {
            escape(out, code.substr(i++, 1));
        }
    }
    out.append("</pre>\n");
}

// Comments: paragraphs, and lines that are indented further are code.
void writeProse(const Site& site, String& out, StringView text) {
    bool paragraph = false;
    String code;
    const auto endCode = [&] {
        if (code.empty()) return;
        while (code.view().endsWith("\n")) code = String(code.view().substr(0, code.size() - 1));
        writeCode(site, out, code.view(), "");
        code.clear();
    };
    while (!text.empty()) {
        const usize end = text.find("\n");
        const StringView line = end == StringView::kNotFound ? text : text.substr(0, end);
        text = end == StringView::kNotFound ? StringView() : text.substr(end + 1);
        if (line.startsWith("  ")) {
            if (paragraph) out.append("</p>\n"), paragraph = false;
            if (code.empty()) code.append('\n'); // <pre> leaves out the first one
            code.append(line);
            code.append('\n');
            continue;
        }
        if (line.empty()) {
            if (paragraph) out.append("</p>\n"), paragraph = false;
            if (!code.empty()) code.append('\n');
            continue;
        }
        endCode();
        if (!paragraph) out.append("<p>"), paragraph = true;
        else out.append(' ');
        escape(out, line);
    }
    if (paragraph) out.append("</p>\n");
    endCode();
}

String firstSentence(StringView text) {
    String out;
    for (usize i = 0; i < text.size(); ++i) {
        const char c = text[i] == '\n' ? ' ' : text[i];
        if (text[i] == '\n' && i + 1 < text.size() && (text[i + 1] == '\n' || text[i + 1] == ' ')) break;
        out.append(c);
        if (((c == '.' && !(i > 0 && text[i - 1] == '.')) || (c == ':' && text[i + 1 < text.size() ? i + 1 : i] == '\n')) && i + 1 < text.size() && (text[i + 1] == ' ' || text[i + 1] == '\n')) break;
    }
    while (out.view().endsWith(" ") || out.view().endsWith(":")) out = String(out.view().substr(0, out.size() - 1));
    return out;
}

String anchorOf(const Item& item, StringView owner) {
    String anchor(owner);
    if (!owner.empty()) anchor.append('.');
    for (const char c : item.name.view()) {
        if (isWordLetter(c)) anchor.append(c);
        else if (c != ' ') anchor.appendFormat("-%u", static_cast<u32>(static_cast<u8>(c)));
    }
    return anchor;
}

void collect(Site& site, const Header& h, const Array<Item>& items, StringView owner) {
    const String page = pageName(h);
    for (const Item& item : items) {
        if (item.name.empty() || item.kind == Kind::Heading) continue;
        const String anchor = anchorOf(item, owner);
        ++site.items;
        site.documented += !item.comment.empty();
        String target = page;
        target.append('#');
        target.append(anchor);
        if (item.kind == Kind::Type || item.kind == Kind::Enum || item.kind == Kind::Alias) {
            const String key(item.name);
            if (!site.links.find(key)) site.links.insert(key, target);
        }
        String full(owner);
        if (!owner.empty()) full.append("::");
        full.append(item.name);
        String quoted;
        for (const char c : full.view()) {
            if (c == '"' || c == '\\') quoted.append('\\');
            quoted.append(c);
        }
        site.symbols.appendFormat("[\"%s\",\"%s\",\"%s\"],\n", quoted.cStr(), target.cStr(), h.module.cStr());
        collect(site, h, item.members, full.view());
    }
}

void writeItems(const Site& site, String& out, const Array<Item>& items, StringView owner) {
    for (u32 i = 0; i < items.size(); ++i) {
        const Item& item = items[i];
        if (item.kind == Kind::Heading) {
            out.append(owner.empty() ? "<h2>" : "<h3>");
            escape(out, item.name.view());
            out.append(owner.empty() ? "</h2>\n" : "</h3>\n");
            continue;
        }
        if (item.name.empty()) {
            writeProse(site, out, item.comment.view());
            continue;
        }
        out.appendFormat("<section id=\"%s\">\n", anchorOf(item, owner).cStr());
        if (owner.empty() && item.kind != Kind::Function && item.kind != Kind::Value) {
            out.append("<h3>");
            escape(out, item.name.view());
            out.append("</h3>\n");
        }
        writeCode(site, out, item.code.view(), item.name.view());
        writeProse(site, out, item.comment.view());
        if (!item.members.empty()) {
            String full(owner);
            if (!owner.empty()) full.append("::");
            full.append(item.name);
            out.append("<div class=\"members\">\n");
            writeItems(site, out, item.members, full.view());
            out.append("</div>\n");
        }
        out.append("</section>\n");
    }
}

String wrapPage(StringView title, StringView side, StringView content) {
    String page("<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
    escape(page, title);
    page.append("</title><link rel=\"stylesheet\" href=\"style.css\"></head>\n<body><nav><a href=\"index.html\"><strong>Nothonics</strong></a><p><input id=\"search\" type=\"search\" placeholder=\"Search ( / )\" aria-label=\"Search\"></p><div id=\"found\"></div><div id=\"rest\">\n");
    page.append(side);
    page.append("</div></nav>\n<main>\n");
    page.append(content);
    page.append("</main><script src=\"symbols.js\"></script><script src=\"search.js\"></script></body></html>\n");
    return page;
}

int selfTest() {
    const StringView text = R"(#pragma once

#include <X.h>

// Things to test.
//
//   Thing t;
namespace nt::test {

// Forward
class Later;

// A thing.
struct Thing : Base<int> {
    explicit Thing(int a) : m_a{a}, m_b(a) { run(); }
    u32 size() const { return "}"[0]; } // how many
                                        // there are
    f32 a = 1.0f, b = 2.0f;
    // --- Second part ----
    Vec3 v{1, 2, 3};
    bool operator==(const Thing&) const = default;
private:
    int m_hidden;
};

enum class Mode : u8 { One, Two }; // which

template <typename T = Pair<int, int>>
inline T twice(T x) { return x + x; }

using Callback = void (*)(void* user);
inline constexpr u32 kMany = 5;

namespace detail { struct Secret {}; }

} // namespace nt::test
)";
    Header h;
    String problem;
    bool ok = parseHeader(text, h, problem);
    const auto find = [](const Array<Item>& items, StringView name) -> const Item* {
        for (const Item& i : items) {
            if (i.name == name) return &i;
        }
        return nullptr;
    };
    const Item *thing = find(h.items, "Thing"), *mode = find(h.items, "Mode"), *twice = find(h.items, "twice"), *many = find(h.items, "kMany"), *callback = find(h.items, "Callback");
    ok = ok && h.intro.view().startsWith("Things to test.") && thing && mode && twice && many && callback && !find(h.items, "Secret") && !find(h.items, "Later");
    ok = ok && thing->scope == "nt::test" && thing->comment == "A thing.\n" && mode->comment == "which\n" && twice->code == "template <typename T = Pair<int, int>>\ninline T twice(T x)";
    ok = ok && many->kind == Kind::Value && callback->kind == Kind::Alias;
    ok = ok && thing->members.size() == 6;
    const Item *size = ok ? find(thing->members, "size") : nullptr, *constructor = ok ? find(thing->members, "Thing") : nullptr;
    ok = ok && size && size->comment == "how many\nthere are\n" && size->code == "u32 size() const" && constructor && constructor->code == "explicit Thing(int a)";
    ok = ok && find(thing->members, "a") && find(thing->members, "v") && find(thing->members, "operator==") && thing->members[3].kind == Kind::Heading;
    Header broken;
    ok = ok && !parseHeader("namespace a { struct B {", broken, problem);
    if (!ok) {
        consolePrint(ConsoleStream::Output, "FAILED %s\nintro '%s'\n", problem.cStr(), h.intro.cStr());
        for (const Item& i : h.items) {
            consolePrint(ConsoleStream::Output, "%s | %s | %s", i.name.cStr(), i.code.cStr(), i.comment.cStr());
            for (const Item& m : i.members) consolePrint(ConsoleStream::Output, "   %s | %s | %s\n", m.name.cStr(), m.code.cStr(), m.comment.cStr());
        }
    }
    return ok ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    const CommandLine arguments(argc, argv);
    if (arguments.has("self-test")) {
        if (const int code = selfTest()) return code;
    }
    if (arguments.positional().size() != 2) {
        consolePrint(ConsoleStream::Output, "NtDocs <modules folder> <output folder>\nWrites the API documentation as a website; open index.html.\n");
        return 2;
    }
    const String modules(arguments.positional()[0]), output(arguments.positional()[1]);
    Array<String> paths;
    platform::walkDirectory(
        modules.cStr(), true,
        [](const char* path, const platform::DirectoryEntry& entry, void* user) {
            String normal;
            for (const char c : StringView(path)) normal.append(c == '\\' ? '/' : c);
            if (!entry.isDirectory && normal.view().endsWith(".h") && normal.view().find("/Include/") != StringView::kNotFound) static_cast<Array<String>*>(user)->push(normal);
            return true;
        },
        &paths);
    sort(paths.span(), [](const String& a, const String& b) { return a.view() < b.view(); });

    Site site;
    u32 problems = 0;
    for (const String& path : paths) {
        Array<u8> bytes;
        Header h;
        String problem;
        const usize include = path.view().find("/Include/");
        h.module = String(path.view().substr(0, include));
        h.path = String(path.view().substr(include + 9));
        if (platform::readFile(platform::pathJoin(modules, path).cStr(), bytes) != platform::FileError::None || !parseHeader(StringView(reinterpret_cast<const char*>(bytes.data()), bytes.size()), h, problem)) {
            consolePrint(ConsoleStream::Error, "%s: %s\n", path.cStr(), problem.empty() ? "cannot be read" : problem.cStr());
            ++problems;
            continue;
        }
        site.headers.push(move(h));
    }
    for (const Header& h : site.headers) collect(site, h, h.items, "");

    if (platform::createDirectory(output.cStr()) != platform::FileError::None) return 1;
    bool written = true;
    const auto write = [&](const char* name, StringView text) { written &= platform::writeFile(platform::pathJoin(output, name).cStr(), text.data(), text.size()) == platform::FileError::None; };
    const auto sideOf = [&](StringView module) {
        String side;
        for (u32 i = 0; i < site.headers.size(); ++i) {
            const Header& h = site.headers[i];
            const bool first = i == 0 || site.headers[i - 1].module != h.module;
            if (first) side.appendFormat("<h2>%s</h2>\n", h.module.cStr());
            if (h.module == module || (module.empty() && first)) side.appendFormat("<a href=\"%s\">%s</a>\n", pageName(h).cStr(), String(platform::pathStem(h.path.view())).cStr());
            else if (first && !module.empty()) side.appendFormat("<a href=\"index.html#%s\">All headers</a>\n", h.module.cStr());
        }
        return side;
    };
    String overview("<h1>Nothonics API</h1>\n<p class=\"path\">Every public header, by module. Press / to search.</p>\n");
    for (u32 i = 0; i < site.headers.size(); ++i) {
        const Header& h = site.headers[i];
        if (i == 0 || site.headers[i - 1].module != h.module) overview.appendFormat("%s<h2 id=\"%s\">%s</h2>\n<dl>\n", i == 0 ? "" : "</dl>\n", h.module.cStr(), h.module.cStr());
        // Without words at the top, those of the first type
        String about = firstSentence(h.intro.view());
        for (const Item& item : h.items) {
            if (about.empty() && !item.comment.empty() && item.kind != Kind::Note) about = firstSentence(item.comment.view());
        }
        overview.appendFormat("<dt><a href=\"%s\">%s</a></dt><dd>", pageName(h).cStr(), String(platform::pathStem(h.path.view())).cStr());
        escape(overview, about.view());
        overview.append("</dd>\n");

        String content = String::format("<h1>%s</h1>\n<p class=\"path\">#include &lt;%s&gt;</p>\n", String(platform::pathStem(h.path.view())).cStr(), h.path.cStr());
        writeProse(site, content, h.intro.view());
        String scope;
        Array<Item> group;
        for (const Item& item : h.items) {
            if (!item.scope.empty() && item.scope != scope) {
                writeItems(site, content, group, "");
                group.clear();
                scope = item.scope;
                content.appendFormat("<p class=\"path\">namespace %s</p>\n", scope.cStr());
            }
            group.push(item);
        }
        writeItems(site, content, group, "");
        write(pageName(h).cStr(), wrapPage(platform::pathStem(h.path.view()), sideOf(h.module.view()).view(), content.view()).view());
    }
    overview.append("</dl>\n");
    write("index.html", wrapPage("Nothonics API", sideOf("").view(), overview.view()).view());
    write("style.css", kStyle);
    write("search.js", kSearch);
    String symbols("const symbols=[\n");
    symbols.append(site.symbols);
    symbols.append("];\n");
    write("symbols.js", symbols.view());
    if (!written) consolePrint(ConsoleStream::Error, "%s cannot be written\n", output.cStr());
    consolePrint(ConsoleStream::Output, "%u headers, %u declarations, %u of them with a comment: %s\n", site.headers.size(), site.items, site.documented, platform::pathJoin(output, "index.html").cStr());
    return problems == 0 && written ? 0 : 1;
}
