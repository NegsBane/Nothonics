#include "Parser.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::docs {

namespace {

bool isWordLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

StringView trimmed(StringView s) {
    while (!s.empty() && isSpace(s[0])) s = s.substr(1);
    while (!s.empty() && isSpace(s[s.size() - 1])) s = s.substr(0, s.size() - 1);
    return s;
}
// The words at its start, without what comes before them
bool takeWord(StringView& s, StringView word) {
    if (!s.startsWith(word) || (s.size() > word.size() && isWordLetter(s[word.size()]))) return false;
    s = trimmed(s.substr(word.size()));
    return true;
}
bool hasWord(StringView s, StringView word) {
    for (usize i = 0; i + word.size() <= s.size(); ++i) {
        if (s.substr(i, word.size()) == word && (i == 0 || !isWordLetter(s[i - 1])) && (i + word.size() == s.size() || !isWordLetter(s[i + word.size()]))) return true;
    }
    return false;
}

class Parser {
public:
    Parser(StringView text, Header& to, String& trouble) : m_text(text), m_header(to), m_problem(trouble) {}

    bool run() {
        // The first comment that stands alone speaks for the file
        m_introOpen = true;
        return scope(m_header.items, String(), true, true) && m_at >= m_text.size();
    }

private:
    char at(usize i) const { return i < m_text.size() ? m_text[i] : '\0'; }
    bool failed(const char* what) {
        u32 line = 1;
        for (usize i = 0; i < m_at && i < m_text.size(); ++i) line += m_text[i] == '\n';
        m_problem = String::format("line %u: %s", line, what);
        return false;
    }

    // Past a comment or a literal that begins here; false if there is none.
    bool skipQuiet(usize& i) const {
        if (at(i) == '/' && at(i + 1) == '/') {
            while (i < m_text.size() && m_text[i] != '\n') ++i;
            return true;
        }
        if (at(i) == '/' && at(i + 1) == '*') {
            i += 2;
            while (i < m_text.size() && !(m_text[i] == '*' && at(i + 1) == '/')) ++i;
            i += 2;
            return true;
        }
        const char quote = at(i);
        if (quote == '"' || (quote == '\'' && (i == 0 || !isWordLetter(m_text[i - 1])))) { // not 1'000
            ++i;
            while (i < m_text.size() && m_text[i] != quote) i += m_text[i] == '\\' ? 2 : 1;
            ++i;
            return true;
        }
        return false;
    }
    // From an opening bracket past its partner
    bool skipPair(usize& i) const {
        u32 depth = 0;
        while (i < m_text.size()) {
            if (skipQuiet(i)) continue;
            const char c = m_text[i++];
            if (c == '(' || c == '{' || c == '[') ++depth;
            if ((c == ')' || c == '}' || c == ']') && --depth == 0) return true;
        }
        return false;
    }

    // Comments and blank lines before the next declaration. What does not touch it becomes a note of its own.
    void comments(Array<Item>& items, bool publicPart) {
        m_comment.clear();
        while (m_at < m_text.size()) {
            u32 lines = 0;
            while (m_at < m_text.size() && isSpace(m_text[m_at])) lines += m_text[m_at++] == '\n';
            if (lines > 1 && !m_comment.empty()) flushNote(items, publicPart);
            if (!(at(m_at) == '/' && at(m_at + 1) == '/')) break;
            usize end = m_at;
            while (end < m_text.size() && m_text[end] != '\n') ++end;
            StringView line = m_text.substr(m_at + 2, end - m_at - 2);
            while (line.endsWith("\r")) line = line.substr(0, line.size() - 1);
            if (line.startsWith(" ")) line = line.substr(1);
            m_at = end;
            if (line.startsWith("---")) { // a heading
                while (line.startsWith("-") || line.startsWith(" ")) line = line.substr(1);
                while (line.endsWith("-") || line.endsWith(" ")) line = line.substr(0, line.size() - 1);
                flushNote(items, publicPart);
                if (!line.empty() && publicPart) {
                    Item& heading = items.emplace();
                    heading.kind = Kind::Heading;
                    heading.name = String(line);
                }
                continue;
            }
            m_comment.append(line);
            m_comment.append('\n');
        }
    }
    void flushNote(Array<Item>& items, bool publicPart) {
        if (m_comment.empty()) return;
        if (m_introOpen) {
            m_header.intro = move(m_comment);
            m_introOpen = false;
        } else if (publicPart) {
            Item& note = items.emplace();
            note.comment = move(m_comment);
        }
        m_comment = String();
    }
    // A comment on the same line, after a declaration
    void trailing(Item& item) {
        usize i = m_at;
        while (at(i) == ' ' || at(i) == '\t') ++i;
        if (!(at(i) == '/' && at(i + 1) == '/')) return;
        usize end = i;
        while (end < m_text.size() && m_text[end] != '\n') ++end;
        m_at = end;
        item.comment.append(trimmed(m_text.substr(i + 2, end - i - 2)));
        item.comment.append('\n');
        // It may go on in the lines below, further to the right than any declaration
        usize column = 0;
        for (usize b = i; b > 0 && m_text[b - 1] != '\n'; --b) ++column;
        while (at(m_at) == '\n') {
            usize next = m_at + 1, spaces = 0;
            while (at(next) == ' ') ++next, ++spaces;
            if (spaces < 12 || spaces + 1 < column || !(at(next) == '/' && at(next + 1) == '/')) break;
            end = next;
            while (end < m_text.size() && m_text[end] != '\n') ++end;
            item.comment.append(trimmed(m_text.substr(next + 2, end - next - 2)));
            item.comment.append('\n');
            m_at = end;
        }
    }

