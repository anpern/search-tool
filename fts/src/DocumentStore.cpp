#include "DocumentStore.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "BinaryIO.h"
#include "PathUtils.h"
#include "Utf8.h"

namespace fts {

namespace fs = std::filesystem;

DocId DocumentStore::add(const std::string& path, const std::string& text) {
    const auto id = static_cast<DocId>(documents_.size());
    documents_.push_back({id, path, extractTitle(text, path)});
    texts_.emplace_back(text);
    return id;
}

const Document& DocumentStore::get(DocId id) const {
    if (id >= documents_.size()) throw std::out_of_range("нет документа с номером " + std::to_string(id));
    return documents_[id];
}

const std::string& DocumentStore::text(DocId id) const {
    const Document& doc = get(id);
    if (!texts_[id]) {
        try {
            texts_[id] = readFile(doc.path);
        } catch (const std::exception&) {
            texts_[id] = std::string();  // файл удалён или недоступен
        }
    }
    return *texts_[id];
}

void DocumentStore::clear() {
    documents_.clear();
    texts_.clear();
}

void DocumentStore::save(std::ostream& out) const {
    binary::writeVarUInt(out, documents_.size());
    for (const Document& doc : documents_) {
        binary::writeString(out, doc.path);
        binary::writeString(out, doc.title);
    }
}

void DocumentStore::load(std::istream& in) {
    clear();
    const std::uint64_t count = binary::readVarUInt(in);
    documents_.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i) {
        Document doc;
        doc.id = static_cast<DocId>(i);
        doc.path = binary::readString(in);
        doc.title = binary::readString(in);
        documents_.push_back(std::move(doc));
    }
    texts_.assign(documents_.size(), std::nullopt);
}

std::vector<std::string> DocumentStore::listFiles(const std::string& directory) {
    const fs::path root = pathFromUtf8(directory);
    if (!fs::is_directory(root)) throw std::runtime_error("каталог не найден: " + directory);

    std::vector<std::string> files;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = pathToUtf8(entry.path().extension());
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (ext == ".txt" || ext == ".md") files.push_back(pathToUtf8(entry.path().lexically_normal()));
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::string DocumentStore::readFile(const std::string& path) {
    std::ifstream in(pathFromUtf8(path), std::ios::binary);
    if (!in) throw std::runtime_error("не удалось открыть файл: " + path);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::string bytes = buffer.str();
    if (bytes.size() >= 3 && bytes.compare(0, 3, "\xEF\xBB\xBF") == 0) bytes.erase(0, 3);
    if (!utf8::isValid(bytes)) bytes = utf8::fromCp1251(bytes);
    return bytes;
}

std::string DocumentStore::extractTitle(const std::string& text, const std::string& path) {
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        const auto first = line.find_first_not_of(" \t\r#");
        if (first == std::string::npos) continue;
        const auto last = line.find_last_not_of(" \t\r");
        std::string title = line.substr(first, last - first + 1);
        if (utf8::length(title) > 70) title = utf8::truncate(title, 67) + "...";
        return title;
    }
    return pathToUtf8(pathFromUtf8(path).stem());
}

}  // namespace fts
