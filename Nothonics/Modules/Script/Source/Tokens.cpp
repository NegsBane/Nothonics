#include "Syntax.h"

#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Utf.h>

namespace nt::script {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || static_cast<u8>(c) >= 0x80; }

struct Word {
    const char* text;
    Token token;
};
constexpr Word kWords[] = {
    {"and", Token::And},       {"break", Token::Break},   {"continue", Token::Continue}, {"else", Token::Else},
    {"false", Token::False},   {"fn", Token::Fn},   {"for", Token::For},       {"if", Token::If},             {"import", Token::Import},
    {"in", Token::In},         {"let", Token::Let}, {"not", Token::Not},       {"null", Token::Null},         {"or", Token::Or},
    {"prop", Token::Prop},     {"return", Token::Return}, {"true", Token::True},       {"while", Token::While},
};
// Longer ones first
constexpr Word kSigns[] = {
    {"..", Token::DotDot},        {"??", Token::QuestionQuestion}, {"?.", Token::QuestionDot}, {"=>", Token::Arrow},         {"+=", Token::PlusAssign},
    {"-=", Token::MinusAssign},   {"*=", Token::StarAssign},       {"/=", Token::SlashAssign}, {"%=", Token::PercentAssign}, {"==", Token::Equal},
    {"!=", Token::NotEqual},      {"<=", Token::LessEqual},        {">=", Token::GreaterEqual}, {"(", Token::ParenOpen},     {")", Token::ParenClose},
    {"[", Token::BracketOpen},    {"]", Token::BracketClose},      {"{", Token::BraceOpen},    {"}", Token::BraceClose},     {",", Token::Comma},
    {";", Token::Semicolon},      {":", Token::Colon},             {".", Token::Dot},          {"?", Token::Question},       {"+", Token::Plus},
    {"-", Token::Minus},          {"*", Token::Star},              {"/", Token::Slash},        {"%", Token::Percent},        {"=", Token::Assign},
    {"<", Token::Less},           {">", Token::Greater},
};

class Lexer {
public:
    Lexer(StringView source, Tokens& out, CompileError& error) : m_source(source), m_out(out), m_error(error) {}

    bool run() {
        if (m_source.startsWith("\xEF\xBB\xBF")) m_at = m_lineStart = 3;
        while (!m_failed) {
            skipSpace();
            if (m_failed) break;
            begin();
            if (m_at >= m_source.size()) {
                if (!m_braces.empty()) return fail("the text with this expression is not closed"), false;
                push(Token::End);
                return true;
            }
            const char c = m_source[m_at];
            if (isDigit(c)) number();
            else if (isLetter(c)) word();
            else if (c == '"') ++m_at, text();
            else if (c == '}' && !m_braces.empty() && m_braces.back() == 0) m_braces.pop(), ++m_at, text();
            else sign();
        }
        return false;
    }

private:
    char peek(u32 ahead = 0) const { return m_at + ahead < m_source.size() ? m_source[m_at + ahead] : '\0'; }

    void fail(const char* message) {
        if (m_failed) return;
        m_failed = true;
        m_error = {String(message), m_line, static_cast<u32>(m_at - m_lineStart) + 1};
    }
    void begin() {
        m_token = {};
        m_token.newLine = m_newLine;
        m_token.line = m_line;
        m_token.column = static_cast<u32>(m_at - m_lineStart) + 1;
        m_token.start = static_cast<u32>(m_at);
    }
    void push(Token token) {
        m_token.token = token;
        m_out.list.push(m_token);
        m_newLine = false;
    }
    void lineBreak() {
        ++m_line;
        m_lineStart = m_at;
        m_newLine = true;
    }

    void skipSpace() {
        while (m_at < m_source.size()) {
            const char c = m_source[m_at];
            if (c == '\n') {
                ++m_at;
                lineBreak();
            } else if (c == ' ' || c == '\t' || c == '\r') {
                ++m_at;
            } else if (c == '/' && peek(1) == '/') {
                while (m_at < m_source.size() && m_source[m_at] != '\n') ++m_at;
            } else if (c == '/' && peek(1) == '*') {
                m_at += 2;
                while (m_at < m_source.size() && !(m_source[m_at] == '*' && peek(1) == '/')) {
                    if (m_source[m_at++] == '\n') lineBreak();
                }
                if (m_at >= m_source.size()) return fail("the comment is not closed with */");
                m_at += 2;
            } else {
                return;
            }
        }
    }

