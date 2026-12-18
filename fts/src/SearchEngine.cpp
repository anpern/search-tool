#include "SearchEngine.h"

#include <chrono>
#include <fstream>
#include <stdexcept>
#include <unordered_set>

#include "BinaryIO.h"
#include "PathUtils.h"
#include "SnippetBuilder.h"

namespace fts {

namespace {
const char kMagic[] = "FTSIDX";
constexpr std::uint8_t kFormatVersion = 1;

double millisecondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}
}  // namespace

SearchEngine::SearchEngine() : parser_(analyzer_), ranker_(std::make_unique<Bm25Ranker>()) {}

void SearchEngine::clear() {
    documents_.clear();
    index_.clear();
    rankerPrepared_ = false;
    buildMs_ = 0.0;
}

std::size_t SearchEngine::indexDirectory(const std::string& directory) {
    const auto files = DocumentStore::listFiles(directory);  // бросает исключение, если каталога нет
    const auto start = std::chrono::steady_clock::now();
    clear();
    for (const std::string& file : files) addDocument(file, DocumentStore::readFile(file));
    ensureRankerPrepared();
    buildMs_ = millisecondsSince(start);
    return documents_.size();
}

DocId SearchEngine::addDocument(const std::string& name, const std::string& text) {
    const DocId id = documents_.add(name, text);
    index_.addDocument(id, analyzer_.analyze(text));
    rankerPrepared_ = false;
    return id;
}

void SearchEngine::ensureRankerPrepared() {
    if (!rankerPrepared_) {
        ranker_->prepare(index_);
        rankerPrepared_ = true;
    }
}

SearchResponse SearchEngine::search(const std::string& query, std::size_t topK) {
    const auto start = std::chrono::steady_clock::now();
    ensureRankerPrepared();

    SearchResponse response;
    const QueryNodePtr root = parser_.parse(query);  // QueryError при синтаксической ошибке
    response.parsedQuery = root->toString();
    root->collectTerms(response.queryTerms);

    const DocSet candidates = root->evaluate(index_);
    response.totalMatches = candidates.size();
    response.results = ranker_->rank(index_, candidates, response.queryTerms, topK);
    response.elapsedMs = millisecondsSince(start);
    return response;
}

std::string SearchEngine::snippet(DocId docId, const std::vector<std::string>& queryTerms,
                                  const std::string& markBegin, const std::string& markEnd) const {
    const std::unordered_set<std::string> terms(queryTerms.begin(), queryTerms.end());
    return SnippetBuilder(analyzer_).build(documents_.text(docId), terms, markBegin, markEnd);
}

void SearchEngine::setRanker(std::unique_ptr<Ranker> ranker) {
    if (!ranker) throw std::invalid_argument("ranker == nullptr");
    ranker_ = std::move(ranker);
    rankerPrepared_ = false;
    ensureRankerPrepared();
}

IndexStats SearchEngine::stats() const {
    IndexStats s;
    s.documents = documents_.size();
    s.terms = index_.termCount();
    s.postings = index_.postingCount();
    s.tokens = index_.totalTermCount();
    s.averageLength = index_.averageDocumentLength();
    s.buildMs = buildMs_;
    return s;
}

void SearchEngine::save(const std::string& file) const {
    std::ofstream out(pathFromUtf8(file), std::ios::binary);
    if (!out) throw std::runtime_error("не удалось создать файл: " + file);
    out.write(kMagic, sizeof(kMagic) - 1);
    out.put(static_cast<char>(kFormatVersion));
    documents_.save(out);
    index_.save(out);
    if (!out) throw std::runtime_error("ошибка записи файла: " + file);
}

void SearchEngine::load(const std::string& file) {
    std::ifstream in(pathFromUtf8(file), std::ios::binary);
    if (!in) throw std::runtime_error("не удалось открыть файл: " + file);
    std::string magic(sizeof(kMagic) - 1, '\0');
    in.read(&magic[0], static_cast<std::streamsize>(magic.size()));
    if (magic != kMagic) throw std::runtime_error("файл не является индексом этой программы: " + file);
    if (in.get() != kFormatVersion) throw std::runtime_error("неподдерживаемая версия формата индекса");

    const auto start = std::chrono::steady_clock::now();
    clear();
    try {
        documents_.load(in);
        index_.load(in);
        if (index_.documentCount() != documents_.size())
            throw std::runtime_error("файл индекса повреждён: не совпадает число документов");
    } catch (...) {
        clear();  // не оставляем индекс в частично загруженном состоянии
        throw;
    }
    ensureRankerPrepared();
    buildMs_ = millisecondsSince(start);
}

}  // namespace fts
