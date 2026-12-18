// DocumentStore.h — хранилище документов коллекции (метаданные и тексты).
#pragma once

#include <cstddef>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "DocSet.h"

namespace fts {

struct Document {
    DocId id;
    std::string path;   // путь к файлу (UTF-8, разделитель «/»)
    std::string title;  // первая непустая строка файла
};

class DocumentStore {
public:
    DocId add(const std::string& path, const std::string& text);
    const Document& get(DocId id) const;
    std::size_t size() const { return documents_.size(); }
    const std::vector<Document>& all() const { return documents_; }

    // Текст документа. После загрузки индекса с диска тексты читаются
    // из файлов при первом обращении (ленивая загрузка).
    const std::string& text(DocId id) const;

    void clear();
    void save(std::ostream& out) const;
    void load(std::istream& in);

    // Список файлов .txt и .md в каталоге (рекурсивно, в алфавитном порядке).
    static std::vector<std::string> listFiles(const std::string& directory);
    // Чтение файла с удалением BOM и автоопределением кодировки (UTF-8 / CP1251).
    static std::string readFile(const std::string& path);
    static std::string extractTitle(const std::string& text, const std::string& path);

private:
    std::vector<Document> documents_;
    mutable std::vector<std::optional<std::string>> texts_;
};

}  // namespace fts