    void number() {
        const usize start = m_at;
        String digits;
        bool ok = true;
        if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X')) {
            m_at += 2;
            while (isDigit(peek()) || isLetter(peek())) {
                if (const char c = m_source[m_at++]; c != '_') digits += c;
            }
            u64 value = 0;
            ok = parseU64(digits.view(), value, 16);
            m_token.number = static_cast<f64>(value);
        } else {
            const auto run = [&] {
                while (isDigit(peek()) || peek() == '_') {
                    if (const char c = m_source[m_at++]; c != '_') digits += c;
                }
            };
            run();
            if (peek() == '.' && isDigit(peek(1))) digits += '.', ++m_at, run();
            if ((peek() == 'e' || peek() == 'E') && (isDigit(peek(1)) || ((peek(1) == '+' || peek(1) == '-') && isDigit(peek(2))))) {
                digits += 'e';
                digits += m_source[++m_at];
                ++m_at;
                run();
            }
            ok = parseF64(digits.view(), m_token.number) && !isLetter(peek());
        }
        if (!ok) return m_at = start, fail("this is no number");
        push(Token::Number);
    }

    void word() {
        const usize start = m_at;
        while (isLetter(peek()) || isDigit(peek())) ++m_at;
        const StringView name = m_source.substr(start, m_at - start);
        m_token.size = static_cast<u32>(name.size());
        for (const Word& w : kWords) {
            if (name == w.text) return push(w.token);
        }
        push(Token::Name);
    }

    void sign() {
        for (const Word& w : kSigns) {
            if (!m_source.substr(m_at).startsWith(w.text)) continue;
            m_at += StringView(w.text).size();
            if (!m_braces.empty()) {
                if (w.token == Token::BraceOpen) ++m_braces.back();
                if (w.token == Token::BraceClose) --m_braces.back();
            }
            return push(w.token);
        }
        const char c = m_source[m_at];
        if (c == '!') return fail("write \"not\" for \"!\"");
        if (c == '&') return fail("write \"and\" for \"&&\"");
        if (c == '|') return fail("write \"or\" for \"||\"");
        if (c == '\'') return fail("texts are in double quotes: \"...\"");
        fail("this sign has no meaning here");
    }

    // From after a quote, or after the } of an expression in the text
    void text() {
        m_token.start = m_out.texts.size();
        for (;;) {
            if (m_at >= m_source.size() || m_source[m_at] == '\n') return fail("the text is not closed with \"");
            const char c = m_source[m_at++];
            if (c == '"' || c == '{') {
                m_token.size = m_out.texts.size() - m_token.start;
                if (c == '"') return push(Token::Text);
                if (m_braces.size() >= 16) return fail("too many texts inside each other");
                m_braces.push(0u);
                return push(Token::TextPart);
            }
            if (c == '}') return --m_at, fail("write \\} for a } in a text");
            if (c != '\\') {
                m_out.texts += c;
                continue;
            }
            const char escaped = peek();
            ++m_at;
            switch (escaped) {
                case 'n': m_out.texts += '\n'; break;
                case 't': m_out.texts += '\t'; break;
                case 'r': m_out.texts += '\r'; break;
                case '"': case '\\': case '{': case '}': m_out.texts += escaped; break;
                case 'u': {
                    const usize open = m_at;
                    const usize close = m_source.find('}', open);
                    u32 code = 0;
                    if (peek() != '{' || close == StringView::kNotFound || close - open > 8 || !parseU32(m_source.substr(open + 1, close - open - 1), code, 16)) {
                        return fail("write a character by its number like this: \\u{1F600}");
                    }
                    char bytes[4];
                    m_out.texts.append(StringView(bytes, encodeUtf8(static_cast<char32_t>(code), bytes)));
                    m_at = close + 1;
                    break;
                }
                default: return --m_at, fail("there is no such character: there are \\n \\t \\r \\\" \\\\ \\{ \\} \\u{...}");
            }
        }
    }

    StringView m_source;
    Tokens& m_out;
    CompileError& m_error;
    TokenInfo m_token;
    usize m_at = 0, m_lineStart = 0;
    u32 m_line = 1;
    bool m_newLine = true;
    bool m_failed = false;
    Array<u32> m_braces; // open ones in each expression inside a text
};

} // namespace

bool tokenize(StringView source, Tokens& out, CompileError& error) {
    if (source.size() > (64u << 20)) return error = {"the script is too long", 1, 1}, false;
    return Lexer(source, out, error).run();
}

} // namespace nt::script
