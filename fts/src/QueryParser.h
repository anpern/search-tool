// QueryParser.h — синтаксический анализатор языка запросов.
//
// Грамматика (метод рекурсивного спуска):
//   query   := orExpr
//   orExpr  := andExpr { OR andExpr }
//   andExpr := unary { [AND] unary }        — пробел между словами означает AND
//   unary   := NOT unary | primary
//   primary := слово | "фраза" | ( orExpr )
// Операторы: AND, И, &&;  OR, ИЛИ, ||;  NOT, НЕ, -, !
#pragma once

#include <stdexcept>
#include <string>

#include "Query.h"
#include "TextAnalyzer.h"

namespace fts {

class QueryError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class QueryParser {
public:
    explicit QueryParser(const TextAnalyzer& analyzer) : analyzer_(analyzer) {}

    // Возвращает корень дерева запроса; при ошибке бросает QueryError.
    QueryNodePtr parse(const std::string& query) const;

private:
    const TextAnalyzer& analyzer_;
};

}  // namespace fts
