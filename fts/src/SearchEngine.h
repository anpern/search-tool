// SearchEngine.h - фасад поисковой системы. Объединяет хранилище документов,
// анализатор текста, обратный индекс, разбор запросов и ранжирование
// и предоставляет простой интерфейс: проиндексировать, найти, сохранить.
#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "DocumentStore.h"
#include "InvertedIndex.h"
#include "QueryParser.h"
#include "Ranker.h"
#include "TextAnalyzer.h"

namespace fts {

struct SearchResponse {
    std::string parsedQuery;              // запрос после разбора (в виде основ слов)
    std::vector<std::string> queryTerms;  // термины для ранжирования и подсветки
    std::size_t totalMatches = 0;         // всего найдено документов
    std::vector<SearchResult> results;    // лучшие topK документов
    double elapsedMs = 0.0;
};

struct IndexStats {
    std::size_t documents = 0;
    std::size_t terms = 0;
    std::size_t postings = 0;
    std::uint64_t tokens = 0;
    double averageLength = 0.0;
    double buildMs = 0.0;
};

class SearchEngine {
public:
    SearchEngine();
    // Парсер хранит ссылку на анализатор, поэтому объект не копируется и не перемещается.
    SearchEngine(const SearchEngine&) = delete;
    SearchEngine& operator=(const SearchEngine&) = delete;

    // Индексирует все файлы .txt и .md каталога; прежний индекс удаляется.
    std::size_t indexDirectory(const std::string& directory);
    // Добавляет один документ (используется в тестах и для расширения коллекции).
    DocId addDocument(const std::string& name, const std::string& text);

    SearchResponse search(const std::string& query, std::size_t topK);

    std::string snippet(DocId docId, const std::vector<std::string>& queryTerms,
                        const std::string& markBegin, const std::string& markEnd) const;

    void setRanker(std::unique_ptr<Ranker> ranker);
    const Ranker& ranker() const { return *ranker_; }

    const DocumentStore& documents() const { return documents_; }
    const InvertedIndex& index() const { return index_; }
    const TextAnalyzer& analyzer() const { return analyzer_; }
    IndexStats stats() const;

    void save(const std::string& file) const;
    void load(const std::string& file);

private:
    void clear();
    void ensureRankerPrepared();

    TextAnalyzer analyzer_;
    DocumentStore documents_;
    InvertedIndex index_;
    QueryParser parser_;
    std::unique_ptr<Ranker> ranker_;
    bool rankerPrepared_ = false;
    double buildMs_ = 0.0;
};

}  // namespace fts
