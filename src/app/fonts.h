// Fonts of the system, for what the font of the game has no letters for.
#pragma once

namespace fonts {
#ifdef __APPLE__
    inline constexpr const char *kPlain = "/System/Library/Fonts/Supplemental/Arial.ttf", *kSymbols = "/System/Library/Fonts/Supplemental/Arial Unicode.ttf", *kJapanese = "/System/Library/Fonts/Hiragino Sans GB.ttc",
        *kHeavy = "/System/Library/Fonts/Supplemental/Impact.ttf";
#else
    inline constexpr const char *kPlain = "C:\\Windows\\Fonts\\segoeui.ttf", *kSymbols = "C:\\Windows\\Fonts\\seguisym.ttf", *kJapanese = "C:\\Windows\\Fonts\\YuGothM.ttc", *kHeavy = "C:\\Windows\\Fonts\\impact.ttf";
#endif
}
