// SnippetBuilder.h — построение фрагмента (сниппета) документа для выдачи:
// выбирается окно текста, содержащее больше всего разных слов запроса,
// найденные слова выделяются маркерами.
#pragma once

#include <cstddef>
#include <string>
#include <unordered_set>

#include "TextAnalyzer.h"

namespace fts {

class SnippetBuilder {
public:
    explicit SnippetBuilder(const TextAnalyzer& analyzer, std::size_t windowWords = 24)
        : analyzer_(analyzer), window_(windowWords) {}

    std::string build(const std::string& text, const std::unordered_set<std::string>& queryTerms,
                      const std::string& markBegin, const std::string& markEnd) const;

private:
    const TextAnalyzer& analyzer_;
    std::size_t window_;
};

}  // namespace fts
