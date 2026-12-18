#include "InvertedIndex.h"

#include <algorithm>
#include <numeric>
#include <stdexcept>

#include "BinaryIO.h"

namespace fts {

void InvertedIndex::addDocument(DocId docId, const std::vector<Term>& terms) {
    if (docId != documentCount())
        throw std::logic_error("документы должны добавляться в индекс по порядку");

    // Группируем позиции по терминам документа, затем дописываем по одному
    // элементу в конец каждого списка вхождений. Так как номера документов
    // растут, списки остаются отсортированными без дополнительной сортировки.
    std::unordered_map<std::string, std::vector<std::uint32_t>> local;
    for (const Term& term : terms) local[term.text].push_back(term.position);

    for (auto& [text, positions] : local) postings_[text].push_back({docId, std::move(positions)});

    docLengths_.push_back(static_cast<std::uint32_t>(terms.size()));
    totalLength_ += terms.size();
}

const PostingList* InvertedIndex::find(const std::string& term) const {
    const auto it = postings_.find(term);
    return it == postings_.end() ? nullptr : &it->second;
}

std::uint32_t InvertedIndex::documentFrequency(const std::string& term) const {
    const PostingList* list = find(term);
    return list ? static_cast<std::uint32_t>(list->size()) : 0;
}

double InvertedIndex::averageDocumentLength() const {
    return docLengths_.empty() ? 0.0 : static_cast<double>(totalLength_) / docLengths_.size();
}

std::size_t InvertedIndex::postingCount() const {
    std::size_t count = 0;
    for (const auto& entry : postings_) count += entry.second.size();
    return count;
}

DocSet InvertedIndex::allDocuments() const {
    DocSet all(docLengths_.size());
    std::iota(all.begin(), all.end(), DocId{0});
    return all;
}

void InvertedIndex::clear() {
    postings_.clear();
    docLengths_.clear();
    totalLength_ = 0;
}

// Формат: длины документов; затем для каждого термина — строка термина,
// число документов и вхождения. Номера документов и позиции хранятся
// как разности с предыдущим значением (d-gaps) в формате VarInt, что
// заметно сокращает размер файла.
void InvertedIndex::save(std::ostream& out) const {
    binary::writeVarUInt(out, docLengths_.size());
    for (std::uint32_t len : docLengths_) binary::writeVarUInt(out, len);

    std::vector<const std::string*> keys;
    keys.reserve(postings_.size());
    for (const auto& entry : postings_) keys.push_back(&entry.first);
    std::sort(keys.begin(), keys.end(), [](const auto* a, const auto* b) { return *a < *b; });

    binary::writeVarUInt(out, keys.size());
    for (const std::string* key : keys) {
        const PostingList& list = postings_.at(*key);
        binary::writeString(out, *key);
        binary::writeVarUInt(out, list.size());
        DocId prevDoc = 0;
        for (const Posting& p : list) {
            binary::writeVarUInt(out, p.docId - prevDoc);
            prevDoc = p.docId;
            binary::writeVarUInt(out, p.positions.size());
            std::uint32_t prevPos = 0;
            for (std::uint32_t pos : p.positions) {
                binary::writeVarUInt(out, pos - prevPos);
                prevPos = pos;
            }
        }
    }
}

void InvertedIndex::load(std::istream& in) {
    clear();
    const std::uint64_t docs = binary::readVarUInt(in);
    docLengths_.reserve(static_cast<std::size_t>(docs));
    for (std::uint64_t i = 0; i < docs; ++i) {
        docLengths_.push_back(static_cast<std::uint32_t>(binary::readVarUInt(in)));
        totalLength_ += docLengths_.back();
    }

    const std::uint64_t termCount = binary::readVarUInt(in);
    postings_.reserve(static_cast<std::size_t>(termCount));
    for (std::uint64_t t = 0; t < termCount; ++t) {
        std::string term = binary::readString(in);
        const std::uint64_t listSize = binary::readVarUInt(in);
        PostingList list;
        list.reserve(static_cast<std::size_t>(listSize));
        DocId doc = 0;
        for (std::uint64_t i = 0; i < listSize; ++i) {
            doc += static_cast<DocId>(binary::readVarUInt(in));
            if (doc >= docs) throw std::runtime_error("файл индекса повреждён: неверный номер документа");
            Posting posting{doc, {}};
            const std::uint64_t tf = binary::readVarUInt(in);
            posting.positions.reserve(static_cast<std::size_t>(tf));
            std::uint32_t pos = 0;
            for (std::uint64_t k = 0; k < tf; ++k) {
                pos += static_cast<std::uint32_t>(binary::readVarUInt(in));
                posting.positions.push_back(pos);
            }
            list.push_back(std::move(posting));
        }
        postings_.emplace(std::move(term), std::move(list));
    }
}

}  // namespace fts
