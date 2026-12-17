// The port's own texts in the system's language (translations.cpp). Give the English text as it is in the source;
// the result is the translation, or the English itself when there is none (valid for the whole run as long as the
// given text is).
#pragma once
#include <string>

const char *ps2tkTr(const char *english);
std::wstring ps2tkTr(const wchar_t *english);
