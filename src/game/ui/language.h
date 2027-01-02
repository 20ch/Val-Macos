// The words of the interface in another language. They are written in English where they are used, and whoever draws them asks here.
#pragma once
#include <string>
#include <vector>

enum class Language { English, French };

void speak(Language l);
// The same text in the language in use, or as it came when nobody translated it. Numbers inside of it are kept: "OVERKILL x 3" is looked for as
// "OVERKILL x #".
const std::string& said(const std::string& text);
