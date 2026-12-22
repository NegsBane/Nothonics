#include "Syntax.h"

namespace nt::script {

namespace {

constexpr u32 kMaxDepth = 250; // of expressions and blocks inside each other: later passes go through the tree the same way

class Parser {
public:
    Parser(StringView source, Tree& tree, Compiled& out, CompileError& error) : m_source(source), m_tree(tree), m_out(out), m_error(error) {}

    bool run() {
        findGlobals();
        FunctionNode* script = newFunction(nullptr, "", 1);
        m_function = script;
        Node* body = node(NodeKind::Block, 1);
        parseStatements(body, Token::End);
        script->body = body;
        return !m_failed;
    }

private:
    // --- Tokens -------------------------------------------------------------------------------------------------------
    const TokenInfo& now() const { return m_tree.tokens.list[m_at]; }
    const TokenInfo& following() const { return m_tree.tokens.list[m_at + 1 < m_tree.tokens.list.size() ? m_at + 1 : m_at]; }
    bool is(Token token) const { return now().token == token; }
    void advance() {
        if (m_at + 1 < m_tree.tokens.list.size()) ++m_at;
    }
    bool take(Token token) {
        if (!is(token)) return false;
        advance();
        return true;
    }
    // Words that mean something only in one place: they stay free for names.
    bool takeWord(StringView word) {
        if (!is(Token::Name) || textOf(now()) != word) return false;
        advance();
        return true;
    }
    bool expect(Token token, const char* message) {
        if (take(token)) return true;
        fail(message);
        return false;
    }
    StringView textOf(const TokenInfo& t) const {
        return t.token == Token::Text || t.token == Token::TextPart ? m_tree.tokens.texts.view().substr(t.start, t.size) : m_source.substr(t.start, t.size);
    }
    // Words are names too, after a dot and as keys.
    bool isWord() const { return is(Token::Name) || (now().token >= Token::And && now().token <= Token::While); }

    void failAt(u32 line, u32 column, String message) {
        if (!m_failed) m_error = {move(message), line, column};
        m_failed = true;
        m_at = m_tree.tokens.list.size() - 1; // so that everything ends
    }
    void fail(String message) { failAt(now().line, now().column, move(message)); }
    void fail(const char* message) { fail(String(message)); }

    // --- Tree ---------------------------------------------------------------------------------------------------------
    Node* node(NodeKind kind, u32 line, Node* a = nullptr, Node* b = nullptr, Node* c = nullptr) {
        if (m_tree.nodes.empty() || m_tree.nodes.back()->used == 128) m_tree.nodes.push(makeUnique<Tree::Nodes>());
        Tree::Nodes& block = *m_tree.nodes.back();
        Node* n = &block.nodes[block.used++];
        n->kind = kind;
        n->line = line;
        n->a = a, n->b = b, n->c = c;
        deepen(n, a);
        deepen(n, b);
        deepen(n, c);
        return n;
    }
    void deepen(Node* n, const Node* child) {
        if (!child || child->depth < n->depth) return;
        n->depth = static_cast<u16>(child->depth + 1);
        if (n->depth > kMaxDepth) fail("too much inside each other: use variables or functions for parts of it");
    }
    void append(Node* n, Node*& last, Node* item) {
        (last ? last->next : n->list) = item;
        last = item;
        ++n->count;
        deepen(n, item);
    }
    FunctionNode* newFunction(FunctionNode* parent, StringView name, u32 line) {
        FunctionNode* f = m_tree.functions.push(makeUnique<FunctionNode>()).get();
        f->parent = parent;
        f->name = name;
        f->line = line;
        return f;
    }
    Variable* declare(StringView name) {
        if (name == "self") fail("\"self\" is the name of what the script belongs to");
        Variable* v = m_tree.variables.push(makeUnique<Variable>()).get();
        v->name = name;
        v->function = m_function;
        m_function->visible.push(v);
        return v;
    }

