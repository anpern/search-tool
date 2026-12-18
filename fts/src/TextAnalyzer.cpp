#include "TextAnalyzer.h"

#include "Utf8.h"

namespace fts {

TextAnalyzer::TextAnalyzer()
    : TextAnalyzer(std::make_unique<MultiLanguageStemmer>(), StopWords::defaults()) {}

TextAnalyzer::TextAnalyzer(std::unique_ptr<Stemmer> stemmer, StopWords stopWords)
    : stopWords_(std::move(stopWords)), stemmer_(std::move(stemmer)) {}

std::optional<std::string> TextAnalyzer::termOf(const std::u32string& token) const {
    const auto cached = cache_.find(token);
    if (cached != cache_.end()) return cached->second;

    std::optional<std::string> term;
    if (!stopWords_.contains(token)) term = utf8::encode(stemmer_->stem(token));
    if (cache_.size() >= kCacheLimit) cache_.clear();  // ограничение расхода памяти
    cache_.emplace(token, term);
    return term;
}

std::vector<Term> TextAnalyzer::analyze(const std::string& text) const {
    std::vector<Term> terms;
    for (const Token& token : tokenizer_.tokenize(text)) {
        auto term = termOf(token.text);
        if (!term) continue;
        terms.push_back({std::move(*term), token.position, token.byteBegin, token.byteEnd});
    }
    return terms;
}

}  // namespace fts
