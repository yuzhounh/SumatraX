/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "base/Base.h"

namespace trans {

using SeqStrings = const char*;

constexpr int kLangsCount = 10;

SeqStrings gLangCodes =
    "en\0"
    "cn\0"
    "tw\0"
    "ja\0"
    "kr\0"
    "de\0"
    "fr\0"
    "es\0"
    "ru\0"
    "it\0"
    "\0";

SeqStrings gLangNames =
    "English\0"
    "Chinese Simplified (\347\256\200\344\275\223\344\270\255\346\226\207)\0"
    "Chinese Traditional (\347\271\201\351\253\224\344\270\255\346\226\207)\0"
    "Japanese (\346\227\245\346\234\254\350\252\236)\0"
    "Korean (\355\225\234\352\265\255\354\226\264)\0"
    "German (Deutsch)\0"
    "French (Fran\303\247ais)\0"
    "Spanish (Espa\303\261ol)\0"
    "Russian (\320\240\321\203\321\201\321\201\320\272\320\270\320\271)\0"
    "Italian (Italiano)\0"
    "\0";

#define _LANGID(lang) MAKELANGID(lang, SUBLANG_NEUTRAL)
const LANGID gLangIds[kLangsCount] = {
    _LANGID(LANG_ENGLISH),
    MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED),
    MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL),
    _LANGID(LANG_JAPANESE),
    _LANGID(LANG_KOREAN),
    _LANGID(LANG_GERMAN),
    _LANGID(LANG_FRENCH),
    _LANGID(LANG_SPANISH),
    _LANGID(LANG_RUSSIAN),
    _LANGID(LANG_ITALIAN),
};
#undef _LANGID

bool IsLangRtl(int) {
    return false;
}

int gLangsCount = kLangsCount;

const LANGID* GetLangIds() {
    return &gLangIds[0];
}

} // namespace trans
