// The Collection, as in the main menu of the game: what each weapon wears, and the skins of the one that is open. It is the only place
// where a skin is chosen, and choosing one never changes the weapon in the hand. The hands of the agent are here too.
#include "app/app.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

namespace {
    // A skin with its variants: the first is the skin as it comes.
    struct Family {
        std::string name;
        std::vector<const Skin*> looks;  // null: the common look of the weapon
    };

    std::string baseOf(const std::string& name) { return name.substr(0, name.find(" (Variant")); }

    std::vector<Family> familiesOf(const std::vector<Skin>& skins) {
        std::vector<Family> r{{"Standard", {nullptr}}};
        for (const Skin& s : skins) {
            const std::string base = baseOf(s.name);
            const auto same = std::find_if(r.begin() + 1, r.end(), [&](const Family& f) { return f.name == base; });
            if (same == r.end()) r.push_back({base, {&s}});
            else same->looks.push_back(&s);
        }
        return r;
    }

    std::string upper(std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    }

    std::string colorOf(const Skin* s) { return s ? s->color : ""; }

    // KillBanner is "KILL BANNER", and VFX stays
    std::string wordsOf(const std::string& brings) {
        std::string r;
        for (size_t k = 0; k < brings.size(); k++) {
            const auto isBig = [&](size_t i) { return std::isupper(static_cast<unsigned char>(brings[i])) != 0; };
            if (k && isBig(k) && !isBig(k - 1)) r += ' ';
            r += char(std::toupper(static_cast<unsigned char>(brings[k])));
        }
        return r;
    }

    std::vector<std::string> namesOf(const std::string& category) {
        std::vector<std::string> names;
        for (const WeaponInfo* w : weaponsOf(category)) names.push_back(w->name);
        return names;
    }

    // The list of skins on the left, and the room the one being looked at has.
    constexpr float kListX = 44, kListWide = 388, kListY = 249, kListEnd = 953, kSide = 124, kPitch = 132;
    constexpr float kStageX = 476, kStageEnd = 76;  // from the left and from the right of the screen
    constexpr float kTurned = .392f;                // of the weapons in the squares, in radians

    // Where the grip of each weapon is, to the right of the middle of its picture, as a part of its width (WBP_Button_ContentItem).
    float gripOf(const std::string& weapon) {
        static const std::map<std::string, float> kGrips{{"Vandal", .125f}, {"Phantom", .115f}, {"Bulldog", .09f}, {"Frenzy", .14f}, {"Judge", .1f},
            {"Classic", .125f}, {"Operator", .1325f}, {"Guardian", .11f}, {"Odin", .1f}, {"Marshal", .1f}, {"Ares", .1f}, {"Ghost", .17f},
            {"Spectre", .15f}, {"Bucky", .1f}, {"Sheriff", .215f}, {"Shorty", .18f}, {"Stinger", .1f}, {"Warden", .13f}};
        const auto at = kGrips.find(weapon);
        return at == kGrips.end() ? .1f : at->second;
    }
}

void App::collectionPage() {
    showcase.coverWanted = 1;
    if (shelf.agents || !shelf.weapon.empty()) showcase.room.panels = showcase.room.platform = 1;
    if (shelf.agents) return collectionAgents();
    if (!shelf.weapon.empty()) {
        collectionTurn();
        return shelf.buddies ? collectionBuddies() : collectionSkins();
    }
    const bool over = hasClient() && program.client->picks();
    if (over) ImGui::BeginDisabled();
    collectionGrid();
    if (over) ImGui::EndDisabled();
    if (!over) return;
    if (program.client->picksCard) clientCards();
    else clientSprays();
}

// The card of a slot: it lights up in the green of the game under the mouse.
void App::collectionCard(ImVec2 at, ImVec2 size, const std::string& name) {
    HudArt& art = kit.art;
    const float w = kit.warm(), h = kit.held();
    const HudColor top = MenuKit::cream(.13f + .05f * w), low = MenuKit::cream(.07f);
    kit.skewed(at.x, at.x + size.x, at.y, at.y + size.y, 0, {top, top, low, low});
    if (w > .01f) art.rect(at, size, MenuKit::green(.13f * w + .16f * h));
    kit.cardEdge(at, size);
    art.text(HudArt::Regular, 9, {at.x + 11, at.y + size.y - 23}, name, MenuKit::cream(.42f + .5f * w));
}

