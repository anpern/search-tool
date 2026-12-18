#include "Ranker.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>

namespace fts {

std::vector<SearchResult> Ranker::rank(const InvertedIndex& index, const DocSet& candidates,
                                       const std::vector<std::string>& queryTerms,
                                       std::size_t topK) const {
    // Частота каждого термина в запросе.
    std::map<std::string, std::uint32_t> qtf;
    for (const auto& term : queryTerms) ++qtf[term];

    // Аккумуляторы оценок, выровненные по отсортированному списку кандидатов.
    std::vector<double> acc(candidates.size(), 0.0);
    double queryNorm2 = 0.0;

    for (const auto& [term, count] : qtf) {
        const PostingList* list = index.find(term);
        if (list == nullptr) continue;
        const auto df = static_cast<std::uint32_t>(list->size());
        const double wq = queryWeight(index, df, count);
        queryNorm2 += wq * wq;

        // Одновременный проход по двум отсортированным спискам (слияние).
        std::size_t c = 0;
        for (const Posting& posting : *list) {
            while (c < candidates.size() && candidates[c] < posting.docId) ++c;
            if (c == candidates.size()) break;
            if (candidates[c] == posting.docId)
                acc[c] += wq * documentWeight(index, posting.docId, posting.tf(), df);
        }
    }

    const double queryNorm = std::sqrt(queryNorm2);
    std::vector<SearchResult> results;
    results.reserve(candidates.size());
    for (std::size_t i = 0; i < candidates.size(); ++i)
        results.push_back({candidates[i], finalizeScore(candidates[i], acc[i], queryNorm)});

    // Частичная сортировка: нужны только topK лучших документов.
    const auto better = [](const SearchResult& a, const SearchResult& b) {
        return a.score != b.score ? a.score > b.score : a.docId < b.docId;
    };
    const std::size_t k = std::min(topK, results.size());
    std::partial_sort(results.begin(), results.begin() + static_cast<std::ptrdiff_t>(k),
                      results.end(), better);
    results.resize(k);
    return results;
}

// ---------------------------- TF-IDF ----------------------------

double TfIdfRanker::idf(const InvertedIndex& index, std::uint32_t df) {
    return std::log(static_cast<double>(index.documentCount()) / df);
}

void TfIdfRanker::prepare(const InvertedIndex& index) {
    // |d| = sqrt( Σ_t ((1 + ln tf) · idf_t)² ) — вычисляется один раз для всех документов.
    documentNorms_.assign(index.documentCount(), 0.0);
    for (const auto& [term, list] : index.terms()) {
        const double termIdf = idf(index, static_cast<std::uint32_t>(list.size()));
        for (const Posting& p : list) {
            const double w = (1.0 + std::log(static_cast<double>(p.tf()))) * termIdf;
            documentNorms_[p.docId] += w * w;
        }
    }
    for (double& norm : documentNorms_) norm = std::sqrt(norm);
}

double TfIdfRanker::queryWeight(const InvertedIndex& index, std::uint32_t df,
                                std::uint32_t qtf) const {
    return (1.0 + std::log(static_cast<double>(qtf))) * idf(index, df);
}

double TfIdfRanker::documentWeight(const InvertedIndex& index, DocId /*docId*/, std::uint32_t tf,
                                   std::uint32_t df) const {
    return (1.0 + std::log(static_cast<double>(tf))) * idf(index, df);
}

double TfIdfRanker::finalizeScore(DocId docId, double accumulated, double queryNorm) const {
    const double docNorm = docId < documentNorms_.size() ? documentNorms_[docId] : 0.0;
    if (docNorm == 0.0 || queryNorm == 0.0) return 0.0;
    return accumulated / (docNorm * queryNorm);  // косинус угла между векторами
}

// ----------------------------- BM25 -----------------------------

std::string Bm25Ranker::name() const {
    std::ostringstream out;
    out << "BM25 (k1=" << k1_ << ", b=" << b_ << ")";
    return out.str();
}

double Bm25Ranker::queryWeight(const InvertedIndex& /*index*/, std::uint32_t /*df*/,
                               std::uint32_t qtf) const {
    return static_cast<double>(qtf);
}

double Bm25Ranker::documentWeight(const InvertedIndex& index, DocId docId, std::uint32_t tf,
                                  std::uint32_t df) const {
    const double n = index.documentCount();
    const double idf = std::log(1.0 + (n - df + 0.5) / (df + 0.5));
    const double avgdl = index.averageDocumentLength();
    const double dl = index.documentLength(docId);
    const double norm = k1_ * (1.0 - b_ + b_ * (avgdl > 0 ? dl / avgdl : 1.0));
    return idf * (tf * (k1_ + 1.0)) / (tf + norm);
}

}  // namespace fts
