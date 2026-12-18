// tests.cpp — модульные тесты поисковой системы (без внешних библиотек).
// Сборка: задача VS Code «Сборка тестов», запуск: «Запуск тестов».
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "Console.h"
#include "InvertedIndex.h"
#include "QueryParser.h"
#include "Ranker.h"
#include "SearchEngine.h"
#include "SnippetBuilder.h"
#include "Stemmer.h"
#include "TextAnalyzer.h"
#include "Tokenizer.h"
#include "Utf8.h"

using namespace fts;

namespace {

int g_checks = 0;
int g_failures = 0;
std::ostringstream g_log;  // вывод через Console, чтобы кириллица отображалась в Windows

void check(bool condition, const std::string& what, const char* file, int line) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        g_log << "  ОШИБКА: " << what << " (" << file << ":" << line << ")\n";
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)
#define CHECK_EQ(a, b) check((a) == (b), std::string(#a " == " #b), __FILE__, __LINE__)

struct TestCase {
    const char* name;
    std::function<void()> body;
};

std::string ru(const std::string& word) {
    return utf8::encode(RussianStemmer().stem(utf8::decode(word)));
}

std::string en(const std::string& word) {
    return utf8::encode(EnglishStemmer().stem(utf8::decode(word)));
}

std::vector<DocId> ids(const std::vector<SearchResult>& results) {
    std::vector<DocId> out;
    for (const auto& r : results) out.push_back(r.docId);
    return out;
}

// Маленькая коллекция для проверки поиска.
void fillEngine(SearchEngine& engine) {
    engine.addDocument("d0", "Война и мир — роман Льва Толстого о войне 1812 года.");          // 0
    engine.addDocument("d1", "Мир и война: два состояния общества.");                         // 1
    engine.addDocument("d2", "Нейронные сети обучаются на больших данных. Нейронная сеть.");  // 2
    engine.addDocument("d3", "Компьютерная сеть объединяет компьютеры.");                     // 3
    engine.addDocument("d4", "Обратный индекс ускоряет поиск по коллекции документов.");     // 4
}

