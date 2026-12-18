// Tokenizer.h — разбиение текста на слова (токены).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fts {

// Токен — непрерывная последовательность букв и цифр.
struct Token {
    std::u32string text;     // нормализованный текст (нижний регистр, «ё» → «е»)
    std::uint32_t position;  // порядковый номер токена в документе
    std::size_t byteBegin;   // смещение начала токена в исходном тексте (байты)
    std::size_t byteEnd;     // смещение конца токена (не включительно)
};

class Tokenizer {
public:
    // Слишком длинные последовательности (например, base64) не считаются словами.
    static constexpr std::size_t kMaxTokenLength = 64;

    std::vector<Token> tokenize(const std::string& text) const;
};

}  // namespace fts
