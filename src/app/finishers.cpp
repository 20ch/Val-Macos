// The finishers: which one the weapon in hand has, reading it from the game the first time, and the last kill of a round.
#include "app/app.h"
#include <algorithm>
#include <cmath>

void App::pollFinisher() {
    if (static double checked = 0; readingFinisher && time - checked > .3) {
        checked = time;
        if (const int r = finisherReader.check()) {
            readingFinisher = false;
            if (r == 1 && finisherAsked.empty()) finisher.readList();
        }
    }
    if (!hasWeapons || level.isMenu || level.isSelect) return;
    if (!finisher.isOpen()) finisher.init(renderer, dataFolder / L"finishers");
    std::error_code e;
    if (!std::filesystem::exists(dataFolder / L"finishers" / L"list.txt", e)) {
        static bool asked = false;
        if (!readingFinisher && !test.on && refreshes() && !std::exchange(asked, true)) {
            finisherAsked.clear();
            readingFinisher = finisherReader.init({"finisher-list", textOf(dataFolder)});
        }
        return;
    }
    const Weapon& w = hand == 2 ? knife : weapon;
    if (!test.finisher.empty()) return finisher.want(test.finisher);
    if (!w.ready() || abilityInHand()) return;
    const std::string name = brings(w, {"Finisher"}) ? finisher.of(colorName(w)) : "";
    finisher.want(name);
    if (name.empty() || readingFinisher || finisherAsked == name || std::filesystem::exists(finisher.file(name), e)) return;
    finisherAsked = name;
    readingFinisher = finisherReader.init({"finisher", textOf(dataFolder), name});
}

// The color of a skin as the lists of the extractor write it, without the folder and the level.
std::string App::colorName(const Weapon& w) const {
    const std::string c = plainColor(w.skinColor());
    return c.substr(c.find_last_of('/') + 1);
}

// The last enemy of a round fell to this weapon.
void App::finish(const Weapon& by, int who) {
    if (!Weapon::match.last || who < 0 || size_t(who) >= bots.list.size() || settings.finishers <= 0 || finisher.isPlaying() || !finisher.isReady()) return;
    if (test.finisher.empty() ? !brings(by, {"Finisher"}) || finisher.of(colorName(by)) != finisher.ready() : false) return;
    if (!test.finisher.empty()) bots.rules.respawn = 99;  // it is seen alone
    Bot& b = bots.list[size_t(who)];
    const Vec3 d = camera.eye - b.j.pos;
    const float faces = std::atan2(d.y, d.x);  // towards whoever did it
    if (const char* clip = finisher.clip(bots.skeleton); *clip) {
        b.motion.deathClip = clip;
        b.motion.look = b.motion.feet = b.yaw = faces;
        b.motion.pitch = 0;
        b.lean = 0.f;
    }
    b.stays = finisher.hides() >= 0 ? finisher.hides() : finisher.lasts();
    finisher.play(b.j.pos, faces, who, hasSound ? &sound : nullptr);
    if (drill) drill->linger(std::min(finisher.lasts(), 6.5f));
}

void App::drawFinisher(const SpikeView::Frame& f) {
    if (!finisher.isPlaying()) return;
    const size_t who = size_t(finisher.victim());
    std::vector<Matrix> bones;
    if (who < bots.list.size() && !bots.list[who].alive) bones = bots.bones(bots.list[who], drawAlpha);
    finisher.draw(renderer, f, [&](const std::string& name, Matrix& m) {
        const auto& names = bots.skeleton.names;
        const auto i = std::find(names.begin(), names.end(), name);
        if (i == names.end() || size_t(i - names.begin()) >= bones.size()) return false;
        m = bones[size_t(i - names.begin())];
        return true;
    });
}
