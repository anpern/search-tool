#include "Query.h"

#include <algorithm>

namespace fts {

namespace {
std::string join(const std::vector<QueryNodePtr>& nodes, const std::string& op) {
    std::string result = "(";
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (i > 0) result += " " + op + " ";
        result += nodes[i]->toString();
    }
    return result + ")";
}
}  // namespace

// ------------------------------ TERM ------------------------------

DocSet TermNode::evaluate(const InvertedIndex& index) const {
    DocSet docs;
    if (const PostingList* list = index.find(term_)) {
        docs.reserve(list->size());
        for (const Posting& p : *list) docs.push_back(p.docId);
    }
    return docs;
}

// ----------------------------- PHRASE -----------------------------

DocSet PhraseNode::evaluate(const InvertedIndex& index) const {
    std::vector<const PostingList*> lists;
    for (const Item& item : items_) {
        const PostingList* list = index.find(item.term);
        if (list == nullptr) return {};  // одного из слов нет в коллекции
        lists.push_back(list);
    }

    // Одновременный проход по всем спискам: ищем документы, содержащие все
    // термины, и для каждого такого документа проверяем позиции.
    DocSet result;
    std::vector<std::size_t> cursor(lists.size(), 0);
    while (true) {
        DocId maxDoc = 0;
        for (std::size_t i = 0; i < lists.size(); ++i) {
            if (cursor[i] >= lists[i]->size()) return result;
            maxDoc = std::max(maxDoc, (*lists[i])[cursor[i]].docId);
        }
        bool aligned = true;
        for (std::size_t i = 0; i < lists.size(); ++i) {
            while (cursor[i] < lists[i]->size() && (*lists[i])[cursor[i]].docId < maxDoc) ++cursor[i];
            if (cursor[i] >= lists[i]->size()) return result;
            if ((*lists[i])[cursor[i]].docId != maxDoc) aligned = false;
        }
        if (!aligned) continue;

        std::vector<const Posting*> postings;
        for (std::size_t i = 0; i < lists.size(); ++i) postings.push_back(&(*lists[i])[cursor[i]]);
        if (matchesAt(postings)) result.push_back(maxDoc);
        for (std::size_t& c : cursor) ++c;
    }
}

bool PhraseNode::matchesAt(const std::vector<const Posting*>& postings) const {
    // Для каждой позиции первого термина проверяем, что i-й термин стоит
    // на позиции p + (offset_i − offset_0). Поиск позиции — двоичный.
    for (std::uint32_t start : postings[0]->positions) {
        bool all = true;
        for (std::size_t i = 1; i < items_.size() && all; ++i) {
            const std::uint32_t expected = start + (items_[i].offset - items_[0].offset);
            const auto& pos = postings[i]->positions;
            all = std::binary_search(pos.begin(), pos.end(), expected);
        }
        if (all) return true;
    }
    return false;
}

void PhraseNode::collectTerms(std::vector<std::string>& out) const {
    for (const Item& item : items_) out.push_back(item.term);
}

std::string PhraseNode::toString() const {
    std::string result = "\"";
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (i > 0) result += ' ';
        result += items_[i].term;
    }
    return result + "\"";
}

// ------------------------------- AND ------------------------------

DocSet AndNode::evaluate(const InvertedIndex& index) const {
    std::vector<DocSet> positive;
    std::vector<DocSet> negative;
    for (const auto& child : children_) {
        if (const QueryNode* inner = child->negated()) negative.push_back(inner->evaluate(index));
        else positive.push_back(child->evaluate(index));
    }

    DocSet result;
    if (positive.empty()) {
        result = index.allDocuments();  // запрос вида «NOT a NOT b»
    } else {
        // Пересечение начинаем с самых коротких списков — промежуточные
        // результаты остаются минимальными.
        std::sort(positive.begin(), positive.end(),
                  [](const DocSet& a, const DocSet& b) { return a.size() < b.size(); });
        result = std::move(positive[0]);
        for (std::size_t i = 1; i < positive.size() && !result.empty(); ++i)
            result = intersect(result, positive[i]);
    }
    for (const DocSet& excluded : negative) result = subtract(result, excluded);
    return result;
}

void AndNode::collectTerms(std::vector<std::string>& out) const {
    for (const auto& child : children_) child->collectTerms(out);
}

std::string AndNode::toString() const { return join(children_, "AND"); }

// ------------------------------- OR -------------------------------

DocSet OrNode::evaluate(const InvertedIndex& index) const {
    DocSet result;
    for (const auto& child : children_) result = unite(result, child->evaluate(index));
    return result;
}

void OrNode::collectTerms(std::vector<std::string>& out) const {
    for (const auto& child : children_) child->collectTerms(out);
}

std::string OrNode::toString() const { return join(children_, "OR"); }

// ------------------------------- NOT ------------------------------

DocSet NotNode::evaluate(const InvertedIndex& index) const {
    return subtract(index.allDocuments(), child_->evaluate(index));
}

}  // namespace fts
