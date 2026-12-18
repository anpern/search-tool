// Ranker.h - модели ранжирования (паттерны «Стратегия» и «Шаблонный метод»).
//
// Базовый класс Ranker реализует общий алгоритм накопления оценок
// «термин за термином» (term-at-a-time) в методе rank(). Конкретная модель
// определяет только веса термина в запросе и документе и итоговую
// нормализацию: TfIdfRanker - векторная модель с косинусной мерой,
// Bm25Ranker - вероятностная модель Okapi BM25.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "DocSet.h"
#include "InvertedIndex.h"

namespace fts {

struct SearchResult {
    DocId docId;
    double score;
};

class Ranker {
public:
    virtual ~Ranker() = default;

    virtual std::string name() const = 0;
    // Предварительные вычисления по индексу (вызывается после индексации).
    virtual void prepare(const InvertedIndex& /*index*/) {}

    // Шаблонный метод: оценивает документы-кандидаты по терминам запроса
    // и возвращает topK лучших, упорядоченных по убыванию оценки.
    std::vector<SearchResult> rank(const InvertedIndex& index, const DocSet& candidates,
                                   const std::vector<std::string>& queryTerms,
                                   std::size_t topK) const;

protected:
    // Вес термина в запросе (qtf - сколько раз термин встретился в запросе).
    virtual double queryWeight(const InvertedIndex& index, std::uint32_t df,
                               std::uint32_t qtf) const = 0;
    // Вклад термина в оценку документа.
    virtual double documentWeight(const InvertedIndex& index, DocId docId, std::uint32_t tf,
                                  std::uint32_t df) const = 0;
    // Итоговая нормализация накопленной суммы.
    virtual double finalizeScore(DocId /*docId*/, double accumulated, double /*queryNorm*/) const {
        return accumulated;
    }
};

class TfIdfRanker final : public Ranker {
public:
    std::string name() const override { return "TF-IDF (косинусная мера)"; }
    void prepare(const InvertedIndex& index) override;

protected:
    double queryWeight(const InvertedIndex& index, std::uint32_t df, std::uint32_t qtf) const override;
    double documentWeight(const InvertedIndex& index, DocId docId, std::uint32_t tf,
                          std::uint32_t df) const override;
    double finalizeScore(DocId docId, double accumulated, double queryNorm) const override;

private:
    static double idf(const InvertedIndex& index, std::uint32_t df);
    std::vector<double> documentNorms_;  // длины векторов документов
};

class Bm25Ranker final : public Ranker {
public:
    explicit Bm25Ranker(double k1 = 1.2, double b = 0.75) : k1_(k1), b_(b) {}
    std::string name() const override;

protected:
    double queryWeight(const InvertedIndex& index, std::uint32_t df, std::uint32_t qtf) const override;
    double documentWeight(const InvertedIndex& index, DocId docId, std::uint32_t tf,
                          std::uint32_t df) const override;

private:
    double k1_;
    double b_;
};

}  // namespace fts
