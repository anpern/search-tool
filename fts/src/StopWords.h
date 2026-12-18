// StopWords.h — список стоп-слов (служебных слов, не несущих смысла для поиска).
#pragma once

#include <string>
#include <unordered_set>

namespace fts {

class StopWords {
public:
    // Создаёт список со стандартными русскими и английскими стоп-словами.
    static StopWords defaults();

    void add(const std::u32string& word) { words_.insert(word); }
    bool contains(const std::u32string& word) const { return words_.count(word) > 0; }
    std::size_t size() const { return words_.size(); }

private:
    std::unordered_set<std::u32string> words_;
};

}  // namespace fts
