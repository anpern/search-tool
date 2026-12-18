// RussianStemmer.cpp - реализация стеммера Snowball для русского языка.
// Алгоритм: https://snowballstem.org/algorithms/russian/stemmer.html
// Все окончания удаляются только из области RV (часть слова после первой
// гласной), словообразовательный суффикс «ост(ь)» - только из области R2.
#include "Stemmer.h"

namespace fts {

namespace {
using Suffixes = std::vector<std::u32string>;

// Окончания, которые удаляются только после «а» или «я» (группа 1),
// и окончания, удаляемые без условий (группа 2).
const Suffixes kPerfectiveGerund1 = {U"в", U"вши", U"вшись"};
const Suffixes kPerfectiveGerund2 = {U"ив", U"ивши", U"ившись", U"ыв", U"ывши", U"ывшись"};

const Suffixes kAdjective = {U"ее",  U"ие",  U"ые",  U"ое",  U"ими", U"ыми", U"ей",
                             U"ий",  U"ый",  U"ой",  U"ем",  U"им",  U"ым",  U"ом",
                             U"его", U"ого", U"ему", U"ому", U"их",  U"ых",  U"ую",
                             U"юю",  U"ая",  U"яя",  U"ою",  U"ею"};

const Suffixes kParticiple1 = {U"ем", U"нн", U"вш", U"ющ", U"щ"};
const Suffixes kParticiple2 = {U"ивш", U"ывш", U"ующ"};

const Suffixes kReflexive = {U"ся", U"сь"};

const Suffixes kVerb1 = {U"ла", U"на", U"ете", U"йте", U"ли", U"й",  U"л",   U"ем", U"н",
                         U"ло", U"но", U"ет",  U"ют",  U"ны", U"ть", U"ешь", U"нно"};
const Suffixes kVerb2 = {U"ила", U"ыла", U"ена", U"ейте", U"уйте", U"ите", U"или", U"ыли",
                         U"ей",  U"уй",  U"ил",  U"ыл",   U"им",   U"ым",  U"ен",  U"ило",
                         U"ыло", U"ено", U"ят",  U"ует",  U"уют",  U"ит",  U"ыт",  U"ены",
                         U"ить", U"ыть", U"ишь", U"ую",   U"ю"};

const Suffixes kNoun = {U"а",   U"ев", U"ов",  U"ие",  U"ье",  U"е",   U"иями", U"ями", U"ами",
                        U"еи",  U"ии", U"и",   U"ией", U"ей",  U"ой",  U"ий",   U"й",   U"иям",
                        U"ям",  U"ием", U"ем", U"ам",  U"ом",  U"о",   U"у",    U"ах",  U"иях",
                        U"ях",  U"ы",  U"ь",   U"ию",  U"ью",  U"ю",   U"ия",   U"ья",  U"я"};

const Suffixes kSuperlative = {U"ейш", U"ейше"};
const Suffixes kDerivational = {U"ост", U"ость"};

bool endsWithIn(const std::u32string& word, std::size_t limit, const std::u32string& suffix) {
    if (suffix.size() > word.size()) return false;
    const std::size_t start = word.size() - suffix.size();
    return start >= limit && word.compare(start, suffix.size(), suffix) == 0;
}
}  // namespace

bool RussianStemmer::isVowel(char32_t c) {
    switch (c) {
        case U'а': case U'е': case U'и': case U'о': case U'у':
        case U'ы': case U'э': case U'ю': case U'я':
            return true;
        default:
            return false;
    }
}

RussianStemmer::Regions RussianStemmer::computeRegions(const std::u32string& word) {
    const std::size_t n = word.size();
    Regions regions{n, n};
    std::size_t i = 0;
    // RV - область после первой гласной.
    while (i < n && !isVowel(word[i])) ++i;
    if (i >= n) return regions;
    regions.rv = ++i;
    // R1 - после первой согласной, следующей за гласной; R2 - то же внутри R1.
    while (i < n && isVowel(word[i])) ++i;
    if (i >= n) return regions;
    ++i;  // начало R1
    while (i < n && !isVowel(word[i])) ++i;
    if (i >= n) return regions;
    ++i;
    while (i < n && isVowel(word[i])) ++i;
    if (i >= n) return regions;
    regions.r2 = i + 1;
    return regions;
}

std::size_t RussianStemmer::longestSuffix(const std::u32string& word, std::size_t limit,
                                          const std::vector<std::u32string>& suffixes) {
    std::size_t best = 0;
    for (const auto& s : suffixes)
        if (s.size() > best && endsWithIn(word, limit, s)) best = s.size();
    return best;
}

bool RussianStemmer::removeSuffix(std::u32string& word, std::size_t limit,
                                  const std::vector<std::u32string>& suffixes) {
    const std::size_t len = longestSuffix(word, limit, suffixes);
    if (len == 0) return false;
    word.erase(word.size() - len);
    return true;
}

bool RussianStemmer::removeGrouped(std::u32string& word, std::size_t limit,
                                   const std::vector<std::u32string>& afterAYa,
                                   const std::vector<std::u32string>& anywhere) {
    const std::size_t len1 = longestSuffix(word, limit, afterAYa);
    const std::size_t len2 = longestSuffix(word, limit, anywhere);
    if (len1 == 0 && len2 == 0) return false;
    if (len2 > len1) {
        word.erase(word.size() - len2);
        return true;
    }
    // Окончание группы 1: должно предшествовать «а» или «я», которое сохраняется.
    const std::size_t start = word.size() - len1;
    if (start >= limit + 1 && (word[start - 1] == U'а' || word[start - 1] == U'я')) {
        word.erase(start);
        return true;
    }
    return false;
}

bool RussianStemmer::removeAdjectival(std::u32string& word, std::size_t rv) {
    // ADJECTIVAL = ADJECTIVE или PARTICIPLE + ADJECTIVE
    if (!removeSuffix(word, rv, kAdjective)) return false;
    removeGrouped(word, rv, kParticiple1, kParticiple2);
    return true;
}

std::u32string RussianStemmer::stem(const std::u32string& input) const {
    std::u32string word = input;
    for (auto& c : word)
        if (c == U'ё') c = U'е';

    const Regions regions = computeRegions(word);
    const std::size_t rv = regions.rv;

    // Шаг 1: деепричастие совершенного вида, иначе - возвратная частица
    // и окончание прилагательного, глагола или существительного.
    if (!removeGrouped(word, rv, kPerfectiveGerund1, kPerfectiveGerund2)) {
        removeSuffix(word, rv, kReflexive);
        if (!removeAdjectival(word, rv))
            if (!removeGrouped(word, rv, kVerb1, kVerb2)) removeSuffix(word, rv, kNoun);
    }

    // Шаг 2: конечная «и».
    if (word.size() > rv && word.back() == U'и') word.pop_back();

    // Шаг 3: словообразовательный суффикс в области R2.
    removeSuffix(word, regions.r2, kDerivational);

    // Шаг 4: превосходная степень, удвоенная «н», мягкий знак.
    if (removeSuffix(word, rv, kSuperlative)) {
        if (endsWithIn(word, rv, U"нн")) word.pop_back();
    } else if (endsWithIn(word, rv, U"нн")) {
        word.pop_back();
    } else if (word.size() > rv && word.back() == U'ь') {
        word.pop_back();
    }
    return word;
}

}  // namespace fts