    // Declarations up to the end of the text or the brace that closes the scope
    bool scope(Array<Item>& items, const String& name, bool outermost, bool publicPart) {
        for (;;) {
            comments(items, publicPart);
            if (m_at >= m_text.size()) {
                flushNote(items, publicPart);
                return outermost || failed("a brace is not closed");
            }
            const char c = m_text[m_at];
            if (c == '}') {
                flushNote(items, publicPart);
                return !outermost || failed("a brace too many");
            }
            if (c == ';') {
                ++m_at;
                continue;
            }
            if (c == '#') {
                preprocessor(items);
                continue;
            }
            if (c == '/' && at(m_at + 1) == '*') {
                skipQuiet(m_at);
                continue;
            }
            bool label = false;
            constexpr const char* kLabels[] = {"public:", "protected:", "private:"};
            for (u32 l = 0; l < 3; ++l) {
                if (!m_text.substr(m_at).startsWith(kLabels[l])) continue;
                m_at += StringView(kLabels[l]).size();
                publicPart = l == 0;
                label = true;
            }
            if (!label && !declaration(items, name, publicPart)) return false;
        }
    }

    void preprocessor(Array<Item>& items) {
        const usize begin = m_at;
        while (m_at < m_text.size() && !(m_text[m_at] == '\n' && m_text[m_at - 1] != '\\' && !(m_text[m_at - 1] == '\r' && m_text[m_at - 2] == '\\'))) ++m_at;
        StringView line = m_text.substr(begin, m_at - begin);
        if (line.startsWith("#pragma") || line.startsWith("#include")) {
            if (m_introOpen && !m_comment.empty()) flushNote(items, true);
            return;
        }
        if (!line.startsWith("#define ")) return;
        line = line.substr(8);
        usize end = 0;
        while (end < line.size() && isWordLetter(line[end])) ++end;
        const StringView name = line.substr(0, end);
        if (end < line.size() && line[end] == '(') {
            while (end < line.size() && line[end] != ')') ++end;
            ++end;
        }
        if (m_comment.empty()) return; // helpers
        m_introOpen = false;
        Item& item = items.emplace();
        item.kind = Kind::Macro;
        item.name = String(name);
        item.code = String(line.substr(0, end));
        item.comment = move(m_comment);
        m_comment = String();
    }