    // --- Names --------------------------------------------------------------------------------------------------------
    void findGlobals() {
        m_out.globals.push({"self", Compiled::GlobalKind::Self, {}, 0});
        m_globals.insert("self", 0);
        u32 depth = 0;
        const Array<TokenInfo>& list = m_tree.tokens.list;
        for (u32 i = 0; i + 1 < list.size() && !m_failed; ++i) {
            const Token t = list[i].token;
            if (t == Token::BraceOpen || t == Token::ParenOpen || t == Token::BracketOpen) ++depth;
            else if ((t == Token::BraceClose || t == Token::ParenClose || t == Token::BracketClose) && depth) --depth;
            if (depth) continue;
            using Kind = Compiled::GlobalKind;
            u32 at = i + 1;
            Kind kind = Kind::Variable;
            if (t == Token::Prop) kind = Kind::Property;
            else if (t == Token::Fn) kind = Kind::Function;
            else if (t == Token::Import && i + 3 < list.size()) kind = Kind::Import, at = i + 3;
            else if (t != Token::Let) continue;
            if (list[at].token != Token::Name) continue;
            const StringView name = textOf(list[at]);
            if (!m_globals.insert(name, m_out.globals.size()).inserted) {
                failAt(list[at].line, list[at].column, String::format("there are two \"%.*s\"", static_cast<int>(name.size()), name.data()));
            }
            m_out.globals.push({String(name), kind, {}, list[at].line});
        }
        if (m_out.globals.size() > 0xFFFF) fail("too many variables");
    }

    static u32 captureIn(FunctionNode& f, Variable* v) {
        for (u32 i = 0; i < f.captures.size(); ++i) {
            if (f.captures[i] == v) return i;
        }
        f.captures.push(v);
        return f.captures.size() - 1;
    }

    Node* resolve(StringView name, u32 line) {
        for (FunctionNode* f = m_function; f; f = f->parent) {
            for (u32 i = f->visible.size(); i-- > 0;) {
                Variable* v = f->visible[i];
                if (v->name != name) continue;
                Node* n = node(f == m_function ? NodeKind::Local : NodeKind::Captured, line);
                n->variable = v;
                n->text = name;
                if (f != m_function) {
                    v->captured = true;
                    for (FunctionNode* inner = m_function; inner != f; inner = inner->parent) captureIn(*inner, v);
                    n->index = captureIn(*m_function, v);
                    if (m_function->captures.size() > 200) fail("the function uses too many variables from outside");
                }
                return n;
            }
        }
        if (const u32* global = m_globals.find(name)) {
            Node* n = node(NodeKind::Global, line);
            n->index = *global;
            n->text = name;
            return n;
        }
        Node* n = node(NodeKind::Outside, line);
        n->text = name;
        InsertedLink link = m_links.insert(name, m_out.links.size());
        if (link.inserted) m_out.links.push({String(name), line});
        n->index = *link.value;
        return n;
    }

    // --- Expressions --------------------------------------------------------------------------------------------------
    struct Deeper {
        Parser& p;
        explicit Deeper(Parser& parser) : p(parser) {
            if (++p.m_depth > kMaxDepth) p.fail("too much inside each other: use variables or functions for parts of it");
        }
        ~Deeper() { --p.m_depth; }
    };

