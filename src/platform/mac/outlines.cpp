#include "engine/render/outlines.h"
#include <CoreText/CoreText.h>
#include <filesystem>

// Core Text gives curves: each one in a few straight lines.
Outlines outlinesOf(const std::wstring& text) {
    Outlines r;
    const std::string bytes = std::filesystem::path(text).string();
    const CTFontRef font = CTFontCreateWithName(CFSTR("Arial-BoldMT"), 1000, nullptr);
    const CFStringRef words = CFStringCreateWithCString(nullptr, bytes.c_str(), kCFStringEncodingUTF8);
    std::vector<UniChar> letters(size_t(CFStringGetLength(words)));
    CFStringGetCharacters(words, {0, CFIndex(letters.size())}, letters.data());
    std::vector<CGGlyph> glyphs(letters.size());
    std::vector<CGSize> steps(letters.size());
    CTFontGetGlyphsForCharacters(font, letters.data(), glyphs.data(), CFIndex(letters.size()));
    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, glyphs.data(), steps.data(), CFIndex(glyphs.size()));
    struct Pen { Outlines& to; float x, top; } pen{r, 0, float(CTFontGetAscent(font))};
    for (size_t i = 0; i < glyphs.size(); i++) {
        if (const CGPathRef p = CTFontCreatePathForGlyph(font, glyphs[i], nullptr)) {
            CGPathApply(p, &pen, [](void* info, const CGPathElement* e) {
                Pen& q = *static_cast<Pen*>(info);
                const auto at = [&](CGPoint c) { return Pt{q.x + float(c.x), q.top - float(c.y)}; };
                const CGPoint* c = e->points;
                if (e->type == kCGPathElementMoveToPoint) q.to.shapes.push_back({at(c[0])});
                if (q.to.shapes.empty()) return;
                Outline& o = q.to.shapes.back();
                const Pt from = o.back();
                constexpr int kParts = 12;
                if (e->type == kCGPathElementAddLineToPoint) o.push_back(at(c[0]));
                if (e->type == kCGPathElementAddQuadCurveToPoint)
                    for (int k = 1; k <= kParts; k++) {
                        const float t = float(k) / kParts, s = 1 - t;
                        const Pt a = at(c[0]), b = at(c[1]);
                        o.push_back({s * s * from.x + 2 * s * t * a.x + t * t * b.x, s * s * from.y + 2 * s * t * a.y + t * t * b.y});
                    }
                if (e->type == kCGPathElementAddCurveToPoint)
                    for (int k = 1; k <= kParts; k++) {
                        const float t = float(k) / kParts, s = 1 - t;
                        const Pt a = at(c[0]), b = at(c[1]), d = at(c[2]);
                        o.push_back({s * s * s * from.x + 3 * s * s * t * a.x + 3 * s * t * t * b.x + t * t * t * d.x, s * s * s * from.y + 3 * s * s * t * a.y + 3 * s * t * t * b.y + t * t * t * d.y});
                    }
            });
            CGPathRelease(p);
        }
        pen.x += float(steps[i].width);
        if (!i) r.first = pen.x;
    }
    CFRelease(words);
    CFRelease(font);
    std::erase_if(r.shapes, [](const Outline& c) { return c.size() < 3; });
    return r;
}