    bool declaration(Array<Item>& items, const String& scopeName, bool publicPart) {
        String comment = move(m_comment);
        m_comment = String();
        const usize begin = m_at;
        usize i = m_at, headEnd = 0;
        // Macros that make declarations need no semicolon
        usize word = m_at;
        while (isWordLetter(at(word))) ++word;
        if (m_text.substr(m_at).startsWith("NT_") && at(word) == '(') {
            if (!skipPair(word)) return failed("a macro is not closed");
            m_at = word;
            Item unused;
            trailing(unused);
            return true;
        }
        bool body = false, call = false;
        // To the semicolon or the body
        while (i < m_text.size()) {
            if (skipQuiet(i)) continue;
            const char c = m_text[i];
            if (c == ';') {
                headEnd = i++;
                break;
            }
            if (c == '(' || c == '[') {
                call |= c == '(';
                if (!skipPair(i)) return failed("a bracket is not closed");
                continue;
            }
            if (c == ':' && at(i + 1) == ':') {
                i += 2;
                continue;
            }
            if (c == ':' && call && !hasTopLevel(withoutTemplate(trimmed(m_text.substr(begin, i - begin))), '=')) { // what a constructor initializes
                headEnd = i++;
                while (i < m_text.size()) {
                    while (i < m_text.size() && at(i) != '(' && at(i) != '{') ++i;
                    if (!skipPair(i)) return failed("an initializer is not closed");
                    while (isSpace(at(i))) ++i;
                    if (at(i) != ',') break;
                }
                if (at(i) != '{' || !skipPair(i)) return failed("a constructor without a body");
                body = true;
                break;
            }
            if (c == '{') {
                headEnd = i;
                body = true;
                break;
            }
            if (c == '}') return failed("a declaration has no end");
            ++i;
        }
        if (headEnd == 0) return failed("a declaration has no end");
        const StringView head = trimmed(m_text.substr(begin, headEnd - begin));
        if (m_introOpen) { // the comment before the first namespace is about the file
            m_introOpen = false;
            if (head.startsWith("namespace") || head.startsWith("extern \"C\"")) {
                m_header.intro = move(comment);
                comment = String();
            }
        }

        StringView rest = head;
        if (body && takeWord(rest, "namespace")) {
            m_at = i + 1;
            String inner = scopeName;
            if (!inner.empty() && !rest.empty()) inner.append("::");
            inner.append(rest);
            const bool internal = rest.empty() || rest.endsWith("detail");
            Array<Item> hidden;
            if (!scope(internal ? hidden : items, inner, false, true)) return false;
            ++m_at;
            Item closing; // "// namespace nt"
            trailing(closing);
            return true;
        }
        if (body && head.startsWith("extern \"C\"") && !call) {
            m_at = i + 1;
            if (!scope(items, scopeName, false, publicPart)) return false;
            ++m_at;
            return true;
        }

        Item item;
        item.scope = scopeName;
        item.comment = move(comment);
        // What it is
        const StringView plain = withoutTemplate(head);
        rest = plain;
        const bool friendly = takeWord(rest, "friend");
        const bool isEnum = takeWord(rest, "enum");
        const bool isType = isEnum ? (takeWord(rest, "class") || takeWord(rest, "struct") || true) : takeWord(rest, "class") || takeWord(rest, "struct") || takeWord(rest, "union");
        if (isType && (body || !hasWord(head, "operator")) && (body || !call)) {
            item.reflect = takeWord(rest, "NT_REFLECT");
            if (rest.startsWith("alignas")) {
                usize end = 7;
                while (end < rest.size() && rest[end] != ')') ++end;
                rest = trimmed(rest.substr(end + 1));
            }
            usize end = 0;
            while (end < rest.size() && (isWordLetter(rest[end]) || rest[end] == ':')) {
                if (rest[end] == ':' && !(end + 1 < rest.size() && rest[end + 1] == ':')) break;
                end += rest[end] == ':' ? 2 : 1;
            }
            item.name = String(rest.substr(0, end));
            item.kind = isEnum ? Kind::Enum : Kind::Type;
            item.code = String(head);
            if (!body) { // only announced
                m_at = i;
                Item unused;
                trailing(unused);
                return true;
            }
            if (isEnum) {
                usize close = i;
                if (!skipPair(close)) return failed("an enum is not closed");
                item.code.append(' ');
                item.code.append(m_text.substr(i, close - i));
                m_at = close;
            } else {
                m_at = i + 1;
                const bool open = hasWord(head, "struct") || hasWord(head, "union");
                if (!scope(item.members, scopeName, false, open)) return false;
                ++m_at;
            }
            // Maybe a variable of this type follows
            while (m_at < m_text.size() && m_text[m_at] != ';') ++m_at;
            ++m_at;
            trailing(item);
            if (publicPart && !friendly && !item.name.empty()) items.push(move(item));
            else if (publicPart && item.name.empty()) {
                for (Item& member : item.members) items.push(move(member)); // anonymous ones
                if (isEnum) items.push(move(item));
            }
            return true;
        }

        // Functions and values
        bool function = call;
        String code(head);
        if (body && headEnd == i) {
            // `int x{1}` against `int f() {`
            const bool value = !call || hasTopLevel(plain, '=');
            if (!skipPair(i)) return failed("a body is not closed");
            if (value) {
                function = false;
                const usize from = headEnd;
                while (i < m_text.size() && m_text[i] != ';') {
                    if (skipQuiet(i)) continue;
                    if (m_text[i] != '{' && m_text[i] != '(') ++i;
                    else if (!skipPair(i)) return failed("a value is not closed");
                }
                const StringView initial = m_text.substr(from, i - from);
                if (initial.size() < 100 && initial.find("\n") == StringView::kNotFound) code.append(initial);
                else code.append("{...}");
                ++i;
            }
        }
        m_at = i;
        trailing(item);
        rest = plain;
        const bool alias = takeWord(rest, "using") || takeWord(rest, "typedef");
        if (!publicPart || friendly || head.startsWith("static_assert") || code.view().endsWith("= delete") || code.view().find("~") != StringView::kNotFound || (alias && head.find("=") == StringView::kNotFound)) return true;
        if (function && !hasTopLevel(plain, '=')) {
            item.kind = Kind::Function;
            item.name = String(functionName(plain));
        } else if (alias) {
            item.kind = Kind::Alias;
            usize end = 0;
            while (end < rest.size() && isWordLetter(rest[end])) ++end;
            item.name = String(rest.substr(0, end));
        } else {
            item.kind = Kind::Value;
            item.name = String(valueName(plain));
        }
        // Functions such as `a = default` or `= 0` keep their name
        if (item.kind == Kind::Value && function) item.kind = Kind::Function, item.name = String(functionName(plain));
        item.code = move(code);
        items.push(move(item));
        return true;
    }

