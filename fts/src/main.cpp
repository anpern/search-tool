// main.cpp — точка входа программы «Система полнотекстового поиска».
//
// Запуск:  search_engine [КАТАЛОГ | ФАЙЛ.idx]
// По умолчанию индексируется каталог data с тестовой коллекцией документов.
#include <exception>
#include <string>

#include "Console.h"
#include "ConsoleApp.h"
#include "SearchEngine.h"

int main(int argc, char** argv) {
    fts::Console console;
    try {
        fts::SearchEngine engine;
        fts::ConsoleApp app(engine, console);
        return app.run(fts::Console::arguments(argc, argv));
    } catch (const std::exception& e) {
        console.write(std::string("Критическая ошибка: ") + e.what() + "\n");
        return 1;
    }
}