    Node* expression() {
        const Deeper deeper(*this);
        Node* n = otherwise();
        if (!is(Token::Question)) return n;
        const u32 line = now().line;
        advance();
        Node* yes = expression();
        expect(Token::Colon, "after \"condition ? value\" there must be \": other value\"");
        Node* no = expression();
        return node(NodeKind::Choose, line, n, yes, no);
    }
    Node* otherwise() {
        Node* n = either();
        while (is(Token::QuestionQuestion)) n = pair(NodeKind::Otherwise, n, &Parser::either);
        return n;
    }
    Node* either() {
        Node* n = both();
        while (is(Token::Or)) n = pair(NodeKind::Or, n, &Parser::both);
        return n;
    }
    Node* both() {
        Node* n = negation();
        while (is(Token::And)) n = pair(NodeKind::And, n, &Parser::negation);
        return n;
    }
    Node* negation() {
        if (!is(Token::Not)) return comparison();
        const Deeper deeper(*this);
        const u32 line = now().line;
        advance();
        return node(NodeKind::Not, line, negation());
    }
    Node* comparison() {
        Node* n = range();
        for (bool first = true;; first = false) {
            NodeKind kind;
            switch (now().token) {
                case Token::Equal: kind = NodeKind::Equal; break;
                case Token::NotEqual: kind = NodeKind::NotEqual; break;
                case Token::Less: kind = NodeKind::Less; break;
                case Token::LessEqual: kind = NodeKind::LessEqual; break;
                case Token::Greater: kind = NodeKind::Greater; break;
                case Token::GreaterEqual: kind = NodeKind::GreaterEqual; break;
                default: return n;
            }
            if (!first) return fail("compare two values at a time: a < b and b < c"), n;
            n = pair(kind, n, &Parser::range);
        }
    }
    Node* range() {
        Node* n = sum();
        if (is(Token::DotDot)) n = pair(NodeKind::Range, n, &Parser::sum);
        return n;
    }
    Node* sum() {
        Node* n = product();
        while (is(Token::Plus) || is(Token::Minus)) n = pair(is(Token::Plus) ? NodeKind::Add : NodeKind::Subtract, n, &Parser::product);
        return n;
    }
    Node* product() {
        Node* n = sign();
        for (;;) {
            if (is(Token::Star)) n = pair(NodeKind::Multiply, n, &Parser::sign);
            else if (is(Token::Slash)) n = pair(NodeKind::Divide, n, &Parser::sign);
            else if (is(Token::Percent)) n = pair(NodeKind::Modulo, n, &Parser::sign);
            else return n;
        }
    }
    Node* pair(NodeKind kind, Node* left, Node* (Parser::*next)()) {
        const u32 line = now().line;
        advance();
        Node* right = (this->*next)();
        if (left->kind == NodeKind::Number && right->kind == NodeKind::Number) { // known at once
            const f64 a = left->number, b = right->number;
            f64 result = 0.0;
            switch (kind) {
                case NodeKind::Add: result = a + b; break;
                case NodeKind::Subtract: result = a - b; break;
                case NodeKind::Multiply: result = a * b; break;
                case NodeKind::Divide: result = a / b; break;
                default: return node(kind, line, left, right);
            }
            left->number = result;
            return left;
        }
        return node(kind, line, left, right);
    }
    Node* sign() {
        if (!is(Token::Minus)) return postfix();
        const Deeper deeper(*this);
        const u32 line = now().line;
        advance();
        Node* n = sign();
        if (n->kind == NodeKind::Number) return n->number = -n->number, n;
        return node(NodeKind::Negate, line, n);
    }

    Node* postfix() {
        Node* n = primary();
        for (;;) {
            const u32 line = now().line;
            if (is(Token::Dot) || is(Token::QuestionDot)) {
                const bool optional = is(Token::QuestionDot);
                advance();
                if (!isWord()) return fail("after the dot there must be a name"), n;
                n = node(NodeKind::Member, line, n);
                n->optional = optional;
                n->text = textOf(now());
                advance();
            } else if (is(Token::BracketOpen) && !now().newLine) {
                advance();
                Node* index = expression();
                expect(Token::BracketClose, "the [ is not closed with ]");
                n = node(NodeKind::Item, line, n, index);
            } else if (is(Token::ParenOpen) && !now().newLine) {
                advance();
                n = node(NodeKind::Call, line, n);
                items(n, Token::ParenClose, "the ( is not closed with )");
                if (n->count > 100) fail("too many arguments");
            } else {
                return n;
            }
        }
    }
    void items(Node* n, Token close, const char* message) {
        Node* last = nullptr;
        while (!is(close) && !m_failed) {
            append(n, last, expression());
            if (!take(Token::Comma)) break;
        }
        expect(close, message);
    }

