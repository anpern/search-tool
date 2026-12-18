// Utf8.h — функции для работы с текстом в кодировке UTF-8.
// Вся программа хранит строки в UTF-8 (std::string), а посимвольная
// обработка (токенизация, стемминг) выполняется над UTF-32 (std::u32string).
#pragma once

#include <cstddef>
#include <string>

namespace fts::utf8 {

// Декодирует один символ, начиная с позиции pos, и сдвигает pos за него.
// Некорректная последовательность байтов заменяется символом U+FFFD.
char32_t next(const std::string& text, std::size_t& pos);

// Дописывает символ cp в конец строки out в кодировке UTF-8.
void append(std::string& out, char32_t cp);

std::u32string decode(const std::string& text);
std::string encode(const std::u32string& text);

// Проверяет, является ли последовательность байтов корректным UTF-8.
bool isValid(const std::string& bytes);

// Перекодирует текст из Windows-1251 в UTF-8 (для старых .txt файлов).
std::string fromCp1251(const std::string& bytes);

bool isLetter(char32_t c);     // латиница, кириллица, расширенная латиница
bool isDigit(char32_t c);      // 0–9
bool isCyrillic(char32_t c);
bool isAsciiLetter(char32_t c);

char32_t toLower(char32_t c);

// Нормализация символа для поиска: нижний регистр и замена «ё» на «е».
char32_t normalize(char32_t c);

// Количество символов (а не байтов) в строке UTF-8.
std::size_t length(const std::string& text);

// Обрезает строку до maxChars символов, не разрывая многобайтовые символы.
std::string truncate(const std::string& text, std::size_t maxChars);

}  // namespace fts::utf8
