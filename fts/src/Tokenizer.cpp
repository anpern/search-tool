#include "Tokenizer.h"

#include "Utf8.h"

namespace fts {

std::vector<Token> Tokenizer::tokenize(const std::string& text) const {
    std::vector<Token> tokens;
    std::uint32_t position = 0;
    std::size_t pos = 0;

    while (pos < text.size()) {
        std::size_t start = pos;
        char32_t c = utf8::next(text, pos);
        if (!utf8::isLetter(c) && !utf8::isDigit(c)) continue;

        // Начало токена: накапливаем символы, пока идут буквы и цифры.
        Token token;
        token.byteBegin = start;
        token.text += utf8::normalize(c);
        std::size_t end = pos;
        while (pos < text.size()) {
            std::size_t probe = pos;
            char32_t d = utf8::next(text, probe);
            // Мягкий перенос (U+00AD) внутри слова пропускается.
            if (d == 0x00AD) {
                pos = probe;
                continue;
            }
            if (!utf8::isLetter(d) && !utf8::isDigit(d)) break;
            token.text += utf8::normalize(d);
            pos = probe;
            end = pos;
        }
        token.byteEnd = end;
        if (token.text.size() > kMaxTokenLength) continue;
        token.position = position++;
        tokens.push_back(std::move(token));
    }
    return tokens;
}

}  // namespace fts