const std::vector<TestCase> kTests = {
    {"UTF-8: кодирование и декодирование", [] {
         const std::string s = "Ёлка, Ω и 漢字 😀";
         CHECK_EQ(utf8::encode(utf8::decode(s)), s);
         CHECK_EQ(utf8::length("Привет"), 6u);
         CHECK_EQ(utf8::truncate("Привет", 3), std::string("При"));
         CHECK(utf8::isValid("Привет"));
         CHECK(!utf8::isValid("\xCF\xF0\xE8"));  // «При» в CP1251
         CHECK_EQ(utf8::fromCp1251("\xCF\xF0\xE8\xE2\xE5\xF2 \xA8\xEB\xEA\xE0"), std::string("Привет Ёлка"));
     }},
    {"Токенизатор: регистр, «ё», позиции и смещения", [] {
         const std::string text = "Ёжик, ЁЛКА и C++ 2024!";
         const auto tokens = Tokenizer().tokenize(text);
         CHECK_EQ(tokens.size(), 5u);
         CHECK(tokens[0].text == U"ежик");
         CHECK(tokens[1].text == U"елка");
         CHECK(tokens[3].text == U"c");
         CHECK(tokens[4].text == U"2024");
         CHECK_EQ(tokens[4].position, 4u);
         CHECK_EQ(text.substr(tokens[1].byteBegin, tokens[1].byteEnd - tokens[1].byteBegin), std::string("ЁЛКА"));
     }},
    {"Стеммер Snowball для русского языка", [] {
         CHECK_EQ(ru("сети"), std::string("сет"));
         CHECK_EQ(ru("сетями"), std::string("сет"));
         CHECK_EQ(ru("нейронных"), std::string("нейрон"));
         CHECK_EQ(ru("важнейшими"), std::string("важн"));
         CHECK_EQ(ru("важности"), std::string("важност"));
         CHECK_EQ(ru("прочитавши"), std::string("прочита"));
         CHECK_EQ(ru("обрабатывающих"), std::string("обрабатыва"));
         CHECK_EQ(ru("собирались"), std::string("собира"));
         CHECK_EQ(ru("ёлками"), std::string("елк"));
     }},
    {"Стеммер Портера для английского языка", [] {
         CHECK_EQ(en("caresses"), std::string("caress"));
         CHECK_EQ(en("ponies"), std::string("poni"));
         CHECK_EQ(en("hopping"), std::string("hop"));
         CHECK_EQ(en("relational"), std::string("relat"));
         CHECK_EQ(en("generalizations"), std::string("gener"));
         CHECK_EQ(en("connected"), std::string("connect"));
         CHECK_EQ(en("connections"), std::string("connect"));
     }},
    {"Выбор стеммера по алфавиту слова", [] {
         MultiLanguageStemmer stemmer;
         CHECK(stemmer.stem(U"сетями") == U"сет");
         CHECK(stemmer.stem(U"networks") == U"network");
         CHECK(stemmer.stem(U"x86") == U"x86");
     }},
    {"Анализатор: стоп-слова удаляются, позиции сохраняются", [] {
         const auto terms = TextAnalyzer().analyze("Война и мир");
         CHECK_EQ(terms.size(), 2u);
         CHECK_EQ(terms[0].text, std::string("войн"));
         CHECK_EQ(terms[1].text, std::string("мир"));
         CHECK_EQ(terms[1].position, 2u);  // «и» занимает позицию 1
     }},
    {"Обратный индекс: списки вхождений", [] {
         SearchEngine engine;
         fillEngine(engine);
         const InvertedIndex& index = engine.index();
         CHECK_EQ(index.documentCount(), 5u);
         CHECK_EQ(index.documentFrequency("сет"), 2u);
         const PostingList* list = index.find("нейрон");
         CHECK(list != nullptr && list->size() == 1 && (*list)[0].docId == 2 && (*list)[0].tf() == 2);
         CHECK(index.find("отсутствует") == nullptr);
     }},
    {"Булевы операторы AND, OR, NOT", [] {
         SearchEngine engine;
         fillEngine(engine);
         auto sorted = [](std::vector<DocId> v) { std::sort(v.begin(), v.end()); return v; };
         CHECK_EQ(sorted(ids(engine.search("война мир", 10).results)), (std::vector<DocId>{0, 1}));
         CHECK_EQ(sorted(ids(engine.search("сеть OR индекс", 10).results)), (std::vector<DocId>{2, 3, 4}));
         CHECK_EQ(ids(engine.search("сеть -нейронные", 10).results), (std::vector<DocId>{3}));
         CHECK_EQ(ids(engine.search("сеть NOT нейронные", 10).results), (std::vector<DocId>{3}));
         CHECK_EQ(sorted(ids(engine.search("(сеть OR индекс) НЕ компьютер", 10).results)),
                  (std::vector<DocId>{2, 4}));
         CHECK_EQ(engine.search("-война", 10).totalMatches, 3u);
     }},
    {"Фразовый поиск учитывает порядок слов и стоп-слова", [] {
         SearchEngine engine;
         fillEngine(engine);
         CHECK_EQ(ids(engine.search("\"война и мир\"", 10).results), (std::vector<DocId>{0}));
         CHECK_EQ(ids(engine.search("«мир и война»", 10).results), (std::vector<DocId>{1}));
         CHECK_EQ(engine.search("\"война мир\"", 10).totalMatches, 0u);  // между словами есть «и»
         CHECK_EQ(ids(engine.search("\"нейронная сеть\"", 10).results), (std::vector<DocId>{2}));
     }},
    {"Синтаксические ошибки запроса", [] {
         TextAnalyzer analyzer;
         QueryParser parser(analyzer);
         auto fails = [&](const std::string& q) {
             try {
                 parser.parse(q);
             } catch (const QueryError&) {
                 return true;
             }
             return false;
         };
         CHECK(fails(""));
         CHECK(fails("(сеть"));
         CHECK(fails("сеть)"));
         CHECK(fails("\"сеть"));
         CHECK(fails("OR сеть"));
         CHECK(fails("сеть AND"));
         CHECK(fails("()"));
         CHECK(fails("и или"));  // только стоп-слова
         CHECK(!fails("сеть AND (поиск OR индекс)"));
     }},
    {"BM25: частый в документе и редкий в коллекции термин важнее", [] {
         SearchEngine engine;
         engine.addDocument("a", "кот кот кот собака");
         engine.addDocument("b", "кот собака собака собака");
         engine.addDocument("c", "собака лиса");
         auto r = engine.search("кот OR собака", 10).results;
         CHECK_EQ(r.size(), 3u);
         CHECK_EQ(r[0].docId, 0u);  // «кот» редкий, встречается трижды
         CHECK(r[0].score > r[1].score && r[1].score > r[2].score);
     }},
    {"TF-IDF: косинусная мера в диапазоне [0; 1]", [] {
         SearchEngine engine;
         fillEngine(engine);
         engine.setRanker(std::make_unique<TfIdfRanker>());
         for (const auto& r : engine.search("сеть OR война OR индекс", 10).results)
             CHECK(r.score >= 0.0 && r.score <= 1.0 + 1e-9);
         engine.addDocument("same", "нейронные");
         const auto r = engine.search("нейронные", 10).results;
         CHECK(!r.empty() && r[0].docId == 5 && std::fabs(r[0].score - 1.0) < 1e-9);
     }},
    {"Сохранение и загрузка индекса", [] {
         SearchEngine original;
         fillEngine(original);
         const std::string file = "test_index.idx";
         original.save(file);
         SearchEngine restored;
         restored.load(file);
         std::remove(file.c_str());
         CHECK_EQ(restored.stats().terms, original.stats().terms);
         CHECK_EQ(restored.stats().postings, original.stats().postings);
         const auto a = original.search("сеть OR \"война и мир\"", 10).results;
         const auto b = restored.search("сеть OR \"война и мир\"", 10).results;
         CHECK_EQ(ids(a), ids(b));
         for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
             CHECK(std::fabs(a[i].score - b[i].score) < 1e-12);
     }},
    {"Сниппет выделяет слова запроса", [] {
         TextAnalyzer analyzer;
         SnippetBuilder builder(analyzer, 8);
         const std::string s = builder.build("Обучение нейронных сетей требует данных.", {"нейрон", "сет"}, "[", "]");
         CHECK_EQ(s, std::string("Обучение [нейронных] [сетей] требует данных"));
     }},
};

}  // namespace

int main() {
    Console console;
    for (const TestCase& test : kTests) {
        const int before = g_failures;
        try {
            test.body();
        } catch (const std::exception& e) {
            ++g_failures;
            g_log << "  ИСКЛЮЧЕНИЕ: " << e.what() << "\n";
        }
        console.write((g_failures == before ? "[ OK ] " : "[FAIL] ") + std::string(test.name) + "\n" + g_log.str());
        g_log.str("");
    }
    console.write("\nПроверок: " + std::to_string(g_checks) + ", ошибок: " + std::to_string(g_failures) + "\n");
    return g_failures == 0 ? 0 : 1;
}