    Node* primary() {
        const TokenInfo t = now();
        switch (t.token) {
            case Token::Null: return advance(), node(NodeKind::Null, t.line);
            case Token::True: return advance(), node(NodeKind::True, t.line);
            case Token::False: return advance(), node(NodeKind::False, t.line);
            case Token::Number: {
                advance();
                Node* n = node(NodeKind::Number, t.line);
                n->number = t.number;
                return n;
            }
            case Token::Text: return advance(), textNode(t);
            case Token::TextPart: return interpolation();
            case Token::Name: return advance(), resolve(textOf(t), t.line);
            case Token::ParenOpen: {
                advance();
                Node* n = expression();
                expect(Token::ParenClose, "the ( is not closed with )");
                return n;
            }
            case Token::BracketOpen: {
                advance();
                Node* n = node(NodeKind::List, t.line);
                items(n, Token::BracketClose, "the [ is not closed with ]");
                return n;
            }
            case Token::BraceOpen: return map();
            case Token::Fn: {
                advance();
                return function("a function", t.line);
            }
            case Token::End: return fail("something is missing at the end"), node(NodeKind::Null, t.line);
            default: return fail("a value is missing here"), node(NodeKind::Null, t.line);
        }
    }
    Node* textNode(const TokenInfo& t) {
        Node* n = node(NodeKind::Text, t.line);
        n->text = textOf(t);
        return n;
    }
    Node* interpolation() {
        const Deeper deeper(*this);
        Node* n = node(NodeKind::Interpolation, now().line);
        Node* last = nullptr;
        for (;;) {
            const TokenInfo t = now();
            if (t.token != Token::Text && t.token != Token::TextPart) return fail("there must be a } after the value"), n;
            advance();
            if (t.size > 0) append(n, last, textNode(t));
            if (t.token == Token::Text) return n;
            Node* value = expression();
            if (take(Token::Colon)) { // {x:2}: with so many decimals
                if (!is(Token::Number)) return fail("after the : there must be the number of decimals"), n;
                Node* call = node(NodeKind::Call, t.line, resolve("text", t.line));
                Node* argument = nullptr;
                append(call, argument, value);
                append(call, argument, primary());
                value = call;
            }
            append(n, last, value);
            if (n->count > 100) return fail("too many values in one text"), n;
        }
    }
    Node* map() {
        Node* n = node(NodeKind::Map, now().line);
        advance();
        Node* last = nullptr;
        while (!is(Token::BraceClose) && !m_failed) {
            Node* key;
            if (take(Token::BracketOpen)) {
                key = expression();
                expect(Token::BracketClose, "the [ is not closed with ]");
            } else if (isWord()) {
                key = node(NodeKind::Text, now().line);
                key->text = textOf(now());
                advance();
            } else if (is(Token::Text) || is(Token::Number)) {
                key = primary();
            } else {
                return fail("here must be a key: {name: value, \"text\": value, [expression]: value}"), n;
            }
            if (!expect(Token::Colon, "after the key there must be a : and its value")) return n;
            append(n, last, key);
            append(n, last, expression());
            if (!take(Token::Comma)) break;
        }
        expect(Token::BraceClose, "the { is not closed with }");
        return n;
    }

    // From the parentheses on
    Node* function(StringView name, u32 line) {
        const Deeper deeper(*this);
        FunctionNode* f = newFunction(m_function, name, line);
        if (m_tree.functions.size() > 0xFFFF) fail("too many functions");
        m_function = f;
        expect(Token::ParenOpen, "here must be the parameters of the function, in parentheses");
        while (!is(Token::ParenClose) && !m_failed) {
            if (!is(Token::Name)) return fail("here must be the name of a parameter"), node(NodeKind::Null, line);
            const StringView parameter = textOf(now());
            for (const Variable* v : f->visible) {
                if (v->name == parameter) fail("two parameters have the same name");
            }
            advance();
            Node* otherwise = take(Token::Assign) ? expression() : nullptr;
            if (!otherwise && !f->parameters.empty() && f->parameters.back().otherwise) fail("parameters with a value come last");
            f->parameters.push({declare(parameter), otherwise});
            if (f->parameters.size() > 60) fail("too many parameters");
            if (!take(Token::Comma)) break;
        }
        expect(Token::ParenClose, "the ( is not closed with )");
        if (take(Token::Arrow)) {
            f->expression = true;
            f->body = expression();
        } else {
            f->body = block();
        }
        m_function = f->parent;
        Node* n = node(NodeKind::Function, line);
        n->function = f;
        deepen(n, f->body);
        return n;
    }

