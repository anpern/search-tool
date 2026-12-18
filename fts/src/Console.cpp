#include "Console.h"

#include <cstdio>
#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "shell32.lib")
#endif
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#endif

namespace fts {

#ifdef _WIN32
namespace {
std::string toUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &out[0], size, nullptr, nullptr);
    return out;
}

std::wstring toWide(const std::string& s) {
    if (s.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &out[0], size);
    return out;
}
}  // namespace
#endif

Console::Console() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    DWORD mode = 0;
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleMode(out, &mode)) {
        consoleOut_ = true;
        // Включаем обработку ANSI-последовательностей (цветная подсветка).
        colors_ = SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
    }
    consoleIn_ = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != 0;
#else
    colors_ = isatty(STDOUT_FILENO) != 0;
#endif
}

bool Console::readLine(std::string& line) {
#ifdef _WIN32
    if (consoleIn_) {
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
        std::wstring buffer;
        wchar_t chunk[512];
        while (buffer.empty() || buffer.back() != L'\n') {
            DWORD read = 0;
            if (!ReadConsoleW(in, chunk, 512, &read, nullptr) || read == 0) break;
            buffer.append(chunk, read);
        }
        if (buffer.empty()) return false;
        while (!buffer.empty() && (buffer.back() == L'\n' || buffer.back() == L'\r')) buffer.pop_back();
        if (buffer == L"\x1A") return false;  // Ctrl+Z
        line = toUtf8(buffer);
        return true;
    }
#endif
    if (!std::getline(std::cin, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

void Console::write(const std::string& text) {
#ifdef _WIN32
    if (consoleOut_) {
        const std::wstring w = toWide(text);
        DWORD written = 0;
        WriteConsoleW(GetStdHandle(STD_OUTPUT_HANDLE), w.data(), static_cast<DWORD>(w.size()), &written, nullptr);
        return;
    }
#endif
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fflush(stdout);
}

std::vector<std::string> Console::arguments(int argc, char** argv) {
    std::vector<std::string> args;
#ifdef _WIN32
    (void)argc;
    (void)argv;
    int count = 0;
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide != nullptr) {
        for (int i = 1; i < count; ++i) args.push_back(toUtf8(wide[i]));
        LocalFree(wide);
    }
#else
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
#endif
    return args;
}

}  // namespace fts
