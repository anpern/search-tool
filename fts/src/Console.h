// Console.h — ввод-вывод в консоли с поддержкой UTF-8.
// В Windows консоль по умолчанию работает в кодировке OEM (CP866), поэтому
// класс переключает её на UTF-8, читает ввод через ReadConsoleW и выводит
// через WriteConsoleW. В Linux и macOS используются стандартные потоки.
#pragma once

#include <string>
#include <vector>

namespace fts {

class Console {
public:
    Console();

    bool readLine(std::string& line);  // false — конец ввода (Ctrl+Z / Ctrl+D)
    void write(const std::string& text);
    bool colorsEnabled() const { return colors_; }

    // Аргументы командной строки в UTF-8 (в Windows — через CommandLineToArgvW).
    static std::vector<std::string> arguments(int argc, char** argv);

private:
    bool colors_ = false;
    [[maybe_unused]] bool consoleIn_ = false;
    [[maybe_unused]] bool consoleOut_ = false;
};

}  // namespace fts