// A slot of the grid: the picture of what it wears.
void App::collectionSlot(const std::string& name, ImVec2 at, ImVec2 size) {
    const Skin* skin = skinInUse[name].empty() ? nullptr : findSkin(name, skinInUse[name]);
    if (kit.zone(name.c_str(), at, size, nullptr, HudArt::GunHover, HudArt::GunSelect)) {
        shelf = {name, skinInUse[name], false, false, ""};
        filter[0] = 0;
    }
    collectionCard(at, size, name == kKnife ? "MELEE" : upper(name));
    const float grown = kit.warm(1, 1.06f) - .04f * kit.held(), w = (size.x - 64) * grown, h = (size.y - 58) * grown;
    const ImVec2 middle{at.x + size.x / 2, at.y + size.y / 2 - 5};
    const HudImage* picture = pictures.of(name, colorOf(skin));
    if (!picture) picture = kit.art.find("gun:" + name);
    kit.fit(picture, {middle.x - w / 2, middle.y - h / 2 + 6}, {w, h}, {0, 0, 0, .16f});
    kit.fit(picture, {middle.x - w / 2, middle.y - h / 2}, {w, h});
    if (const std::string hangs = name == kKnife ? "" : buddyOn(name); !hangs.empty() && buddyList()) {
        const float side = 46 + 4 * kit.warm();
        kit.fit(buddyList()->picture(hangs), {at.x + size.x - side - 8, at.y + size.y - side - 8}, {side, side});
    }
}

void App::collectionGrid() {
    struct Group { const char* category; float y, tall; };
    // as tall as the ones of the game, whose columns end together
    static const std::vector<std::vector<Group>> kColumns{{{"Sidearms", 178, 120}}, {{"SMGs", 178, 122}, {"Shotguns", 518, 122}, {"Melee", 857, 122}},
        {{"Rifles", 178, 147}}, {{"Sniper Rifles", 178, 135}, {"Machine Guns", 694, 135}}};
    constexpr float wide = 300, gap = 40, last = 244;
    float x = (kit.width() - 60) / 2 - 802;
    if (hasClient() && level.isMenu) {
        const Brush b{kit, kit.art, program.client->art};
        b.shade({0, 0}, {kit.width(), kit.height()}, hex(0x151B27, .2f), hex(0x1B3A58, .2f));
    }
    const auto title = [&](const char* text, float middle, float y) { kit.middle(HudArt::Title, 25, {middle, y}, upper(text), MenuKit::cream()); };
    for (const auto& column : kColumns) {
        for (const Group& g : column) {
            title(g.category, x + wide / 2, g.y - 32);
            float y = g.y;
            if (std::string(g.category) == "Melee") collectionSlot(kKnife, {x, y}, {wide, g.tall});
            else
                for (const std::string& weaponName : namesOf(g.category)) {
                    collectionSlot(weaponName, {x, y}, {wide, g.tall});
                    y += g.tall + (g.tall > 140 ? 16.4f : g.tall > 130 ? 15.f : 16.2f);
                }
        }
        x += wide + gap;
    }
    if (hasClient()) clientLoadout(x + 22, last);
    collectionReading();
}

