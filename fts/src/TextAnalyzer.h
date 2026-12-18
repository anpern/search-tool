// TextAnalyzer.h — конвейер лингвистической обработки текста:
// токенизация → нормализация → удаление стоп-слов → стемминг.
// Один и тот же анализатор применяется и к документам, и к запросам,
// поэтому термины индекса и запроса всегда совпадают по форме.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Stemmer.h"
#include "StopWords.h"
#include "Tokenizer.h"

namespace fts {

// Термин — основа слова, попадающая в индекс, с позицией и местом в тексте.
struct Term {
    std::string text;        // основа слова в UTF-8
    std::uint32_t position;  // позиция слова в документе (стоп-слова тоже считаются)
    std::size_t byteBegin;
    std::size_t byteEnd;
};

class TextAnalyzer {
public:
    TextAnalyzer();
    TextAnalyzer(std::unique_ptr<Stemmer> stemmer, StopWords stopWords);

    // Полный анализ текста.
    std::vector<Term> analyze(const std::string& text) const;

    // Преобразование одного токена в термин; std::nullopt для стоп-слов.
    std::optional<std::string> termOf(const std::u32string& token) const;

    const Tokenizer& tokenizer() const { return tokenizer_; }
    const Stemmer& stemmer() const { return *stemmer_; }

private:
    Tokenizer tokenizer_;
    StopWords stopWords_;
    std::unique_ptr<Stemmer> stemmer_;
    // Кэш «словоформа → термин»: по закону Ципфа небольшое число частых слов
    // составляет большую часть текста, и повторный стемминг не нужен.
    mutable std::unordered_map<std::u32string, std::optional<std::string>> cache_;
    static constexpr std::size_t kCacheLimit = 200000;
};

}  // namespace fts
