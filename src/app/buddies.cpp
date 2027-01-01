// What hangs from each weapon: reading it from the game the first time it is chosen, and giving it to the weapons that are seen.
#include "app/app.h"
#include "engine/core/file_reader.h"
#include <algorithm>
#include <cstring>

namespace {
    constexpr const char* kPictures = "TRB1";  // of Buddies.hud

    BuddyList readList(ID3D11Device* d, const std::filesystem::path& file) {
        BuddyList r;
        try {
            FileReader l;
            if (!readWhole(file, l.b)) throw std::runtime_error("no file");
            char mark[4];
            l.copy(mark, 4);
            if (std::memcmp(mark, kPictures, 4)) throw std::runtime_error("bad file");
            r.pictures = HudArt::readImages(d, l);
            for (size_t n = l.count(8); n > 0; n--) {
                const std::string name = l.text();
                r.titles.emplace_back(name, l.text());
            }
            std::stable_sort(r.titles.begin(), r.titles.end(), [](const auto& a, const auto& b) { return _stricmp(a.second.c_str(), b.second.c_str()) < 0; });
        } catch (const std::exception&) { r = {}; }
        return r;
    }
}

const HudImage* BuddyList::picture(const std::string& name) const {
    const auto i = pictures.find(name);
    return i == pictures.end() ? nullptr : &i->second;
}

const std::string& BuddyList::title(const std::string& name) const {
    static const std::string none;
    const auto i = std::find_if(titles.begin(), titles.end(), [&](const auto& t) { return t.first == name; });
    return i == titles.end() ? none : i->second;
}

std::string App::buddyOn(const std::string& weaponName) const {
    if (!test.buddy.empty()) return test.buddy;
    if (!hasClient()) return "";
    const auto i = program.client->me.buddies.find(weaponName);
    return i == program.client->me.buddies.end() ? "" : i->second;
}

// null while it is being read, and for good if it could not be.
std::shared_ptr<const Buddy> App::buddyOf(const std::string& name) {
    if (name.empty()) return nullptr;
    if (const auto known = buddies.find(name); known != buddies.end()) return known->second;
    if (buddyLoad.valid() || readingBuddies) return nullptr;
    const auto file = dataFolder / L"buddies" / (name + ".buddy");
    if (isCurrent(file, Buddy::kVersion)) {
        buddyLoading = name;
        buddyLoad = std::async(std::launch::async, [d = renderer.dev(), file]() -> std::shared_ptr<const Buddy> {
            try { return readBuddy(d, file); } catch (const std::exception&) { return nullptr; }
        });
    } else if (!buddyFailed.contains(name)) {
        buddyLoading = name;
        readingBuddies = buddyReader.init({"buddy", name, textOf(file)});
        if (!readingBuddies) buddyFailed.insert(name);
    }
    return nullptr;
}

// Once per frame. The list with the pictures is read from the game behind everything else, and opened with the Collection.
void App::pollBuddies() {
    if (static double checked = 0; readingBuddies && time - checked > .1) {
        checked = time;
        if (const int r = buddyReader.check()) {
            readingBuddies = false;
            if (!buddyLoading.empty() && !isCurrent(dataFolder / L"buddies" / (buddyLoading + ".buddy"), Buddy::kVersion)) buddyFailed.insert(buddyLoading);
            if (buddyLoading.empty() && r == 2) buddyListFailed = true;
            buddyLoading.clear();
        }
    }
    if (buddyLoad.valid() && buddyLoad.wait_for(std::chrono::seconds(0)) == std::future_status::ready) buddies[std::exchange(buddyLoading, "")] = buddyLoad.get();
    if (!hasWeapons) return;
    weapon.buddy = weapon.ready() ? buddyOf(buddyOn(weapon.name())) : nullptr;
    const std::string shown = showcase.key.substr(0, showcase.key.find('|'));
    showcase.weapon.buddy = shown.empty() || shown == kKnife || !ui.menuOpen ? nullptr : buddyOf(buddyOn(shown));
    if (!level.isMenu || !refreshes() || readingBuddies || buddyLoad.valid() || buddyListFailed || time - startTime < 1) return;
    if (!isCurrent(dataFolder / L"Buddies.hud", kPictures)) readingBuddies = buddyReader.init({"buddies", textOf(dataFolder / L"Buddies.hud")}), buddyListFailed = !readingBuddies;
}

// Read once and kept while the program is open; null until it is ready.
const BuddyList* App::buddyList() {
    BuddyList& list = program.buddies;
    if (!list.titles.empty()) return &list;
    if (program.buddyPictures.valid()) {
        if (program.buddyPictures.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return nullptr;
        list = program.buddyPictures.get();
        return list.titles.empty() ? nullptr : &list;
    }
    static double tried = -9;
    if (time >= tried && time - tried < .5) return nullptr;
    tried = time;
    if (isCurrent(dataFolder / L"Buddies.hud", kPictures))
        program.buddyPictures = std::async(std::launch::async, readList, renderer.dev(), dataFolder / L"Buddies.hud");
    return nullptr;
}

void App::hangBuddy(const std::string& weaponName, const std::string& name) {
    auto& mine = program.client->me.buddies;
    if (name.empty()) mine.erase(weaponName);
    else mine[weaponName] = name;
    saveProfile();
}
