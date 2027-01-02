// What both ears get of a sound by where it comes from.
#include "engine/audio/sound.h"
#include <cstdio>

static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-62s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

struct Ears {
    float loud[2]{}, sharp[2]{};  // the whole of it, and only its highest part
    int late = 0;  // samples that the left ear gets it after the right one

    Ears(const Variation& s, const Whence& from) {
        const std::vector<short> r = heardByEars(s, from);
        for (size_t i = 2; i + 1 < r.size(); i++) {
            const float v = r[i], d = v - float(r[i - 2]);
            loud[i & 1] += v * v;
            sharp[i & 1] += d * d;
        }
        float best = -1e30f;
        for (int k = -50; k <= 50; k++) {
            float sum = 0;
            for (int i = 50; i + 50 < int(r.size() / 2); i++) sum += float(r[size_t(i) * 2 + 1]) * float(r[size_t(i + k) * 2]);
            if (sum > best) best = sum, late = k;
        }
    }
};

int main() {
    Variation s;
    unsigned seed = 1;
    for (int i = 0; i < 9600; i++) s.pcm.push_back(short(int((seed = seed * 1103515245u + 12345u) >> 16 & 8191) - 4096));

    const Ears ahead(s, {0, 1, 0}), right(s, {1, 0, 0}), left(s, {-1, 0, 0}), back(s, {0, -1, 0});
    verifies("ahead, both ears get the same", ahead.loud[0] / ahead.loud[1], .999f, 1.001f);
    verifies("   at once", float(ahead.late), 0, 0);
    verifies("from the right, the right ear gets more of it", right.loud[1] / right.loud[0], 2, 100);
    verifies("   and some 0.65 ms before the left one", float(right.late), 27, 36);
    verifies("from the left, the other way around", left.loud[0] / left.loud[1], 2, 100);
    verifies("   also in time", float(left.late), -36, -27);
    verifies("what is behind is less bright", back.sharp[0] / back.loud[0] / (ahead.sharp[0] / ahead.loud[0]), .2f, .9f);
    verifies("   but as much to both sides", back.loud[0] / back.loud[1], .999f, 1.001f);
    float apart = 0;
    const std::vector<short> low = heardByEars(s, {0, 1, 0}), high = heardByEars(s, {0, .5f, .866f});
    for (size_t i = 0; i < low.size(); i += 2) apart += float(low[i] - high[i]) * float(low[i] - high[i]);
    verifies("what is above does not sound as what is ahead", apart / ahead.loud[0], .05f, 1);
    verifies("the loudness stays near", ahead.loud[0] * kOfEars * kOfEars / 9600 / (4096.f * 4096 / 3), .5f, 3);
    std::printf("%d failures\n", failures);
    return failures != 0;
}
