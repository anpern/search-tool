// EnglishStemmer.cpp — алгоритм Портера (M. F. Porter, 1980) для английского языка.
// Реализация следует исходной статье: «An algorithm for suffix stripping».
#include <cstring>
#include <string>

#include "Stemmer.h"
#include "Utf8.h"

namespace fts {

namespace {

// Внутренний класс, хранящий состояние разбора одного слова.
// Инвариант: word_.size() == k_ + 1, j_ — конец основы перед найденным суффиксом.
class PorterAlgorithm {
public:
    explicit PorterAlgorithm(std::string word)
        : word_(std::move(word)), k_(static_cast<int>(word_.size()) - 1) {}

    std::string run() {
        if (k_ < 1) return word_;  // однобуквенные слова не изменяются
        step1ab();
        if (k_ > 0) {
            step1c();
            step2();
            step3();
            step4();
            step5();
        }
        return word_;
    }

private:
    std::string word_;
    int k_;
    int j_ = 0;

    bool isConsonant(int i) const {
        switch (word_[i]) {
            case 'a': case 'e': case 'i': case 'o': case 'u':
                return false;
            case 'y':
                return i == 0 ? true : !isConsonant(i - 1);
            default:
                return true;
        }
    }

    // Мера m — число последовательностей «гласные+согласные» в word_[0..j_].
    int measure() const {
        int n = 0;
        int i = 0;
        while (true) {
            if (i > j_) return n;
            if (!isConsonant(i)) break;
            ++i;
        }
        ++i;
        while (true) {
            while (true) {
                if (i > j_) return n;
                if (isConsonant(i)) break;
                ++i;
            }
            ++i;
            ++n;
            while (true) {
                if (i > j_) return n;
                if (!isConsonant(i)) break;
                ++i;
            }
            ++i;
        }
    }

    bool vowelInStem() const {
        for (int i = 0; i <= j_; ++i)
            if (!isConsonant(i)) return true;
        return false;
    }

    bool doubleConsonant(int i) const {
        return i >= 1 && word_[i] == word_[i - 1] && isConsonant(i);
    }

    // Окончание «согласная-гласная-согласная», где последняя не w, x, y.
    bool cvc(int i) const {
        if (i < 2 || !isConsonant(i) || isConsonant(i - 1) || !isConsonant(i - 2)) return false;
        const char c = word_[i];
        return c != 'w' && c != 'x' && c != 'y';
    }

    bool ends(const char* suffix) {
        const int len = static_cast<int>(std::strlen(suffix));
        if (len > k_ + 1) return false;
        if (word_.compare(k_ - len + 1, len, suffix) != 0) return false;
        j_ = k_ - len;
        return true;
    }

    void truncateTo(int newK) {
        k_ = newK;
        word_.resize(k_ + 1);
    }

    void setTo(const char* replacement) {
        word_.resize(j_ + 1);
        word_ += replacement;
        k_ = static_cast<int>(word_.size()) - 1;
    }

    void replaceIfMeasurePositive(const char* replacement) {
        if (measure() > 0) setTo(replacement);
    }

    void step1ab() {
        if (word_[k_] == 's') {
            if (ends("sses")) truncateTo(k_ - 2);
            else if (ends("ies")) setTo("i");
            else if (word_[k_ - 1] != 's') truncateTo(k_ - 1);
        }
        if (ends("eed")) {
            if (measure() > 0) truncateTo(k_ - 1);
        } else if ((ends("ed") || ends("ing")) && vowelInStem()) {
            truncateTo(j_);
            if (ends("at")) setTo("ate");
            else if (ends("bl")) setTo("ble");
            else if (ends("iz")) setTo("ize");
            else if (doubleConsonant(k_)) {
                const char c = word_[k_];
                if (c != 'l' && c != 's' && c != 'z') truncateTo(k_ - 1);
            } else {
                j_ = k_;
                if (measure() == 1 && cvc(k_)) setTo("e");
            }
        }
    }

    void step1c() {
        if (ends("y") && vowelInStem()) word_[k_] = 'i';
    }

    void step2() {
        struct Rule { const char* from; const char* to; };
        static const Rule rules[] = {
            {"ational", "ate"}, {"tional", "tion"}, {"enci", "ence"},   {"anci", "ance"},
            {"izer", "ize"},    {"abli", "able"},   {"alli", "al"},     {"entli", "ent"},
            {"eli", "e"},       {"ousli", "ous"},   {"ization", "ize"}, {"ation", "ate"},
            {"ator", "ate"},    {"alism", "al"},    {"iveness", "ive"}, {"fulness", "ful"},
            {"ousness", "ous"}, {"aliti", "al"},    {"iviti", "ive"},   {"biliti", "ble"}};
        applyLongest(rules, sizeof(rules) / sizeof(rules[0]));
    }

    void step3() {
        struct Rule { const char* from; const char* to; };
        static const Rule rules[] = {{"icate", "ic"}, {"ative", ""}, {"alize", "al"},
                                     {"iciti", "ic"}, {"ical", "ic"}, {"ful", ""},
                                     {"ness", ""}};
        applyLongest(rules, sizeof(rules) / sizeof(rules[0]));
    }

    // Находит самый длинный подходящий суффикс и заменяет его при m > 0.
    template <typename Rule>
    void applyLongest(const Rule* rules, std::size_t count) {
        const Rule* best = nullptr;
        std::size_t bestLen = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t len = std::strlen(rules[i].from);
            if (len > bestLen && ends(rules[i].from)) {
                best = &rules[i];
                bestLen = len;
            }
        }
        if (best != nullptr) {
            ends(best->from);  // восстановить j_ для выбранного суффикса
            replaceIfMeasurePositive(best->to);
        }
    }

    void step4() {
        static const char* suffixes[] = {"al",  "ance", "ence", "er",  "ic",  "able",
                                         "ible", "ant", "ement", "ment", "ent", "ion",
                                         "ou",  "ism",  "ate",  "iti", "ous", "ive", "ize"};
        const char* best = nullptr;
        std::size_t bestLen = 0;
        for (const char* s : suffixes) {
            const std::size_t len = std::strlen(s);
            if (len > bestLen && ends(s)) {
                best = s;
                bestLen = len;
            }
        }
        if (best == nullptr) return;
        ends(best);
        if (std::strcmp(best, "ion") == 0 &&
            !(j_ >= 0 && (word_[j_] == 's' || word_[j_] == 't')))
            return;
        if (measure() > 1) truncateTo(j_);
    }

    void step5() {
        j_ = k_;
        if (word_[k_] == 'e') {
            const int m = measure();
            if (m > 1 || (m == 1 && !cvc(k_ - 1))) truncateTo(k_ - 1);
        }
        if (word_[k_] == 'l' && doubleConsonant(k_) && measure() > 1) truncateTo(k_ - 1);
    }
};

}  // namespace

std::u32string EnglishStemmer::stem(const std::u32string& word) const {
    std::string ascii;
    ascii.reserve(word.size());
    for (char32_t c : word) {
        if (c < U'a' || c > U'z') return word;  // не английское слово — без изменений
        ascii += static_cast<char>(c);
    }
    return utf8::decode(PorterAlgorithm(std::move(ascii)).run());
}

}  // namespace fts
