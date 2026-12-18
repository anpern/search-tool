#include "StopWords.h"

#include <sstream>

#include "Utf8.h"

namespace fts {

namespace {
// Слова записаны в нормализованном виде: нижний регистр, «ё» заменена на «е».
const char* const kRussian =
    "а без более бы был была были было быть в вам вас весь во вот все всего всех вы где да "
    "даже для до его ее если есть еще же за здесь и из или им их к как ко когда кто ли "
    "либо между меня мне можно мы на над надо наш не него нее нет ни них но ну о об однако "
    "он она они оно от очень по под после при про с со так также такой там те тем то того "
    "тоже той только том ты у уже хотя чего чей чем что чтобы чье эта эти это этого этой "
    "этом этот эту я который которая которое которые которых котором которой которого "
    "свой своя свое свои своих себя себе сам сама само сами тут ведь вдруг раз";

const char* const kEnglish =
    "a about above after again against all am an and any are as at be been before being "
    "below between both but by can could did do does doing down during each few for from "
    "further had has have having he her here hers him his how i if in into is it its itself "
    "just me more most my no nor not of off on once only or other our ours out over own same "
    "she should so some such than that the their theirs them then there these they this those "
    "through to too under until up very was we were what when where which while who whom why "
    "will with would you your yours";

void load(StopWords& target, const char* list) {
    std::istringstream in(list);
    std::string word;
    while (in >> word) target.add(utf8::decode(word));
}
}  // namespace

StopWords StopWords::defaults() {
    StopWords words;
    load(words, kRussian);
    load(words, kEnglish);
    return words;
}

}  // namespace fts
