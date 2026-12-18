// InvertedIndex.h — обратный (инвертированный) позиционный индекс.
// Для каждого термина хранится список вхождений (posting list):
// номера документов по возрастанию и позиции термина в каждом из них.
#pragma once

#include <cstddef>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "DocSet.h"
#include "TextAnalyzer.h"

namespace fts {

struct Posting {
    DocId docId;
    std::vector<std::uint32_t> positions;  // по возрастанию
    std::uint32_t tf() const { return static_cast<std::uint32_t>(positions.size()); }
};

using PostingList = std::vector<Posting>;

class InvertedIndex {
public:
    // Документы добавляются строго по порядку: docId == documentCount().
    void addDocument(DocId docId, const std::vector<Term>& terms);

    // Список вхождений термина или nullptr, если термин не встречается.
    const PostingList* find(const std::string& term) const;

    std::uint32_t documentFrequency(const std::string& term) const;
    std::uint32_t documentCount() const { return static_cast<std::uint32_t>(docLengths_.size()); }
    std::uint32_t documentLength(DocId docId) const { return docLengths_.at(docId); }
    double averageDocumentLength() const;

    std::size_t termCount() const { return postings_.size(); }
    std::size_t postingCount() const;
    std::uint64_t totalTermCount() const { return totalLength_; }

    const std::unordered_map<std::string, PostingList>& terms() const { return postings_; }
    DocSet allDocuments() const;

    void clear();
    void save(std::ostream& out) const;
    void load(std::istream& in);

private:
    std::unordered_map<std::string, PostingList> postings_;
    std::vector<std::uint32_t> docLengths_;  // длина документа в терминах
    std::uint64_t totalLength_ = 0;
};

}  // namespace fts