    // --- Statements ---------------------------------------------------------------------------------------------------
    Node* block() {
        const Deeper deeper(*this);
        Node* n = node(NodeKind::Block, now().line);
        if (!expect(Token::BraceOpen, "here must be a {")) return n;
        const u32 visible = m_function->visible.size();
        ++m_blocks;
        parseStatements(n, Token::BraceClose);
        --m_blocks;
        m_function->visible.resize(visible);
        return n;
    }
    void parseStatements(Node* n, Token close) {
        Node* last = nullptr;
        while (!is(close) && !m_failed) {
            if (take(Token::Semicolon)) continue;
            if (is(Token::End)) return fail("a { is not closed with }");
            if (Node* s = statement()) append(n, last, s);
            if (!m_failed && !is(close) && !is(Token::Semicolon) && !is(Token::End) && !now().newLine) fail("here must be the end of the line");
        }
        if (close != Token::End) take(close);
    }
    bool outside() const { return !m_function->parent && m_blocks == 0; } // of all functions and blocks

    Node* statement() {
        const TokenInfo t = now();
        switch (t.token) {
            case Token::Let: return let();
            case Token::Prop: return property();
            case Token::Import: return import(), nullptr;
            case Token::Fn:
                if (following().token == Token::Name) return declareFunction();
                break;
            case Token::If: return condition();
            case Token::While: {
                advance();
                Node* until = expression();
                ++m_function->loops;
                Node* body = block();
                --m_function->loops;
                return node(NodeKind::While, t.line, until, nullptr, body);
            }
            case Token::For: return loop();
            case Token::Return: {
                advance();
                if (!m_function->parent) fail("there is nothing to return from outside of functions");
                Node* value = !now().newLine && !is(Token::BraceClose) && !is(Token::Semicolon) && !is(Token::End) ? expression() : nullptr;
                return node(NodeKind::Return, t.line, value);
            }
            case Token::Break:
            case Token::Continue:
                advance();
                if (!m_function->loops) fail("there is no loop here");
                return node(t.token == Token::Break ? NodeKind::Break : NodeKind::Continue, t.line);
            case Token::BraceOpen: return block();
            default: break;
        }
        Node* n = expression();
        if (m_failed) return n;
        NodeKind operation = NodeKind::Null;
        switch (now().token) {
            case Token::Assign: break;
            case Token::PlusAssign: operation = NodeKind::Add; break;
            case Token::MinusAssign: operation = NodeKind::Subtract; break;
            case Token::StarAssign: operation = NodeKind::Multiply; break;
            case Token::SlashAssign: operation = NodeKind::Divide; break;
            case Token::PercentAssign: operation = NodeKind::Modulo; break;
            default:
                if (n->kind != NodeKind::Call) failAt(t.line, t.column, "this does nothing: it is a value that is not used");
                return node(NodeKind::Do, t.line, n);
        }
        const auto called = [&] { return String(n->text); };
        if (n->kind == NodeKind::Outside) failAt(t.line, t.column, String::format("there is no variable \"%s\": begin with \"let\"", called().cStr()));
        else if (n->kind == NodeKind::Global && m_out.globals[n->index].kind != Compiled::GlobalKind::Variable && m_out.globals[n->index].kind != Compiled::GlobalKind::Property)
            failAt(t.line, t.column, String::format("\"%s\" cannot be changed", called().cStr()));
        else if ((n->kind != NodeKind::Local && n->kind != NodeKind::Captured && n->kind != NodeKind::Global && n->kind != NodeKind::Member && n->kind != NodeKind::Item) || n->optional)
            failAt(t.line, t.column, "only variables, members and items can be changed");
        advance();
        Node* value = expression();
        Node* s = node(operation == NodeKind::Null ? NodeKind::Assign : NodeKind::Change, t.line, n, value);
        s->operation = operation;
        return s;
    }

