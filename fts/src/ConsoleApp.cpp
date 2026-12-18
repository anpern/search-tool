#include "ConsoleApp.h"

#include <algorithm>
#include <exception>
#include <iomanip>
#include <sstream>

#include "Utf8.h"

namespace fts {

namespace {
std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string unquote(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
    return s;
}

std::string fixed(double value, int digits) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(digits) << value;
    return out.str();
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool parseCount(const std::string& text, std::size_t& value) {
    if (text.empty() || text.size() > 6 || !std::all_of(text.begin(), text.end(), ::isdigit)) return false;
    value = static_cast<std::size_t>(std::stoul(text));
    return true;
}

const char* const kBold = "\x1b[1m";
const char* const kDim = "\x1b[2m";
const char* const kRed = "\x1b[31m";
const char* const kReset = "\x1b[0m";
}  // namespace

std::string ConsoleApp::highlightBegin() const { return console_.colorsEnabled() ? "\x1b[1;33m" : "["; }
std::string ConsoleApp::highlightEnd() const { return console_.colorsEnabled() ? kReset : "]"; }

int ConsoleApp::run(const std::vector<std::string>& args) {
    if (!args.empty() && (args[0] == "-h" || args[0] == "--help")) {
        console_.write(
            "Использование: search_engine [КАТАЛОГ | ФАЙЛ.idx]\n"
            "  КАТАЛОГ   — каталог с документами .txt/.md (по умолчанию data)\n"
            "  ФАЙЛ.idx  — ранее сохранённый индекс\n");
        return 0;
    }

    console_.write("=== Система полнотекстового поиска по коллекции документов ===\n");
    const std::string source = args.empty() ? "data" : args[0];
    if (endsWith(source, ".idx")) loadIndex(source);
    else indexDirectory(source);
    console_.write("Введите запрос или :help для справки, :quit для выхода.\n");

    std::string line;
    while (true) {
        console_.write("\nпоиск> ");
        if (!console_.readLine(line)) break;
        line = trim(line);
        if (line.empty()) continue;
        try {
            if (line[0] == ':') {
                if (!executeCommand(line)) break;
            } else {
                search(line);
            }
        } catch (const std::exception& e) {
            const bool c = console_.colorsEnabled();
            console_.write(std::string(c ? kRed : "") + "Ошибка: " + e.what() + (c ? kReset : "") + "\n");
        }
    }
    console_.write("\nРабота завершена.\n");
    return 0;
}

void ConsoleApp::indexDirectory(const std::string& directory) {
    try {
        const std::size_t count = engine_.indexDirectory(directory);
        console_.write("Проиндексировано документов: " + std::to_string(count) + " из каталога «" +
                       directory + "» за " + fixed(engine_.stats().buildMs, 1) + " мс, терминов в словаре: " +
                       std::to_string(engine_.stats().terms) + ".\n");
        if (count == 0) console_.write("В каталоге нет файлов .txt или .md.\n");
    } catch (const std::exception& e) {
        console_.write(std::string("Не удалось проиндексировать: ") + e.what() +
                       "\nУкажите каталог командой :index КАТАЛОГ.\n");
    }
    lastResults_.clear();
}

void ConsoleApp::loadIndex(const std::string& file) {
    engine_.load(file);
    console_.write("Индекс загружен из «" + file + "»: документов " + std::to_string(engine_.stats().documents) +
                   ", терминов " + std::to_string(engine_.stats().terms) + ", время " +
                   fixed(engine_.stats().buildMs, 1) + " мс.\n");
    lastResults_.clear();
}

bool ConsoleApp::executeCommand(const std::string& line) {
    const auto space = line.find(' ');
    const std::string command = line.substr(0, space);
    const std::string argument = space == std::string::npos ? "" : unquote(trim(line.substr(space + 1)));

    if (command == ":quit" || command == ":q" || command == ":exit") return false;

    if (command == ":help" || command == ":h" || command == ":?") {
        printHelp();
    } else if (command == ":stats") {
        printStats();
    } else if (command == ":docs") {
        printDocuments();
    } else if (command == ":open") {
        openResult(argument);
    } else if (command == ":ranker") {
        if (argument == "bm25") engine_.setRanker(std::make_unique<Bm25Ranker>());
        else if (argument == "tfidf") engine_.setRanker(std::make_unique<TfIdfRanker>());
        else if (!argument.empty()) console_.write("Доступные модели: bm25, tfidf.\n");
        console_.write("Модель ранжирования: " + engine_.ranker().name() + "\n");
    } else if (command == ":top") {
        std::size_t value = 0;
        if (parseCount(argument, value) && value > 0) topK_ = value;
        else if (!argument.empty()) console_.write("Укажите положительное число.\n");
        console_.write("Выводится результатов: " + std::to_string(topK_) + "\n");
    } else if (command == ":index") {
        if (argument.empty()) console_.write("Укажите каталог: :index КАТАЛОГ\n");
        else indexDirectory(argument);
    } else if (command == ":save") {
        if (argument.empty()) {
            console_.write("Укажите файл: :save ФАЙЛ.idx\n");
        } else {
            engine_.save(argument);
            console_.write("Индекс сохранён в «" + argument + "».\n");
        }
    } else if (command == ":load") {
        if (argument.empty()) console_.write("Укажите файл: :load ФАЙЛ.idx\n");
        else loadIndex(argument);
    } else {
        console_.write("Неизвестная команда «" + command + "». Список команд — :help\n");
    }
    return true;
}

void ConsoleApp::printHelp() {
    console_.write(
        "Язык запросов (пробел между словами означает AND):\n"
        "  нейронные сети             документы, содержащие оба слова\n"
        "  индекс OR каталог          хотя бы одно из слов (также ИЛИ, ||)\n"
        "  алгоритм -сортировка       исключить слово (также NOT, НЕ, !)\n"
        "  \"обратный индекс\"          точная фраза\n"
        "  (поиск OR сортировка) алгоритм   группировка скобками\n"
        "Слова приводятся к основе: «сетей», «сети», «сеть» находятся одинаково.\n"
        "\nКоманды:\n"
        "  :open N              полный текст N-го результата последнего поиска\n"
        "  :ranker bm25|tfidf   модель ранжирования\n"
        "  :top N               число выводимых результатов (сейчас " + std::to_string(topK_) + ")\n"
        "  :stats               статистика индекса\n"
        "  :docs                список документов коллекции\n"
        "  :index КАТАЛОГ       проиндексировать каталог заново\n"
        "  :save ФАЙЛ.idx       сохранить индекс в файл\n"
        "  :load ФАЙЛ.idx       загрузить индекс из файла\n"
        "  :quit                выход\n");
}

void ConsoleApp::printStats() {
    const IndexStats s = engine_.stats();
    console_.write("Документов:                      " + std::to_string(s.documents) + "\n" +
                   "Терминов в словаре:              " + std::to_string(s.terms) + "\n" +
                   "Элементов списков вхождений:     " + std::to_string(s.postings) + "\n" +
                   "Вхождений терминов (позиций):    " + std::to_string(s.tokens) + "\n" +
                   "Средняя длина документа:         " + fixed(s.averageLength, 1) + " терм.\n" +
                   "Время построения/загрузки:       " + fixed(s.buildMs, 1) + " мс\n" +
                   "Модель ранжирования:             " + engine_.ranker().name() + "\n" +
                   "Стемминг:                        " + engine_.analyzer().stemmer().name() + "\n");
}

void ConsoleApp::printDocuments() {
    const auto& docs = engine_.documents().all();
    if (docs.empty()) {
        console_.write("Коллекция пуста.\n");
        return;
    }
    for (const Document& doc : docs) {
        console_.write(std::to_string(doc.id + 1) + ". " + doc.title + " — " + doc.path + " (терминов: " +
                       std::to_string(engine_.index().documentLength(doc.id)) + ")\n");
    }
}

void ConsoleApp::search(const std::string& query) {
    const SearchResponse response = engine_.search(query, topK_);
    lastResults_ = response.results;
    const bool c = console_.colorsEnabled();

    std::ostringstream out;
    out << (c ? kDim : "") << "Запрос после разбора: " << response.parsedQuery << (c ? kReset : "") << "\n";
    out << "Найдено документов: " << response.totalMatches;
    if (response.totalMatches > response.results.size()) out << " (показаны первые " << response.results.size() << ")";
    out << ". Ранжирование: " << engine_.ranker().name() << ". Время: " << fixed(response.elapsedMs, 3) << " мс\n";
    if (response.totalMatches == 0) out << "Ничего не найдено. Попробуйте убрать часть слов или соединить их через OR.\n";

    for (std::size_t i = 0; i < response.results.size(); ++i) {
        const SearchResult& r = response.results[i];
        const Document& doc = engine_.documents().get(r.docId);
        out << "\n" << std::setw(2) << (i + 1) << ". " << (c ? kBold : "") << doc.title << (c ? kReset : "")
            << "   [оценка " << fixed(r.score, 4) << "]\n";
        out << "    " << (c ? kDim : "") << doc.path << (c ? kReset : "") << "\n";
        out << "    " << engine_.snippet(r.docId, response.queryTerms, highlightBegin(), highlightEnd()) << "\n";
    }
    console_.write(out.str());
}

void ConsoleApp::openResult(const std::string& argument) {
    std::size_t n = 0;
    if (!parseCount(argument, n) || n == 0 || n > lastResults_.size()) {
        console_.write("Укажите номер результата последнего поиска: от 1 до " +
                       std::to_string(lastResults_.size()) + ".\n");
        return;
    }
    const Document& doc = engine_.documents().get(lastResults_[n - 1].docId);
    const std::string& text = engine_.documents().text(doc.id);
    console_.write("--- " + doc.title + " (" + doc.path + ") ---\n" +
                   (text.empty() ? "(текст недоступен: файл удалён или перемещён)" : text) + "\n--- конец документа ---\n");
}

}  // namespace fts
