// ConsoleApp.h — интерактивный консольный интерфейс поисковой системы.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Console.h"
#include "SearchEngine.h"

namespace fts {

class ConsoleApp {
public:
    ConsoleApp(SearchEngine& engine, Console& console) : engine_(engine), console_(console) {}

    // Точка входа: args — аргументы командной строки без имени программы.
    int run(const std::vector<std::string>& args);

private:
    void printHelp();
    void printStats();
    void printDocuments();
    void search(const std::string& query);
    void openResult(const std::string& argument);
    bool executeCommand(const std::string& line);  // false — команда выхода
    void indexDirectory(const std::string& directory);
    void loadIndex(const std::string& file);

    std::string highlightBegin() const;
    std::string highlightEnd() const;

    SearchEngine& engine_;
    Console& console_;
    std::size_t topK_ = 10;
    std::vector<SearchResult> lastResults_;
};

}  // namespace fts
