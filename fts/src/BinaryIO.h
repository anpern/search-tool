// BinaryIO.h — запись и чтение чисел переменной длины (VarInt) и строк
// для сохранения индекса на диск. Число кодируется по 7 бит в байте,
// старший бит байта означает «есть продолжение».
#pragma once

#include <cstdint>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string>

namespace fts::binary {

inline void writeVarUInt(std::ostream& out, std::uint64_t value) {
    while (value >= 0x80) {
        out.put(static_cast<char>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    out.put(static_cast<char>(value));
}

inline std::uint64_t readVarUInt(std::istream& in) {
    std::uint64_t value = 0;
    int shift = 0;
    while (true) {
        const int byte = in.get();
        if (byte == std::char_traits<char>::eof())
            throw std::runtime_error("файл индекса повреждён: неожиданный конец файла");
        value |= static_cast<std::uint64_t>(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) return value;
        shift += 7;
        if (shift > 63) throw std::runtime_error("файл индекса повреждён: слишком длинное число");
    }
}

inline void writeString(std::ostream& out, const std::string& s) {
    writeVarUInt(out, s.size());
    out.write(s.data(), static_cast<std::streamsize>(s.size()));
}

inline std::string readString(std::istream& in) {
    const std::uint64_t size = readVarUInt(in);
    if (size > (1u << 30)) throw std::runtime_error("файл индекса повреждён: неверная длина строки");
    std::string s(static_cast<std::size_t>(size), '\0');
    in.read(&s[0], static_cast<std::streamsize>(size));
    if (!in) throw std::runtime_error("файл индекса повреждён: строка обрезана");
    return s;
}

}  // namespace fts::binary