    static StringView withoutTemplate(StringView s) {
        while (takeWord(s, "template")) {
            u32 depth = 0;
            usize end = 0;
            for (; end < s.size(); ++end) {
                if (s[end] == '<') ++depth;
                if (s[end] == '>' && --depth == 0) break;
            }
            s = trimmed(s.substr(end < s.size() ? end + 1 : end));
            if (!s.startsWith("requires")) continue;
            usize paren = s.find("(");
            i32 open = 0;
            for (; paren < s.size(); ++paren) {
                open += s[paren] == '(' ? 1 : s[paren] == ')' ? -1 : 0;
                if (open == 0) break;
            }
            s = trimmed(s.substr(min(paren + 1, s.size())));
        }
        return s;
    }
    static bool hasTopLevel(StringView s, char wanted) {
        i32 depth = 0;
        for (usize i = 0; i < s.size(); ++i) {
            if (s[i] == '(' || s[i] == '[' || s[i] == '{') ++depth;
            if (s[i] == ')' || s[i] == ']' || s[i] == '}') --depth;
            if (depth != 0 || s[i] != wanted) continue;
            const bool compares = (i > 0 && (s[i - 1] == '=' || s[i - 1] == '!' || s[i - 1] == '<' || s[i - 1] == '>')) || (i + 1 < s.size() && s[i + 1] == '=');
            const bool symbol = i >= 8 && s.substr(i - 8, 8) == "operator";
            const bool special = trimmed(s.substr(i + 1)) == "default" || trimmed(s.substr(i + 1)) == "0" || trimmed(s.substr(i + 1)) == "delete";
            if (!compares && !symbol && !special) return true;
        }
        return false;
    }
    static StringView functionName(StringView head) {
        const usize op = head.find("operator");
        usize paren = 0;
        i32 angle = 0;
        // The parenthesis after the name: not one of alignas, decltype or a template argument
        for (; paren < head.size(); ++paren) {
            if (head[paren] == '<') ++angle;
            if (head[paren] == '>' && angle > 0 && head[paren - 1] != '-') --angle;
            if (head[paren] == '(' && (angle == 0 || op != StringView::kNotFound)) break;
        }
        if (op != StringView::kNotFound && op < paren) {
            if (head.substr(op).startsWith("operator()")) paren = op + 10;
            return trimmed(head.substr(op, paren - op));
        }
        usize begin = paren;
        while (begin > 0 && (isWordLetter(head[begin - 1]) || head[begin - 1] == '~')) --begin;
        return head.substr(begin, paren - begin);
    }
    static StringView valueName(StringView head) {
        usize end = 0;
        i32 depth = 0;
        for (; end < head.size(); ++end) {
            const char c = head[end];
            if (c == '<') ++depth;
            if (c == '>') --depth;
            if (depth == 0 && (c == '=' || c == '[' || c == ',')) break;
        }
        while (end > 0 && isSpace(head[end - 1])) --end;
        usize begin = end;
        while (begin > 0 && isWordLetter(head[begin - 1])) --begin;
        return head.substr(begin, end - begin);
    }

    StringView m_text;
    usize m_at = 0;
    Header& m_header;
    String& m_problem;
    String m_comment;
    bool m_introOpen = false;
};

} // namespace

bool parseHeader(StringView text, Header& header, String& problem) { return Parser(text, header, problem).run(); }

} // namespace nt::docs
