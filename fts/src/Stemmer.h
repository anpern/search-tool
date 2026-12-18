// Stemmer.h — иерархия классов для выделения основы слова (стемминга).
//
// Stemmer — абстрактный интерфейс. Конкретные алгоритмы реализованы
// в наследниках: RussianStemmer (алгоритм Snowball для русского языка)
// и EnglishStemmer (алгоритм М. Портера). MultiLanguageStemmer выбирает
// алгоритм по алфавиту слова и делегирует ему работу.
#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace fts {

class Stemmer {
public:
    virtual ~Stemmer() = default;
    // Возвращает основу слова. Слово уже приведено к нижнему регистру.
    virtual std::u32string stem(const std::u32string& word) const = 0;
    virtual std::string name() const = 0;
};

// Стеммер, который не изменяет слово (используется для чисел и
// слов на языках, для которых нет алгоритма).
class IdentityStemmer final : public Stemmer {
public:
    std::u32string stem(const std::u32string& word) const override { return word; }
    std::string name() const override { return "без стемминга"; }
};

class RussianStemmer final : public Stemmer {
public:
    std::u32string stem(const std::u32string& word) const override;
    std::string name() const override { return "Snowball (русский)"; }

private:
    // Границы областей RV и R2 из описания алгоритма Snowball.
    struct Regions {
        std::size_t rv;
        std::size_t r2;
    };
    static Regions computeRegions(const std::u32string& word);
    static bool isVowel(char32_t c);
    static std::size_t longestSuffix(const std::u32string& word, std::size_t limit,
                                     const std::vector<std::u32string>& suffixes);
    static bool removeGrouped(std::u32string& word, std::size_t limit,
                              const std::vector<std::u32string>& afterAYa,
                              const std::vector<std::u32string>& anywhere);
    static bool removeAdjectival(std::u32string& word, std::size_t rv);
    static bool removeSuffix(std::u32string& word, std::size_t limit,
                             const std::vector<std::u32string>& suffixes);
};

class EnglishStemmer final : public Stemmer {
public:
    std::u32string stem(const std::u32string& word) const override;
    std::string name() const override { return "Porter (английский)"; }
};

class MultiLanguageStemmer final : public Stemmer {
public:
    MultiLanguageStemmer();
    std::u32string stem(const std::u32string& word) const override;
    std::string name() const override;

private:
    std::unique_ptr<Stemmer> russian_;
    std::unique_ptr<Stemmer> english_;
    std::unique_ptr<Stemmer> identity_;
};

}  // namespace fts
