#include "SnippetBuilder.h"

#include <algorithm>
#include <vector>

namespace fts {

namespace {
// Копирует текст между словами, заменяя пробельные символы одним пробелом,
// а границу абзацев (пустую строку) — знаком « / ».
void appendGap(std::string& out, const std::string& text, std::size_t from, std::size_t to) {
    std::size_t i = from;
    while (i < to) {
        const char c = text[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            int newlines = 0;
            while (i < to && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n')) {
                if (text[i] == '\n') ++newlines;
                ++i;
            }
            if (!out.empty()) out += newlines >= 2 ? " / " : " ";
        } else {
            out += c;
            ++i;
        }
    }
}
}  // namespace

std::string SnippetBuilder::build(const std::string& text,
                                  const std::unordered_set<std::string>& queryTerms,
                                  const std::string& markBegin, const std::string& markEnd) const {
    const std::vector<Token> tokens = analyzer_.tokenizer().tokenize(text);
    if (tokens.empty()) return {};

    // Отмечаем токены, термины которых входят в запрос.
    std::vector<bool> hit(tokens.size(), false);
    std::vector<std::size_t> hits;
    std::vector<std::string> hitTerms(tokens.size());
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto term = analyzer_.termOf(tokens[i].text);
        if (term && queryTerms.count(*term)) {
            hit[i] = true;
            hits.push_back(i);
            hitTerms[i] = *term;
        }
    }

    // Окно [first, first + window_) с максимальным числом разных слов запроса.
    std::size_t first = 0;
    std::size_t bestDistinct = 0;
    std::size_t bestTotal = 0;
    for (std::size_t a = 0; a < hits.size(); ++a) {
        std::unordered_set<std::string> distinct;
        std::size_t total = 0;
        for (std::size_t b = a; b < hits.size() && hits[b] < hits[a] + window_; ++b) {
            distinct.insert(hitTerms[hits[b]]);
            ++total;
        }
        if (distinct.size() > bestDistinct || (distinct.size() == bestDistinct && total > bestTotal)) {
            bestDistinct = distinct.size();
            bestTotal = total;
            first = hits[a] >= 4 ? hits[a] - 4 : 0;  // немного контекста перед совпадением
        }
    }
    const std::size_t last = std::min(tokens.size(), first + window_);

    std::string out;
    if (first > 0) out += "… ";
    std::size_t cursor = tokens[first].byteBegin;
    for (std::size_t i = first; i < last; ++i) {
        appendGap(out, text, cursor, tokens[i].byteBegin);
        if (hit[i]) out += markBegin;
        out.append(text, tokens[i].byteBegin, tokens[i].byteEnd - tokens[i].byteBegin);
        if (hit[i]) out += markEnd;
        cursor = tokens[i].byteEnd;
    }
    if (last < tokens.size()) out += " …";
    return out;
}

}  // namespace fts
