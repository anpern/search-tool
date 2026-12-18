#include "QueryParser.h"

#include "Utf8.h"

namespace fts {

namespace {

enum class Kind { Word, Phrase, LParen, RParen, And, Or, Not, End };

struct Lexeme {
    Kind kind;
    std::string text;
    std::size_t column;  // номер символа в запросе (с 1) для сообщений об ошибках
};

bool isSpace(char32_t c) { return c == U' ' || c == U'\t' || c == U'\r' || c == U'\n' || c == 0xA0; }
bool isQuote(char32_t c) { return c == U'"' || c == U'«' || c == U'»' || c == U'“' || c == U'”' || c == U'„'; }
bool isDelimiter(char32_t c) { return isSpace(c) || isQuote(c) || c == U'(' || c == U')'; }

std::string at(std::size_t column) { return "позиция " + std::to_string(column) + ": "; }

// Лексический анализ: разбиение строки запроса на лексемы.
std::vector<Lexeme> lex(const std::string& query) {
    const std::u32string s = utf8::decode(query);
    std::vector<Lexeme> out;
    std::size_t i = 0;
    while (i < s.size()) {
        const char32_t c = s[i];
        const std::size_t column = i + 1;
        if (isSpace(c)) {
            ++i;
        } else if (c == U'(') {
            out.push_back({Kind::LParen, "(", column});
            ++i;
        } else if (c == U')') {
            out.push_back({Kind::RParen, ")", column});
            ++i;
        } else if (isQuote(c)) {
            std::size_t j = i + 1;
            while (j < s.size() && !isQuote(s[j])) ++j;
            if (j >= s.size()) throw QueryError(at(column) + "не закрыта кавычка");
            out.push_back({Kind::Phrase, utf8::encode(s.substr(i + 1, j - i - 1)), column});
            i = j + 1;
        } else if (c == U'&' || c == U'|') {
            out.push_back({c == U'&' ? Kind::And : Kind::Or, std::string(1, static_cast<char>(c)), column});
            ++i;
            if (i < s.size() && s[i] == c) ++i;  // «&&» и «||»
        } else if (c == U'-' || c == U'!') {
            out.push_back({Kind::Not, "-", column});
            ++i;
        } else if (c == U'+') {
            ++i;  // «+слово» — обязательное слово; совпадает с поведением по умолчанию
        } else {
            std::size_t j = i;
            while (j < s.size() && !isDelimiter(s[j])) ++j;
            const std::string word = utf8::encode(s.substr(i, j - i));
            Kind kind = Kind::Word;
            if (word == "AND" || word == "И") kind = Kind::And;
            else if (word == "OR" || word == "ИЛИ") kind = Kind::Or;
            else if (word == "NOT" || word == "НЕ") kind = Kind::Not;
            out.push_back({kind, word, column});
            i = j;
        }
    }
    out.push_back({Kind::End, "", s.size() + 1});
    return out;
}

// Синтаксический анализ методом рекурсивного спуска.
class Parser {
public:
    Parser(std::vector<Lexeme> lexemes, const TextAnalyzer& analyzer)
        : lexemes_(std::move(lexemes)), analyzer_(analyzer) {}

    QueryNodePtr parseQuery() {
        if (peek().kind == Kind::End) throw QueryError("пустой запрос");
        QueryNodePtr root = parseOr();
        if (peek().kind == Kind::RParen) throw QueryError(at(peek().column) + "лишняя закрывающая скобка");
        if (peek().kind != Kind::End) throw QueryError(at(peek().column) + "неожиданная лексема «" + peek().text + "»");
        if (!root) throw QueryError("запрос состоит только из стоп-слов");
        return root;
    }

private:
    std::vector<Lexeme> lexemes_;
    const TextAnalyzer& analyzer_;
    std::size_t pos_ = 0;

    const Lexeme& peek() const { return lexemes_[pos_]; }
    const Lexeme& advance() { return lexemes_[pos_++]; }

    bool startsOperand() const {
        const Kind k = peek().kind;
        return k == Kind::Word || k == Kind::Phrase || k == Kind::LParen || k == Kind::Not;
    }

    void requireOperand(const std::string& op) const {
        if (!startsOperand()) throw QueryError(at(peek().column) + "после " + op + " ожидается слово, фраза или скобка");
    }

    template <typename NodeType>
    static QueryNodePtr combine(std::vector<QueryNodePtr> children) {
        std::vector<QueryNodePtr> kept;
        for (auto& child : children)
            if (child) kept.push_back(std::move(child));  // стоп-слова дают пустые узлы
        if (kept.empty()) return nullptr;
        if (kept.size() == 1) return std::move(kept[0]);
        return std::make_unique<NodeType>(std::move(kept));
    }

    QueryNodePtr parseOr() {
        std::vector<QueryNodePtr> children;
        children.push_back(parseAnd());
        while (peek().kind == Kind::Or) {
            advance();
            requireOperand("OR");
            children.push_back(parseAnd());
        }
        return combine<OrNode>(std::move(children));
    }

    QueryNodePtr parseAnd() {
        std::vector<QueryNodePtr> children;
        children.push_back(parseUnary());
        while (true) {
            if (peek().kind == Kind::And) {
                advance();
                requireOperand("AND");
            } else if (!startsOperand()) {
                break;
            }
            children.push_back(parseUnary());
        }
        return combine<AndNode>(std::move(children));
    }

    QueryNodePtr parseUnary() {
        if (peek().kind == Kind::Not) {
            advance();
            requireOperand("NOT");
            QueryNodePtr child = parseUnary();
            return child ? std::make_unique<NotNode>(std::move(child)) : nullptr;
        }
        return parsePrimary();
    }

    QueryNodePtr parsePrimary() {
        const Lexeme& lexeme = advance();
        switch (lexeme.kind) {
            case Kind::Word:
            case Kind::Phrase:
                return makeTextNode(lexeme.text);
            case Kind::LParen: {
                if (peek().kind == Kind::RParen) throw QueryError(at(peek().column) + "пустые скобки");
                QueryNodePtr inner = parseOr();
                if (peek().kind != Kind::RParen) throw QueryError(at(lexeme.column) + "не закрыта скобка");
                advance();
                return inner;
            }
            case Kind::RParen:
                throw QueryError(at(lexeme.column) + "лишняя закрывающая скобка");
            case Kind::End:
                throw QueryError("неожиданный конец запроса");
            default:
                throw QueryError(at(lexeme.column) + "оператор «" + lexeme.text + "» без левого операнда");
        }
    }

    // Слово или фраза проходит тот же анализ, что и документы.
    // Одно значимое слово → TermNode, несколько (фраза, «Wi-Fi») → PhraseNode.
    QueryNodePtr makeTextNode(const std::string& text) const {
        const std::vector<Term> terms = analyzer_.analyze(text);
        if (terms.empty()) return nullptr;
        if (terms.size() == 1) return std::make_unique<TermNode>(terms[0].text);
        std::vector<PhraseNode::Item> items;
        for (const Term& t : terms) items.push_back({t.text, t.position - terms[0].position});
        return std::make_unique<PhraseNode>(std::move(items));
    }
};

}  // namespace

QueryNodePtr QueryParser::parse(const std::string& query) const {
    return Parser(lex(query), analyzer_).parseQuery();
}

}  // namespace fts
