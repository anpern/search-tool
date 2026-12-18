// Query.h — дерево разбора поискового запроса (паттерны «Компоновщик» и
// «Интерпретатор»). Каждый узел умеет вычислить множество документов,
// удовлетворяющих своей части запроса, по обратному индексу.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "DocSet.h"
#include "InvertedIndex.h"

namespace fts {

class QueryNode {
public:
    virtual ~QueryNode() = default;

    // Множество документов, удовлетворяющих узлу.
    virtual DocSet evaluate(const InvertedIndex& index) const = 0;
    // Термины, по которым ранжируются результаты (из ветвей без отрицания).
    virtual void collectTerms(std::vector<std::string>& out) const = 0;
    virtual std::string toString() const = 0;
    // Для узла NOT возвращает отрицаемое подвыражение, для остальных — nullptr.
    virtual const QueryNode* negated() const { return nullptr; }
};

using QueryNodePtr = std::unique_ptr<QueryNode>;

class TermNode final : public QueryNode {
public:
    explicit TermNode(std::string term) : term_(std::move(term)) {}
    DocSet evaluate(const InvertedIndex& index) const override;
    void collectTerms(std::vector<std::string>& out) const override { out.push_back(term_); }
    std::string toString() const override { return term_; }

private:
    std::string term_;
};

// Фраза: термины должны идти подряд с заданными относительными смещениями
// (смещения учитывают пропущенные стоп-слова: «война и мир»).
class PhraseNode final : public QueryNode {
public:
    struct Item {
        std::string term;
        std::uint32_t offset;
    };
    explicit PhraseNode(std::vector<Item> items) : items_(std::move(items)) {}
    DocSet evaluate(const InvertedIndex& index) const override;
    void collectTerms(std::vector<std::string>& out) const override;
    std::string toString() const override;

private:
    bool matchesAt(const std::vector<const Posting*>& postings) const;
    std::vector<Item> items_;
};

class AndNode final : public QueryNode {
public:
    explicit AndNode(std::vector<QueryNodePtr> children) : children_(std::move(children)) {}
    DocSet evaluate(const InvertedIndex& index) const override;
    void collectTerms(std::vector<std::string>& out) const override;
    std::string toString() const override;

private:
    std::vector<QueryNodePtr> children_;
};

class OrNode final : public QueryNode {
public:
    explicit OrNode(std::vector<QueryNodePtr> children) : children_(std::move(children)) {}
    DocSet evaluate(const InvertedIndex& index) const override;
    void collectTerms(std::vector<std::string>& out) const override;
    std::string toString() const override;

private:
    std::vector<QueryNodePtr> children_;
};

class NotNode final : public QueryNode {
public:
    explicit NotNode(QueryNodePtr child) : child_(std::move(child)) {}
    DocSet evaluate(const InvertedIndex& index) const override;
    void collectTerms(std::vector<std::string>&) const override {}
    std::string toString() const override { return "NOT " + child_->toString(); }
    const QueryNode* negated() const override { return child_.get(); }

private:
    QueryNodePtr child_;
};

}  // namespace fts