// Under the weapons: the agent, and reading every skin at once, so that changing them is instant, or deleting what was read.
void App::collectionReading() {
    HudArt& art = kit.art;
    // the middle is of the button that closes the Collection over a match
    const float middle = kit.width() / 2, each = std::min(212.f, (middle - 130 - kListX - 20) / 3), tall = 46, y = 991, right = middle + 130;
    const float noted = std::min(520.f, kit.width() - right - 330);
    std::string agent = std::string("Agent: ") + agentName();
    for (char& c : agent) c = char(std::toupper(static_cast<unsigned char>(c)));
    if (kit.button(agent.c_str(), {kListX, y}, {each, tall})) shelf = {"", "", true, false, agentInUse};
    const ImVec2 at{kListX + each + 10, y}, size{each, tall};
    if (extracting == 0) {
        const float part = extraction.total ? float(extraction.doneCount) / float(extraction.total) : 0;
        std::string now = extraction.total ? std::to_string(extraction.doneCount) + " of " + std::to_string(extraction.total) + " skins" : "Listing the skins";
        if (extraction.seconds > 60) now += ", " + std::to_string(extraction.seconds / 60) + " min left";
        if (kit.button("STOP READING", at, size)) {
            extractor.stop();
            extracting = -1;
        }
        art.rect({right, y + 2}, {noted, 3}, MenuKit::cream(.2f));
        art.rect({right, y + 2}, {noted * part, 3}, MenuKit::green());
        art.text(HudArt::Regular, 9.75f, {right, y + 12}, kit.shortened(HudArt::Regular, 9.75f, now, noted), MenuKit::cream(.75f));
        art.text(HudArt::Regular, 9, {right, y + 32}, kit.shortened(HudArt::Regular, 9, extraction.name, noted), MenuKit::cream(.5f));
    } else {
        if (kit.button("READ ALL SKINS", at, size) || std::exchange(test.download, false)) {
            extraction = {};
            extracting = extractor.init({"all", textOf(dataFolder)}) ? 0 : 2;
        }
        if (kit.button("DELETE SKINS READ", {at.x + each + 10, y}, size, MenuKit::Look::Plain, !request.reading)) kit.ask("delete skins");
        const std::string text = !weaponNotice.empty() ? weaponNotice : extracting == 1
            ? std::to_string(extraction.doneCount) + " of " + std::to_string(extraction.total) + " skins are ready." + (extraction.failures ? " Some failed: see extraction.log in the data folder." : "")
            : extracting == 2 ? "The reading stopped. Read again to go on from where it was."
            : "A skin is read from your VALORANT when you equip it. Reading all of them makes it instant, and takes 30 to 40 GB and about one hour.";
        kit.paragraph(HudArt::Regular, 9.75f, {right, y + 4}, noted, text, MenuKit::cream(.6f));
    }
    if (kit.confirm("delete skins", "DELETE THE SKINS READ",
        "Deletes the skins of all weapons and of the melee from this PC. Each one is read again when you equip it, and everything goes back to the standard look. Maps, bots, kill banners and your settings stay.", "DELETE"))
        deleteAllSkins();
}

// A square of the list of skins: the weapon close by, tilted, with its grip in the middle.
void App::collectionSquare(ImVec2 at, const std::string& weaponName, const Skin* look, bool isOpen, bool isWorn) {
    HudArt& art = kit.art;
    const float w = kit.warm(), line = isOpen ? 3.f : 2.f;
    const HudColor edge = MenuKit::cream(isOpen ? 1.f : .17f + .45f * w);
    art.rect(at, {kSide, line}, edge);
    art.rect({at.x, at.y + kSide - line}, {kSide, line}, edge);
    art.rect({at.x, at.y + line}, {line, kSide - 2 * line}, edge);
    art.rect({at.x + kSide - line, at.y + line}, {line, kSide - 2 * line}, edge);
    constexpr float kIn = 5, kRoom = kSide - 2 * kIn;
    const ImVec2 in{at.x + kIn, at.y + kIn};
    const HudColor top = MenuKit::cream(isOpen ? .12f : .02f + .08f * w), low = MenuKit::cream(isOpen ? .32f : .06f + .12f * w + .1f * kit.held());
    kit.skewed(in.x, in.x + kRoom, in.y, in.y + kRoom, 0, {top, top, low, low});
    const HudImage* picture = pictures.of(weaponName, colorOf(look));
    if (!picture) picture = art.find("gun:" + weaponName);
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float u = art.unit();
    list->PushClipRect({in.x * u, in.y * u}, {(in.x + kRoom) * u, (in.y + kRoom) * u}, true);
    if (picture && picture->w > 0) {
        const bool isKnife = weaponName == kKnife;
        const float closer = 1 + .05f * w - .03f * kit.held(), own = picture->w / picture->h;
        const float wide = kRoom * std::min(isKnife ? 1.25f : 3.6f, (isKnife ? 1.1f : .85f) * own) * closer, off = isKnife ? 0 : gripOf(weaponName) * wide;
        art.tilted(picture, {in.x + kRoom / 2 - off * std::cos(kTurned), in.y + kRoom / 2 - off * std::sin(kTurned)}, {wide, wide / own}, kTurned);
    }
    if (isWorn) {
        // the corner gets dark, for the mark to be seen over any skin
        const ImU32 dark = IM_COL32(0, 0, 0, 190), clear = IM_COL32(0, 0, 0, 0);
        list->AddRectFilledMultiColor({in.x * u, in.y * u}, {(in.x + 62) * u, (in.y + 40) * u}, dark, clear, clear, clear);
    }
    list->PopClipRect();
    if (isWorn) {
        const ImVec2 mark[3]{{(at.x + 11) * u, (at.y + 22) * u}, {(at.x + 18) * u, (at.y + 29) * u}, {(at.x + 34) * u, (at.y + 13) * u}};
        list->AddPolyline(mark, 3, MenuKit::cream().packed(), 0, 4 * u);
    }
}

