#include "Stemmer.h"

#include "Utf8.h"

namespace fts {

MultiLanguageStemmer::MultiLanguageStemmer()
    : russian_(std::make_unique<RussianStemmer>()),
      english_(std::make_unique<EnglishStemmer>()),
      identity_(std::make_unique<IdentityStemmer>()) {}

std::u32string MultiLanguageStemmer::stem(const std::u32string& word) const {
    bool cyrillic = false;
    bool latin = false;
    for (char32_t c : word) {
        if (utf8::isCyrillic(c)) cyrillic = true;
        else if (utf8::isAsciiLetter(c)) latin = true;
        else return identity_->stem(word);  // цифры, диакритика — без стемминга
    }
    // Выбор алгоритма по алфавиту слова (полиморфный вызов через базовый класс).
    const Stemmer* chosen = identity_.get();
    if (cyrillic && !latin) chosen = russian_.get();
    else if (latin && !cyrillic) chosen = english_.get();
    return chosen->stem(word);
}

std::string MultiLanguageStemmer::name() const {
    return russian_->name() + " + " + english_->name();
}

}  // namespace fts
