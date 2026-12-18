// PathUtils.h — преобразование путей между std::filesystem::path и UTF-8.
// В Windows путь из std::string по умолчанию трактуется в кодировке ANSI,
// поэтому для русских имён файлов нужно явное преобразование из UTF-8.
#pragma once

#include <filesystem>
#include <string>

namespace fts {

inline std::filesystem::path pathFromUtf8(const std::string& utf8) {
#if defined(__cpp_char8_t)
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return std::filesystem::u8path(utf8);
#endif
}

inline std::string pathToUtf8(const std::filesystem::path& path) {
#if defined(__cpp_char8_t)
    const std::u8string s = path.generic_u8string();
    return std::string(s.begin(), s.end());
#else
    return path.generic_u8string();
#endif
}

}  // namespace fts