void App::deleteAllSkins() {
    if (extracting == 0) extractor.stop();
    const auto [gone, failed] = deleteSkins(dataFolder);
    // what is in hand was read before: back to the common look, or an old skin would go on being shown
    const std::string held = wantedWeapon;
    if (!skinInUse[kKnife].empty()) use(kKnife, "", false);
    if (!skinInUse[held].empty()) use(held, "", false);
    skinInUse.clear();
    saveLoadout();
    weaponNotice = std::to_string(gone) + " skins deleted." + (failed ? " " + std::to_string(failed) + " could not be deleted." : "");
    extracting = -1;
    extraction = {};
}

// Over the list: the skins of the weapon, or what hangs from it.
void App::collectionTurn() {
    if (!hasClient() || shelf.weapon == kKnife) {
        shelf.buddies = false;
        return;
    }
    constexpr float kWide = (kListWide - 8) / 2;
    if (kit.lit("SKINS", {kListX, 138}, {kWide, 42}, !shelf.buddies) && shelf.buddies) shelf.buddies = false, shelf.color = skinInUse[shelf.weapon], filter[0] = 0;
    if (kit.lit("BUDDIES", {kListX + kWide + 8, 138}, {kWide, 42}, shelf.buddies) && !shelf.buddies) shelf.buddies = true, filter[0] = 0;
}

// Every buddy, with the weapon and the one it has. Choosing one hangs it at once.
void App::collectionBuddies() {
    HudArt& art = kit.art;
    const std::string weaponName = shelf.weapon, mine = buddyOn(weaponName);
    const BuddyList* list = buddyList();
    const float stage = kit.width() - kStageEnd - kStageX;
    showSkin(weaponName, skinInUse[weaponName], {kStageX, 262}, {stage, 536});
    const std::string title = mine.empty() ? "No buddy" : list ? list->title(mine) : "";
    art.text(HudArt::Title, 33, {kStageX, 176}, upper(title), MenuKit::cream());

    kit.typing(filter, sizeof filter, "Search", {kListX, 191}, {kListWide, 50}, 12, true);
    if (!list) {
        kit.paragraph(HudArt::Regular, 10.5f, {kListX, kListY + 10}, kListWide, buddyListFailed ? "The buddies could not be read. See buddies.log in the data folder."
            : readingBuddies ? "Reading the buddies from your VALORANT, only the first time." : "Opening the buddies.", MenuKit::cream(.7f));
        return;
    }
    kit.beginArea("buddies", {kListX, kListY}, {kListWide, kListEnd - kListY});
    const ImGuiTextFilter wanted(filter);
    int n = 0;
    const auto square = [&](const std::string& name, const std::string& its) {
        if (!wanted.PassFilter(its.c_str())) return;
        const ImVec2 at{kListX + float(n % 3) * kPitch, kit.areaTop() + float(n / 3) * kPitch};
        n++;
        if (!kit.shows(at.y, kSide)) return;
        ImGui::PushID(name.c_str());
        const bool chosen = kit.zone("buddy", at, {kSide, kSide}, nullptr, HudArt::GunHover, HudArt::SkinEquip);
        ImGui::PopID();
        const float w = kit.warm(), in = 20 - 6 * w + 4 * kit.held();
        const bool is = name == mine;
        art.rect(at, {kSide, kSide}, MenuKit::cream((is ? .22f : .07f) + .09f * w));
        if (name.empty()) {
            const Brush b{kit, art, program.client->art};
            b.ring({at.x + kSide / 2, at.y + kSide / 2}, 22, MenuKit::cream(.45f + .4f * w), 2);
            b.line({{at.x + kSide / 2 - 15, at.y + kSide / 2 + 15}, {at.x + kSide / 2 + 15, at.y + kSide / 2 - 15}}, MenuKit::cream(.45f + .4f * w), 2);
        } else {
            kit.fit(list->picture(name), {at.x + in, at.y + in - 8}, {kSide - 2 * in, kSide - 2 * in});
            kit.middle(HudArt::Regular, 8, {at.x + kSide / 2, at.y + kSide - 13}, kit.shortened(HudArt::Regular, 8, its, kSide - 10), MenuKit::cream(.55f + .4f * w));
        }
        kit.border(at, {kSide, kSide}, MenuKit::cream(is ? 1.f : .16f + .45f * w));
        if (is) art.rect(at, {kSide, 3}, MenuKit::green());
        if (chosen) hangBuddy(weaponName, name);
    };
    square("", "None");
    for (const auto& [name, its] : list->titles) square(name, its);
    kit.endArea(std::max(1.f, float((n + 2) / 3) * kPitch - (kPitch - kSide)));
    if (!n) art.text(HudArt::Regular, 10.5f, {kListX, kListY + 10}, "No buddy with this name.", MenuKit::cream(.6f));

    bool everywhere = true;
    for (const WeaponInfo& w : catalog()) everywhere &= buddyOn(w.name) == mine;
    if (kit.button(everywhere ? "ON ALL WEAPONS" : "PUT ON ALL WEAPONS", {kit.width() - 126 - 260, kListEnd - 52}, {260, 52}, everywhere ? MenuKit::Look::Plain : MenuKit::Look::Main, !everywhere, HudArt::SkinEquip))
        for (const WeaponInfo& w : catalog()) hangBuddy(w.name, mine);
    if (!mine.empty() && !buddies.contains(mine))
        art.text(HudArt::Regular, 9.75f, {kStageX, 978}, buddyFailed.contains(mine) ? "This buddy could not be read. See buddies.log in the data folder." : "Reading it from your VALORANT, only the first time.", MenuKit::cream(.8f));
    else if (!mine.empty() && !buddies[mine]) art.text(HudArt::Regular, 9.75f, {kStageX, 978}, "This buddy could not be opened.", MenuKit::red());
}

