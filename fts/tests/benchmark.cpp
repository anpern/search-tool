// benchmark.cpp — экспериментальная оценка производительности.
// Генерирует синтетические коллекции разного размера из словаря реальных слов
// тестовой коллекции (частоты слов по закону Ципфа), измеряет время построения
// индекса, размер файла индекса и среднее время запроса. Для сравнения тот же
// запрос выполняется полным перебором документов без индекса.
//
// Запуск: benchmark [КАТАЛОГ_СО_СЛОВАРЁМ]   (по умолчанию data)
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <iomanip>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "Console.h"
#include "DocumentStore.h"
#include "SearchEngine.h"
#include "TextAnalyzer.h"
#include "Utf8.h"

using namespace fts;
using Clock = std::chrono::steady_clock;

namespace {

// Дополняет строку пробелами до ширины width символов (setw считает байты, а не буквы).
std::string pad(const std::string& s, std::size_t width) {
    const std::size_t len = utf8::length(s);
    return len >= width ? s + " " : s + std::string(width - len, ' ');
}

template <typename T>
std::string num(T value, int digits = 0) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(digits) << value;
    return out.str();
}

double ms(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

// Словарь словоформ тестовой коллекции, упорядоченный по убыванию частоты.
std::vector<std::string> loadVocabulary(const std::string& directory) {
    std::map<std::string, int> freq;
    TextAnalyzer analyzer;
    for (const auto& file : DocumentStore::listFiles(directory))
        for (const auto& token : analyzer.tokenizer().tokenize(DocumentStore::readFile(file)))
            if (token.text.size() > 2 && analyzer.termOf(token.text)) ++freq[utf8::encode(token.text)];
    std::vector<std::pair<int, std::string>> sorted;
    for (const auto& [word, count] : freq) sorted.push_back({-count, word});
    std::sort(sorted.begin(), sorted.end());
    std::vector<std::string> words;
    for (const auto& item : sorted) words.push_back(item.second);
    return words;
}

std::vector<std::string> generateCollection(const std::vector<std::string>& vocabulary, std::size_t count,
                                            std::mt19937& rng) {
    std::vector<double> weights;
    for (std::size_t r = 0; r < vocabulary.size(); ++r) weights.push_back(1.0 / (r + 1.0));  // закон Ципфа
    std::discrete_distribution<std::size_t> word(weights.begin(), weights.end());
    std::uniform_int_distribution<int> length(50, 400);

    std::vector<std::string> docs;
    docs.reserve(count);
    for (std::size_t d = 0; d < count; ++d) {
        std::string text;
        const int n = length(rng);
        for (int i = 0; i < n; ++i) {
            text += vocabulary[word(rng)];
            text += (i % 12 == 11) ? ". " : " ";
        }
        docs.push_back(std::move(text));
    }
    return docs;
}

}  // namespace

int main(int argc, char** argv) {
    Console console;
    const auto args = Console::arguments(argc, argv);
    const std::string directory = args.empty() ? "data" : args[0];
    const std::vector<std::string> vocabulary = loadVocabulary(directory);
    if (vocabulary.size() < 600) {
        console.write("Слишком маленький словарь в каталоге " + directory + "\n");
        return 1;
    }

    std::mt19937 rng(2025);
    std::ostringstream out;
    out << "Словарь: " << vocabulary.size() << " словоформ из каталога «" << directory << "»\n\n";
    out << pad("Докум.", 9) << pad("Терминов", 11) << pad("Текст, КБ", 11) << pad("Индекс, мс", 12)
        << pad("Файл, КБ", 10) << pad("Словарь", 9) << pad("Запрос, мс", 12) << pad("Перебор, мс", 13)
        << pad("Ускорение", 11) << "Совпадение\n";
    console.write(out.str());

    for (std::size_t count : {1000u, 5000u, 20000u, 50000u}) {
        const auto docs = generateCollection(vocabulary, count, rng);
        std::size_t textBytes = 0;
        for (const auto& d : docs) textBytes += d.size();

        SearchEngine engine;
        const auto t0 = Clock::now();
        for (std::size_t i = 0; i < docs.size(); ++i) engine.addDocument("doc" + std::to_string(i), docs[i]);
        engine.search("тест", 1);  // подготовка модели ранжирования входит во время построения
        const auto t1 = Clock::now();

        const std::string file = "benchmark.idx";
        engine.save(file);
        const auto fileBytes = std::filesystem::file_size(file);
        std::remove(file.c_str());

        // Запросы из двух слов средней частоты (ранги 50–500 в словаре).
        std::uniform_int_distribution<std::size_t> pick(50, 500);
        std::vector<std::string> queries;
        for (int q = 0; q < 100; ++q) queries.push_back(vocabulary[pick(rng)] + " " + vocabulary[pick(rng)]);

        double indexTime = 0;
        std::size_t indexFound = 0;
        for (const auto& q : queries) {
            const auto a = Clock::now();
            indexFound += engine.search(q, 10).totalMatches;
            indexTime += ms(a, Clock::now());
        }

        // Полный перебор: термины документов уже выделены заранее (что даже
        // выгодно перебору), для каждого запроса просматриваются все документы.
        std::vector<std::vector<std::string>> analyzed;
        analyzed.reserve(docs.size());
        for (const auto& d : docs) {
            std::vector<std::string> terms;
            for (auto& t : engine.analyzer().analyze(d)) terms.push_back(std::move(t.text));
            analyzed.push_back(std::move(terms));
        }
        double scanTime = 0;
        std::size_t scanFound = 0;
        for (const auto& q : queries) {
            const auto a = Clock::now();
            std::vector<std::string> qterms;
            for (auto& t : engine.analyzer().analyze(q)) qterms.push_back(std::move(t.text));
            for (const auto& terms : analyzed) {
                bool all = true;
                for (const auto& qt : qterms)
                    if (std::find(terms.begin(), terms.end(), qt) == terms.end()) {
                        all = false;
                        break;
                    }
                if (all) ++scanFound;
            }
            scanTime += ms(a, Clock::now());
        }

        console.write(pad(num(count), 9) + pad(num(engine.stats().tokens), 11) + pad(num(textBytes / 1024.0), 11) +
                      pad(num(ms(t0, t1), 1), 12) + pad(num(fileBytes / 1024.0), 10) +
                      pad(num(engine.stats().terms), 9) + pad(num(indexTime / queries.size(), 3), 12) +
                      pad(num(scanTime / queries.size(), 3), 13) + pad(num(scanTime / indexTime) + "x", 11) +
                      (indexFound == scanFound ? "да" : "НЕТ") + "\n");
    }
    return 0;
}