    Node* let() {
        const u32 line = now().line;
        advance();
        if (!is(Token::Name)) return fail("after \"let\" there must be a name"), nullptr;
        const StringView name = textOf(now());
        advance();
        Node* value = take(Token::Assign) ? expression() : node(NodeKind::Null, line);
        if (outside()) {
            Node* n = node(NodeKind::SetGlobal, line, value);
            n->index = globalOf(name);
            return n;
        }
        Node* n = node(NodeKind::Let, line, value);
        n->variable = declare(name);
        return n;
    }
    u32 globalOf(StringView name) {
        const u32* global = m_globals.find(name);
        if (!global) fail("this must be outside of all brackets");
        return global ? *global : 0;
    }
    Node* property() {
        const u32 line = now().line;
        if (!outside()) return fail("properties are outside of functions and blocks"), nullptr;
        advance();
        if (!is(Token::Name)) return fail("after \"prop\" there must be a name"), nullptr;
        const StringView name = textOf(now());
        advance();
        Node* n = node(NodeKind::Property, line, take(Token::Assign) ? expression() : node(NodeKind::Null, line));
        n->index = globalOf(name);
        return n;
    }
    void import() {
        if (!outside()) return fail("imports are outside of functions and blocks");
        advance();
        const TokenInfo path = now();
        if (!expect(Token::Text, "after \"import\" there must be the path of a script: import \"Shared/Tools.script\" as tools")) return;
        if (!takeWord("as")) return fail("after the path there must be \"as\" and a name");
        if (!is(Token::Name)) return fail("after \"as\" there must be a name");
        m_out.globals[globalOf(textOf(now()))].path = String(textOf(path));
        advance();
    }
    Node* declareFunction() {
        const u32 line = now().line;
        advance();
        const StringView name = textOf(now());
        advance();
        Node* n = node(NodeKind::DeclareFunction, line);
        if (outside()) {
            n->a = node(NodeKind::Global, line);
            n->a->index = globalOf(name);
        } else {
            n->a = node(NodeKind::Local, line);
            n->a->variable = declare(name); // before its body: it can call itself
        }
        n->b = function(name, line);
        deepen(n, n->b);
        return n;
    }
    Node* condition() {
        const Deeper deeper(*this);
        const u32 line = now().line;
        advance();
        Node* n = node(NodeKind::If, line, expression());
        n->b = block();
        deepen(n, n->b);
        if (take(Token::Else)) {
            n->c = is(Token::If) ? condition() : block();
            deepen(n, n->c);
        }
        return n;
    }
    Node* loop() {
        const u32 line = now().line;
        advance();
        StringView names[2];
        u32 count = 0;
        do {
            if (!is(Token::Name)) return fail("here must be a name: for item in list, for key, value in map"), nullptr;
            if (count < 2) names[count] = textOf(now());
            ++count;
            advance();
        } while (take(Token::Comma));
        if (count > 2) return fail("a loop has one or two names"), nullptr;
        if (!expect(Token::In, "after the name there must be \"in\"")) return nullptr;
        Node* over = expression();
        Node* step = takeWord("step") ? expression() : nullptr;
        const bool numbers = over->kind == NodeKind::Range && count == 1;
        if (step && !numbers) return fail("only ranges have steps: for i in 0..10 step 2"), nullptr;
        Node* n = node(numbers ? NodeKind::ForRange : NodeKind::ForEach, line, over, step);
        const u32 visible = m_function->visible.size();
        ++m_blocks; // the names are in here
        if (count == 2) n->key = declare(names[0]);
        n->variable = declare(names[count - 1]);
        ++m_function->loops;
        n->c = block();
        --m_function->loops;
        --m_blocks;
        m_function->visible.resize(visible);
        deepen(n, n->c);
        return n;
    }

    using InsertedLink = HashMap<StringView, u32>::InsertResult;

    StringView m_source;
    Tree& m_tree;
    Compiled& m_out;
    CompileError& m_error;
    HashMap<StringView, u32> m_globals, m_links;
    FunctionNode* m_function = nullptr;
    u32 m_at = 0;
    u32 m_depth = 0;
    u32 m_blocks = 0;
    bool m_failed = false;
};

} // namespace

bool parse(StringView source, Tree& tree, Compiled& out, CompileError& error) { return Parser(source, tree, out, error).run(); }

bool compile(StringView source, StringView name, Compiled& out, CompileError* error) {
    CompileError unused;
    CompileError& problem = error ? *error : unused;
    out = {};
    out.name = name;
    Tree tree;
    return tokenize(source, tree.tokens, problem) && parse(source, tree, out, problem) && generate(tree, out, problem);
}

} // namespace nt::script