void App::collectionSkins() {
    HudArt& art = kit.art;
    const std::string weaponName = shelf.weapon;
    const std::vector<Family> families = familiesOf(skinsOf(weaponName));
    const std::string inUse = skinInUse[weaponName];

    kit.typing(filter, sizeof filter, "Search", {kListX, 191}, {kListWide, 50}, 12, true);
    kit.beginArea("skins", {kListX, kListY}, {kListWide, kListEnd - kListY});
    const ImGuiTextFilter wanted(filter);
    int n = 0;
    const Family* open = &families[0];
    for (const Family& f : families) {
        const bool isOpen = std::any_of(f.looks.begin(), f.looks.end(), [&](const Skin* s) { return colorOf(s) == plainColor(shelf.color); });
        if (isOpen) open = &f;
        const bool passes = std::any_of(f.looks.begin(), f.looks.end(), [&](const Skin* s) { return wanted.PassFilter(s ? s->name.c_str() : "Standard"); });
        if (!passes) continue;
        const ImVec2 at{kListX + float(n % 3) * kPitch, kit.areaTop() + float(n / 3) * kPitch};
        n++;
        if (!kit.shows(at.y, kSide)) continue;
        // the variant in use speaks for its skin
        const auto worn = std::find_if(f.looks.begin(), f.looks.end(), [&](const Skin* s) { return colorOf(s) == plainColor(inUse); });
        const Skin* look = worn != f.looks.end() ? *worn : f.looks[0];
        const std::string its = worn != f.looks.end() ? inUse : colorOf(look);
        ImGui::PushID(f.name.c_str());
        bool over = false;
        if (kit.zone("skin", at, {kSide, kSide}, &over, HudArt::GunHover, HudArt::MenuClick)) shelf.color = its;
        if (over && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !request.reading && its != inUse) {
            say(HudArt::SkinEquip);
            use(weaponName, std::string(its), false);
        }
        ImGui::PopID();
        collectionSquare(at, weaponName, look, isOpen, worn != f.looks.end());
    }
    kit.endArea(std::max(1.f, float((n + 2) / 3) * kPitch - (kPitch - kSide)));
    if (!n) art.text(HudArt::Regular, 10.5f, {kListX, kListY + 10}, "No skin with this name.", MenuKit::cream(.6f));

    // the skin being looked at
    const auto looked = std::find_if(open->looks.begin(), open->looks.end(), [&](const Skin* s) { return colorOf(s) == plainColor(shelf.color); });
    const Skin* skin = looked == open->looks.end() ? open->looks[0] : *looked;
    const std::vector<SkinLevel>& levels = levelsOf(colorOf(open->looks[0]));
    const int level = skin == open->looks[0] ? levelOf(shelf.color) : 0;
    const std::string color = colorOf(skin) + (level ? "#" + std::to_string(level) : "");
    const float stage = kit.width() - kStageEnd - kStageX;
    showSkin(weaponName, color, {kStageX, 262}, {stage, 536});
    art.text(HudArt::Title, 33, {kStageX, 176}, upper(open->name), MenuKit::cream());
    if (skin && skin->name.size() > open->name.size() + 3)
        art.text(HudArt::Medium, 12, {kStageX + 2, 232}, upper(skin->name.substr(open->name.size() + 2, skin->name.size() - open->name.size() - 3)), MenuKit::cream(.6f));

    float below = kStageX;  // where the levels start
    if (open->looks.size() > 1) {
        below += float(open->looks.size()) * 70 + 50;
        constexpr float kSquare = 60, kApart = 10, kTop = 893;
        art.text(HudArt::Medium, 12, {kStageX, 858}, "VARIANTS", MenuKit::cream());
        for (size_t k = 0; k < open->looks.size(); k++) {
            const std::string its = colorOf(open->looks[k]);
            const ImVec2 at{kStageX + float(k) * (kSquare + kApart), kTop};
            ImGui::PushID(int(k));
            if (kit.zone("variant", at, {kSquare, kSquare}, nullptr, HudArt::MenuHover, HudArt::MenuClick)) shelf.color = its;
            ImGui::PopID();
            const bool isIt = its == plainColor(color), isHere = its == plainColor(inUse);
            art.rect(at, {kSquare, kSquare}, MenuKit::cream(.1f));
            const HudImage* square = pictures.square(weaponName, its);
            if (square) art.image(square, {at.x + 4, at.y + 4}, {kSquare - 8, kSquare - 8});
            else kit.fit(pictures.of(weaponName, its), {at.x + 4, at.y + 4}, {kSquare - 8, kSquare - 8});
            kit.border(at, {kSquare, kSquare}, MenuKit::cream(isIt ? 1.f : kit.warm(.2f, .7f)));
            if (isHere) art.rect({at.x, at.y + kSquare + 5}, {kSquare, 3}, MenuKit::green());
        }
    }

    const ImVec2 size{220, 52}, at{kit.width() - 126 - size.x, kListEnd - size.y};
    // the levels of the skin as it comes: the others are only of the last one, as in the game
    if (levels.size() > 1) {
        constexpr float kTop = 893, kTall = 60, kApart = 8;
        const float each = std::min(118.f, (at.x - 24 - below + kApart) / float(levels.size()) - kApart);
        art.text(HudArt::Medium, 12, {below, 858}, "LEVELS", MenuKit::cream());
        for (size_t k = 0; k < levels.size(); k++) {
            const std::string plain = colorOf(open->looks[0]), its = k + 1 < levels.size() ? plain + "#" + std::to_string(k + 1) : plain;
            const ImVec2 p{below + float(k) * (each + kApart), kTop}, s{each, kTall};
            const bool isIt = its == color || (skin != open->looks[0] && k + 1 == levels.size()), had = isIt || k + 1 <= size_t(level ? level : int(levels.size()));
            ImGui::PushID(int(k));
            if (kit.zone("level", p, s, nullptr, HudArt::MenuHover, HudArt::MenuClick)) shelf.color = its;
            ImGui::PopID();
            art.rect(p, s, MenuKit::cream(isIt ? .22f : .06f + .08f * kit.warm()));
            kit.border(p, s, MenuKit::cream(isIt ? 1.f : kit.warm(.2f, .7f)));
            kit.middle(HudArt::Title, 20, {p.x + s.x / 2, p.y + 21}, std::to_string(k + 1), MenuKit::cream(had ? 1.f : .5f));
            const std::string what = k ? wordsOf(levels[k].brings) : "SKIN";
            kit.middle(HudArt::Medium, 8, {p.x + s.x / 2, p.y + 45}, kit.shortened(HudArt::Medium, 8, what, s.x - 8), MenuKit::cream(had ? .8f : .45f));
            if (its == inUse || (k + 1 == levels.size() && !inUse.empty() && inUse != plain && !levelOf(inUse) && skin && plainColor(inUse) == colorOf(skin)))
                art.rect({p.x, p.y + s.y + 5}, {s.x, 3}, MenuKit::green());
        }
    }
    const bool isWorn = color == inUse;
    if (request.reading) {
        kit.button("READING...", at, size, MenuKit::Look::Plain, false);
        std::string step;
        for (const auto& l : reader.log())
            if (const std::string now = screenLogLine(l); !now.empty()) step = now;
        const std::string what = "Reading " + (request.skinName.empty() ? request.weapon : request.skinName) + " from your VALORANT, only the first time.";
        art.text(HudArt::Regular, 9.75f, {kStageX, 978}, what, MenuKit::cream(.8f));
        art.text(HudArt::Regular, 9, {kStageX, 1000}, kit.shortened(HudArt::Regular, 9, step, stage), MenuKit::cream(.5f));
    } else {
        if (kit.button(isWorn ? "EQUIPPED" : "EQUIP", at, size, isWorn ? MenuKit::Look::Plain : MenuKit::Look::Main, !isWorn, HudArt::SkinEquip)) use(weaponName, color, false);
        if (!weaponNotice.empty()) art.text(HudArt::Regular, 9.75f, {kStageX, 978}, weaponNotice, MenuKit::red());
    }
}

