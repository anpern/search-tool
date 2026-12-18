#include "Utf8.h"

namespace fts::utf8 {

namespace {
constexpr char32_t kReplacement = 0xFFFD;

// Верхняя половина кодовой страницы Windows-1251 (байты 0x80–0xBF).
// Байты 0xC0–0xFF соответствуют буквам А–я (U+0410–U+044F).
constexpr char32_t kCp1251High[64] = {
    0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
    0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
    0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0xFFFD, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
    0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
    0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
    0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
    0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457};
}  // namespace

char32_t next(const std::string& text, std::size_t& pos) {
    const auto lead = static_cast<unsigned char>(text[pos]);
    if (lead < 0x80) {
        ++pos;
        return lead;
    }
    std::size_t len = 0;
    char32_t cp = 0;
    if ((lead & 0xE0) == 0xC0) {
        len = 2;
        cp = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        len = 3;
        cp = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        len = 4;
        cp = lead & 0x07;
    } else {
        ++pos;
        return kReplacement;
    }
    if (pos + len > text.size()) {
        ++pos;
        return kReplacement;
    }
    for (std::size_t k = 1; k < len; ++k) {
        const auto cont = static_cast<unsigned char>(text[pos + k]);
        if ((cont & 0xC0) != 0x80) {
            ++pos;
            return kReplacement;
        }
        cp = (cp << 6) | (cont & 0x3F);
    }
    const bool overlong = (len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) ||
                          (len == 4 && cp < 0x10000);
    if (overlong || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        ++pos;
        return kReplacement;
    }
    pos += len;
    return cp;
}

void append(std::string& out, char32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

std::u32string decode(const std::string& text) {
    std::u32string result;
    result.reserve(text.size());
    std::size_t pos = 0;
    while (pos < text.size()) result += next(text, pos);
    return result;
}

std::string encode(const std::u32string& text) {
    std::string result;
    result.reserve(text.size() * 2);
    for (char32_t c : text) append(result, c);
    return result;
}

bool isValid(const std::string& bytes) {
    std::size_t pos = 0;
    while (pos < bytes.size()) {
        const std::size_t before = pos;
        const char32_t c = next(bytes, pos);
        // U+FFFD, полученный из одного байта, означает ошибку декодирования
        if (c == kReplacement && pos - before == 1) return false;
    }
    return true;
}

std::string fromCp1251(const std::string& bytes) {
    std::string result;
    result.reserve(bytes.size() * 2);
    for (char ch : bytes) {
        const auto b = static_cast<unsigned char>(ch);
        if (b < 0x80) {
            result += ch;
        } else if (b >= 0xC0) {
            append(result, 0x0410 + (b - 0xC0));
        } else {
            append(result, kCp1251High[b - 0x80]);
        }
    }
    return result;
}

bool isAsciiLetter(char32_t c) {
    return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z');
}

bool isCyrillic(char32_t c) {
    return c >= 0x0400 && c <= 0x04FF && !(c >= 0x0482 && c <= 0x0489);
}

bool isLetter(char32_t c) {
    if (isAsciiLetter(c) || isCyrillic(c)) return true;
    // Latin-1 Supplement и Latin Extended-A/B (ä, ç, ň, ö, ş, ü, ý, ž и т. п.)
    return c >= 0x00C0 && c <= 0x024F && c != 0x00D7 && c != 0x00F7;
}

bool isDigit(char32_t c) { return c >= U'0' && c <= U'9'; }

char32_t toLower(char32_t c) {
    if (c >= U'A' && c <= U'Z') return c + 32;
    if (c < 0x00C0) return c;
    if (c <= 0x00DE) return c == 0x00D7 ? c : c + 32;
    if (c >= 0x0100 && c <= 0x0137) return (c % 2 == 0) ? c + 1 : c;
    if (c >= 0x0139 && c <= 0x0148) return (c % 2 == 1) ? c + 1 : c;
    if (c >= 0x014A && c <= 0x0177) return (c % 2 == 0) ? c + 1 : c;
    if (c == 0x0178) return 0x00FF;
    if (c >= 0x0179 && c <= 0x017E) return (c % 2 == 1) ? c + 1 : c;
    if (c >= 0x0410 && c <= 0x042F) return c + 32;  // А–Я
    if (c >= 0x0400 && c <= 0x040F) return c + 80;  // Ѐ–Џ (в т. ч. Ё)
    if ((c >= 0x0460 && c <= 0x0481) || (c >= 0x048A && c <= 0x04BF))
        return (c % 2 == 0) ? c + 1 : c;
    if (c == 0x04C0) return 0x04CF;
    if (c >= 0x04C1 && c <= 0x04CE) return (c % 2 == 1) ? c + 1 : c;
    if (c >= 0x04D0 && c <= 0x04FF) return (c % 2 == 0) ? c + 1 : c;
    return c;
}

char32_t normalize(char32_t c) {
    c = toLower(c);
    return c == U'ё' ? U'е' : c;
}

std::size_t length(const std::string& text) {
    std::size_t count = 0;
    for (char ch : text)
        if ((static_cast<unsigned char>(ch) & 0xC0) != 0x80) ++count;
    return count;
}

std::string truncate(const std::string& text, std::size_t maxChars) {
    std::size_t pos = 0;
    std::size_t chars = 0;
    while (pos < text.size() && chars < maxChars) {
        next(text, pos);
        ++chars;
    }
    return text.substr(0, pos);
}

}  // namespace fts::utf8