// Whose hands hold every weapon and knife, and whose steps are heard.
void App::collectionAgents() {
    HudArt& art = kit.art;
    if (shelf.agent.empty()) shelf.agent = agentInUse;
    showcase.behindWanted.clear();
    const float stage = kit.width() - kStageEnd - kStageX;
    showcase.room.aside = kStageX + stage / 2 - kit.center();
    kit.beginArea("agents", {kListX, 191}, {kListWide, kListEnd - 191});
    int n = 0;
    std::string name;
    for (const Agent& a : agents) {
        const bool isOpen = a.file == shelf.agent;
        if (isOpen) name = a.name;
        const ImVec2 at{kListX + float(n % 3) * kPitch, kit.areaTop() + float(n / 3) * kPitch};
        n++;
        if (!kit.shows(at.y, kSide)) continue;
        if (kit.zone(a.file.c_str(), at, {kSide, kSide}, nullptr, HudArt::AgentHover)) shelf.agent = a.file;
        art.rect(at, {kSide, kSide}, MenuKit::cream((isOpen ? .22f : .07f) + .09f * kit.warm() + .1f * kit.held()));
        kit.fit(art.find("face:" + a.file), {at.x + 3, at.y + 3}, {kSide - 6, kSide - 6});
        kit.border(at, {kSide, kSide}, MenuKit::cream(isOpen ? 1.f : kit.warm(.16f, .6f)));
        if (a.file == agentInUse) art.rect(at, {kSide, 3}, MenuKit::green());
    }
    kit.endArea(std::max(1.f, float((n + 2) / 3) * kPitch - (kPitch - kSide)));
    if (agents.empty())
        kit.paragraph(HudArt::Regular, 10.5f, {kListX, 201}, kListWide, readingHands ? "Reading the agents from your VALORANT."
            : "The agents could not be read. See hands.log in the data folder.", MenuKit::cream(.7f));
    else {
        art.text(HudArt::Title, 33, {kStageX, 176}, upper(name), MenuKit::cream());
        kit.fit(art.find("face:" + shelf.agent), {kStageX, 280}, {stage, 500});
        art.text(HudArt::Regular, 10.5f, {kStageX, 917}, "The hands that hold your weapons, and the sound of your steps.", MenuKit::cream(.6f));
        const bool isWorn = shelf.agent == agentInUse, waits = handsLoad.valid();
        if (kit.button(isWorn ? "EQUIPPED" : waits ? "LOADING..." : "EQUIP", {kit.width() - 126 - 220, kListEnd - 52}, {220, 52},
            isWorn || waits ? MenuKit::Look::Plain : MenuKit::Look::Main, !isWorn && !waits, HudArt::AgentChoose)) useHands(shelf.agent);
    }
}
