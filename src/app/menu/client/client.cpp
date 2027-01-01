// The main menu with the face of the one of the game: what is always there (the bar, the social panel), what it remembers, and where each thing leads.
// The screens are in client_home, client_lobby, client_match and client_pages.
#include "app/app.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cmath>
#include <sstream>

const std::vector<Queue> Client::kQueues{
    {"unrated", "UNRATED", "Any drill of the map, first to 13.", "mode:unrated", 13, "30-40 MINS"},
    {"competitive", "COMPETITIVE", "Take a site or mid, first to 13.", "mode:unrated", 13, "30-40 MINS"},
    {"swiftplay", "SWIFTPLAY", "Execute on a site, first to 5.", "mode:swiftplay", 5, "10-15 MINS"},
    {"spikerush", "SPIKE RUSH", "The spike is planted: hold it. First to 4.", "mode:spikerush", 4, "8-12 MINS"},
    {"deathmatch", "DEATHMATCH", "Close angles and many enemies, first to 7.", "mode:deathmatch", 7, "7-9 MINS"},
    {"teamdeathmatch", "TEAM DEATHMATCH", "Half of the map in one go, first to 5.", "mode:teamdeathmatch", 5, "10-15 MINS"},
    {"premier", "PREMIER", "Against snipers, first to 7.", "mode:premier", 7, "15-20 MINS"},
    {"escalation", "PISTOL ROUND", "Only pistols on the other side, first to 7.", "mode:escalation", 7, "10-12 MINS"},
    {"range", "THE RANGE", "Five still targets, to try weapons and skins.", "mode:range", 0, "ANY TIME"},
    {"rhythm", "RHYTHM", "Shoot the orbs of a song.", "mode:spikerush", 0, "ONE SONG"},
    {"custom", "CUSTOM GAME", "Choose the map, the side and the drill.", "mode:custom", 0, "ANY TIME"}};

const std::vector<Friend> Client::kFriends{{"SAGE BOT", "PowerFantasySage", "Techie", "Thorne", 325, 19}, {"OMEN BOT", "Woah", "Ballistic", "Wraith", 87, 19},
    {"JETT BOT", "Jett2", "Deadeye", "Wushu", 204, 24}, {"REYNA BOT", "LosMuertos", "Champion", "Vampire", 156, 22}};

void Profile::load(const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream s(line);
        std::string what;
        s >> what >> std::ws;
        if (what == "name") std::getline(s, name);
        else if (what == "tag") std::getline(s, tag);
        else if (what == "card") std::getline(s, card);
        else if (what == "title") std::getline(s, title);
        else if (what == "xp") s >> xp;
        else if (what == "live") s >> liveHome;
        else if (what == "closed") s >> closedParty;
        else if (what == "days") s >> day >> week;
        else if (what == "party") {
            party.clear();
            for (int k; s >> k && party.size() < 4;)
                if (k >= 0 && k < int(Client::kFriends.size()) && std::find(party.begin(), party.end(), k) == party.end()) party.push_back(k);
        } else if (what == "counts") for (long& c : counts) s >> c;
        else if (what == "paid") for (bool& p : paid) s >> p;
        else if (what == "match" && matches.size() < 50) {
            Match m;
            if (s >> m.when >> m.won >> m.lost >> m.kills >> m.deaths >> m.score >> m.headshots >> m.agent >> m.map >> std::ws && std::getline(s, m.mode)) matches.push_back(m);
        }
    }
    xp = std::max(xp, 0l);
    turnPages();
}

void Profile::save(const std::filesystem::path& file) const {
    std::filesystem::path fresh = file;
    fresh += L".tmp";
    std::ofstream out(fresh, std::ios::trunc);
    out << "name " << name << "\ntag " << tag << "\ncard " << card << "\ntitle " << title << "\nxp " << xp << "\nlive " << liveHome << "\nclosed " << closedParty
        << "\ndays " << day << ' ' << week << "\nparty";
    for (int k : party) out << ' ' << k;
    out << "\ncounts";
    for (long c : counts) out << ' ' << c;
    out << "\npaid";
    for (bool p : paid) out << ' ' << p;
    for (size_t k = 0; k < matches.size() && k < 50; k++) {
        const Match& m = matches[k];
        out << "\nmatch " << m.when << ' ' << m.won << ' ' << m.lost << ' ' << m.kills << ' ' << m.deaths << ' ' << m.score << ' ' << m.headshots << ' ' << m.agent << ' ' << m.map << ' ' << m.mode;
    }
    out << '\n';
    out.close();
    if (out) settleFile(fresh, file);
}

void Profile::turnPages() {
    const long today = long(std::time(nullptr) / 86400), now = (today + 3) / 7;  // weeks start on Monday
    for (size_t k = 0; k < kCounts; k++)
        if (kMissions[k].weekly ? week != now : day != today) counts[k] = 0, paid[k] = false;
    day = today;
    week = now;
}

void Profile::count(Count what, long more) {
    turnPages();
    counts[what] += more;
    if (counts[what] < kMissions[what].goal || paid[what]) return;
    paid[what] = true;
    xp += kMissions[what].xp;
}

bool App::hasClient() const { return program.client && program.client->art.ready() && gameHud.art.ready(); }

// Read once, and kept while the program is open. The menus work without it, with the plain face.
void App::startClient() {
    const bool plays = test.client == "match";  // a whole one, that the first round decides
    if (plays) test.client.clear();
    if (program.client) return;
    program.client = std::make_unique<Client>();
    Client& c = *program.client;
    const auto pack = dataFolder / L"Client.hud";
    std::string error;
    if (isCurrent(pack, ClientArt::kVersion)) c.art.read(renderer.dev(), pack, error);
    if (test.client == "vs") {
        c.going = Client::Going{L"Ascent", {}, "COMPETITIVE", "", true, 13};
        c.intro = true;
    }
    if (plays) c.going = Client::Going{L"Ascent", {}, "SWIFTPLAY", "", false, 1};
    c.file = (test.on ? test.folder : dataFolder) / L"profile.txt";
    c.me.load(c.file);
}

void App::saveProfile() { program.client->me.save(program.client->file); }

// A match that ends, because it was won, lost or left, goes to the history.
void App::endMatch() {
    if (!hasClient() || level.isMenu) return;
    Client& c = *program.client;
    const auto going = std::exchange(c.going, std::nullopt);
    const auto score = drill ? drill->score() : std::nullopt;
    Profile& me = c.me;
    me.count(Profile::Abilities, abilitiesUsed);
    me.count(Profile::Damage, damageDealt);
    me.count(Profile::Headshots, scoreboard.headshotKills);
    me.count(Profile::Purchases, gunsBought);
    me.xp += scoreboard.kills * 20;
    abilitiesUsed = gunsBought = 0;
    damageDealt = 0;
    if (score && score->first + score->second > 0) {
        Profile::Match m;
        m.map = textOf(level.name);
        m.mode = going ? going->mode : "CUSTOM GAME";
        m.agent = agentInUse;
        std::tie(m.won, m.lost) = *score;
        m.kills = scoreboard.kills;
        m.deaths = deaths;
        const int rounds = m.won + m.lost;
        m.score = (scoreboard.kills * 205 + m.won * 40) / rounds;
        m.headshots = scoreboard.hits ? 100 * scoreboard.head / scoreboard.hits : 0;
        m.when = long(std::time(nullptr));
        me.xp += rounds * 100;
        me.count(Profile::Games, 1);
        me.matches.insert(me.matches.begin(), m);
        if (me.matches.size() > 50) me.matches.pop_back();
        c.result = m;
        c.resultAt = -1;
    }
    saveProfile();
}

// The queue decides how many rounds win the match.
void App::watchMatch() {
    if (!hasClient() || !program.client->going || !drill || !drill->over()) return;
    const auto score = drill->score();
    const int rounds = program.client->going->rounds;
    if (score && rounds > 0 && std::max(score->first, score->second) >= rounds) go(L"Menu");
}

void App::sayClient(int sound) {
    if (Client& c = *program.client; size_t(sound) < c.art.sounds.size()) program.menuSound.play(c.art.sounds[size_t(sound)]);
}

// What a queue has to offer: one of its drills, chosen when the match is found.
std::optional<Client::Going> App::findMatch(const Queue& q) {
    const std::string id = q.id;
    if (id == "range" || id == "rhythm") return Client::Going{id == "range" ? L"Skins" : L"Rhythm", {}, q.name, "", false, 0};
    const auto fits = [&](const SavedDrill& d) {
        const auto says = [&](const char* word) { return d.name.find(word) != std::string::npos; };
        if (d.defense || d.spots == 0) return id == "unrated" && d.defense && d.spots > 0;
        if (id == "unrated") return true;
        if (id == "swiftplay") return says("execute");
        if (id == "spikerush") return says("plant");
        if (id == "deathmatch") return says("Close");
        if (id == "teamdeathmatch") return d.site.empty();
        if (id == "premier") return says("Operators");
        if (id == "escalation") return says("Pistol");
        return !d.site.empty() && !says("plant") && !says("Close") && !says("Operators") && !says("Pistol");
    };
    std::vector<std::pair<std::wstring, const SavedDrill*>> all, good;
    for (const auto& [map, title] : mapNames)
        for (const SavedDrill& d : drillsOf(textOf(map))) {
            if (d.spots > 0) all.emplace_back(map, &d);
            if (fits(d)) good.emplace_back(map, &d);
        }
    if (good.empty()) good = all;
    if (good.empty()) return std::nullopt;
    const auto& [map, d] = good[program.client->rng() % good.size()];
    return Client::Going{map, d->file, q.name, d->title, d->defense, q.rounds};
}

void App::pollSearch() {
    Client& c = *program.client;
    if (!c.searches()) return;
    if (c.found < 0) {
        if (time - c.since < c.lasts) return;
        c.going = findMatch(c.chosen());
        if (!c.going) {
            c.since = -1;
            return;
        }
        c.found = time;
        c.intro = !c.going->drill.empty();
        sayClient(ClientArt::MatchFound);
        return;
    }
    if (time - c.found < 2.2) return;
    c.since = c.found = -1;
    const Client::Going g = *c.going;
    if (g.rounds == 0) c.going.reset();
    go(g.map, g.drill);
}

void App::startSearch() {
    Client& c = *program.client;
    if (c.searches()) return;
    if (std::string(c.chosen().id) == "custom") return c.go(Client::Custom, time);
    c.since = time;
    c.found = -1;
    c.lasts = c.chosen().rounds ? std::uniform_real_distribution<double>(2.5, 6)(c.rng) : .4;
    sayClient(ClientArt::StartPressed);
}

// The bar of the top. current: the tab that is lit; -1: none
void App::clientBar(int current) {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    const float wide = kit.width(), m = kit.center() - 27;  // the game leaves it a little to the left
    b.shade({0, 0}, {wide, 52}, hex(0x2C3350, .78f), hex(0x3E4468, .42f));
    art.rect({0, 51}, {wide, 1}, hex(0xFFFFFF, .7f));

    // the button to play, over the line
    const bool plays = kit.zone("play", {m - 120, 0}, {240, 52}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
    const float w = kit.warm();
    b.fill({{m - 170, 0}, {m + 170, 0}, {m + 119, 52}, {m - 119, 52}}, hex(0xE4E4EE, .9f + .1f * w));
    b.line({{m - 176, 0}, {m - 124, 52}}, hex(0xFFFFFF, .9f), 1.8f);
    b.line({{m + 176, 0}, {m + 124, 52}}, hex(0xFFFFFF, .9f), 1.8f);
    b.label(HudArt::Bold, 17.5f, {m, 25}, "PLAY", hex(0x2B2E3A), Brush::Middle, 2.5f);
    b.diamond({m, 51}, 4, hex(0xFFFFFF));
    if (plays) page = MatchPage, c.go(Client::Lobby, time);

    struct Tab { const char* name; float x; };
    static constexpr Tab kTabs[]{{"HOME", -400}, {"COLLECTION", -251}, {"CAREER", 249}, {"STORE", 399}};
    for (int k = 0; k < 4; k++) {
        const float x = m + kTabs[k].x;
        const bool clicked = kit.zone(kTabs[k].name, {x - 62, 0}, {124, 52}, nullptr, HudArt::MenuHover, HudArt::MenuClick);
        b.label(HudArt::Medium, 12, {x, 25.5f}, kTabs[k].name, k == current ? hex(0xF2EDB0) : hex(0xE6E4F2, .78f + .22f * kit.warm()), Brush::Middle, 1.9f);
        b.diamond({x, 51}, 4 + 1.5f * kit.warm(), hex(0xFFFFFF));
        if (!clicked) continue;
        if (k == 1) {
            page = CollectionPage;
            shelf = {};
        } else {
            page = MatchPage;
            c.go(k == 0 ? Client::Home : k == 2 ? Client::Career : Client::Store, time);
        }
    }

    // the logo and the lines next to it open the settings
    if (kit.zone("logo", {8, 4}, {80, 46})) page = GeneralPage;
    const float lit = kit.warm(.9f, 1);
    b.picture("logo_outline", {15, 12}, {32, 32}, hex(0xFFFFFF, lit));
    art.rect({59, 23}, {20, 2}, hex(0xFFFFFF, lit));
    art.rect({59, 30}, {14 + 6 * kit.warm(), 2}, hex(0xFFFFFF, lit));

    // what is left to do today and this week
    int left[2]{}, all[2]{};
    for (size_t k = 0; k < Profile::kCounts; k++) {
        const bool weekly = Profile::kMissions[k].weekly;
        all[weekly]++;
        left[weekly] += c.me.paid[k];
    }
    for (int k = 0; k < 2; k++) {
        const float y = 15.5f + 21 * float(k);
        b.picture(k ? "icon:weekly" : "icon:clock", {256, y - 8}, {16, 16}, hex(0xFFFFFF, .95f));
        b.label(HudArt::Medium, 11.5f, {279, y}, std::to_string(left[k]) + " / " + std::to_string(all[k]), hex(0xFFFFFF, .95f), Brush::Left, .5f);
    }
    const float parts[2]{float(left[0]) / float(all[0]), float(c.me.xp % Profile::kLevel) / float(Profile::kLevel)};
    for (int k = 0; k < 2; k++) {
        const ImVec2 at{347 + 50 * float(k), 26};
        b.ring(at, 15, hex(0xC9C9DA, .75f), 2);
        b.ring(at, 15, hex(0x6FE3C6), 2.4f, 0, parts[k]);
        b.picture(k ? "mode:spikerush" : "icon:daily", {at.x - 10, at.y - 10}, {20, 20}, hex(0xFFFFFF, .95f));
    }
    const float money = m + 520;
    for (int k = 0; k < 2; k++) {
        const float x = money + 73 * float(k);
        b.ring({x, 25.5f}, 9, hex(0xE6E4F2, .7f), 1.2f);
        if (k) b.label(HudArt::Bold, 8.5f, {x, 25.5f}, "R", hex(0xE6E4F2, .9f), Brush::Middle);
        else b.picture("logo", {x - 9.5f, 16}, {19, 19}, hex(0xE6E4F2, .9f));
        b.label(HudArt::Medium, 14, {x + 14, 25.5f}, std::to_string(k ? 10 * (c.me.level() - 1) : 0), hex(0xE6E4F2, .95f));
    }
}

// Who is there: the player, the bots of the party and the ones that wait.
void App::clientSocial() {
    Client& c = *program.client;
    const Brush b{kit, kit.art, c.art};
    HudArt& art = kit.art;
    constexpr float kWide = 257;
    const float x = kit.width() - kWide;
    b.glass({x, 0}, {kWide, 1080}, hex(0x3B404D, .86f));
    b.shade({x, 52}, {kWide, 1028}, hex(0x2A2E38, 0), hex(0x2A2E38, .55f));
    art.rect({x, 0}, {kWide, 51}, hex(0x3A3F4E, .8f));
    art.rect({x, 51}, {kWide, 1}, hex(0xFFFFFF, .7f));
    if (kit.zone("social", {x, 0}, {kWide, 51})) c.social = false;
    b.picture("icon:friends", {x + 15, 14}, {24, 24}, hex(0xFFFFFF, .95f));
    b.label(HudArt::Medium, 13, {x + 63, 26}, "SOCIAL", hex(0xE6E4F2, .9f), Brush::Left, 1.3f);

    float y = 53;
    const std::string doing = c.searches() ? "In Queue (" : "In Party (";
    std::string mode = c.chosen().name;
    for (size_t k = 1; k < mode.size(); k++)
        if (mode[k - 1] != ' ') mode[k] = char(std::tolower(static_cast<unsigned char>(mode[k])));
    const auto person = [&](const std::string& name, const std::string& card, const std::string& status, bool isMe, bool leads, bool here) {
        art.rect({x, y}, {kWide - 5, 53}, hex(0x626675, .75f));
        art.rect({x, y}, {55, 53}, hex(0x8A8E99, .8f));
        const float light = here ? 1.f : .5f;
        b.picture("card:" + card + ":S", {x + 5, y + 4}, {45, 45}, {light, light, light});
        if (leads) b.picture("icon:leader", {x + 4, y + 3}, {15, 15});
        b.disc({x + 49, y + 38}, 5.2f, hex(0x3B404D));
        b.disc({x + 49, y + 38}, 4.2f, here ? hex(0x5FC9B1) : hex(0x8A8E99));
        b.label(HudArt::Medium, 11.5f, {x + 60, y + 20}, kit.shortened(HudArt::Medium, 11.5f, name, 180), isMe ? hex(0xF2EDB0) : hex(0xFFFFFF));
        b.label(HudArt::Medium, 8.8f, {x + 60, y + 37}, status, here ? hex(0x62C2AD) : hex(0xA0A4B0));
        y += 55;
    };
    if (kit.zone("me", {x, y}, {kWide, 53})) c.picksCard = true;
    person(c.me.name, c.me.card, doing + mode + ")", true, true, true);
    for (int k : std::vector<int>(c.me.party)) {
        ImGui::PushID(k);
        const bool leaves = kit.zone("member", {x, y}, {kWide, 53});
        const Friend& f = Client::kFriends[size_t(k)];
        person(f.name, f.card, doing + mode + ")", false, false, true);
        if (kit.warm() > .3f) b.picture("icon:close", {x + kWide - 34, y - 40}, {18, 18}, hex(0xFFFFFF, kit.warm()));
        ImGui::PopID();
        if (!leaves) continue;
        std::erase(c.me.party, k);
        saveProfile();
    }
    const auto head = [&](const char* name, int many, bool open) {
        art.rect({x, y}, {kWide - 5, 39}, hex(0x2B2F38, .95f));
        b.label(HudArt::Medium, 10.5f, {x + 24, y + 20}, std::to_string(many), hex(0xFFFFFF));
        b.label(HudArt::Medium, 10.8f, {x + 64, y + 20}, name, hex(0xD5D6DE, .9f), Brush::Left, 1.6f);
        const float d = open ? -4.f : 4.f;
        b.line({{x + 222, y + 20 - d}, {x + 229, y + 20 + d}, {x + 236, y + 20 - d}}, hex(0xFFFFFF), 2.4f);
        y += 40;
    };
    std::vector<int> waits;
    for (int k = 0; k < int(Client::kFriends.size()); k++)
        if (std::find(c.me.party.begin(), c.me.party.end(), k) == c.me.party.end()) waits.push_back(k);
    head("FRIENDS", int(waits.size()), !waits.empty());
    for (int k : waits) {
        ImGui::PushID(100 + k);
        const bool comes = kit.zone("waits", {x, y}, {kWide, 53});
        const Friend& f = Client::kFriends[size_t(k)];
        person(f.name, f.card, "Available - click to invite", false, false, true);
        ImGui::PopID();
        if (!comes || c.me.party.size() >= 4) continue;
        c.me.party.push_back(k);
        saveProfile();
        sayClient(ClientArt::PartyOpens);
    }
    head("OFFLINE", 0, false);
    art.rect({x + kWide - 4, 53}, {3, 985}, hex(0xFFFFFF, .28f));
    art.rect({x, 1038}, {kWide, 42}, hex(0x2B2F38, .95f));
    b.picture("icon:addfriend", {x + 53, 1048}, {22, 22}, hex(0xFFFFFF, .9f));
    b.picture("icon:search", {x + 176, 1047}, {24, 24}, hex(0xFFFFFF, .9f));
}

// Every screen of the client. Esc comes back from what is open, and then to the home.
void App::drawClient() {
    Client& c = *program.client;
    if (mapNames.empty() || time - mapsRead > 2) readMaps();
    if (!test.client.empty()) testClient();
    pollSearch();
    if (program.next) return;
    if (c.result) return clientResult();
    ImGui::PushID("client");
    const bool over = c.choosing || c.picksCard;
    if (over) ImGui::BeginDisabled();
    switch (c.screen) {
    case Client::Home: clientHome(); break;
    case Client::Lobby: clientLobby(); break;
    case Client::Agents: clientAgents(); break;
    case Client::Career: clientCareer(); break;
    case Client::Store: clientStore(); break;
    case Client::Custom: clientCustom(); break;
    }
    if (over) ImGui::EndDisabled();
    if (c.choosing) clientQueues();
    if (c.picksCard) clientCards();
    if (c.found >= 0) clientFound();
    ImGui::PopID();
}

bool App::clientBack() {
    Client& c = *program.client;
    if (c.result) c.result.reset();
    else if (c.picksCard) c.picksCard = false;
    else if (c.choosing) c.choosing = false;
    else if (c.found < 0 && c.searches()) c.since = -1, sayClient(ClientArt::Cancelled);
    else if (c.screen == Client::Custom) c.go(Client::Lobby, time);
    else if (c.screen != Client::Home) c.go(Client::Home, time);
    else return false;
    return true;
}

// VAL_CLIENT: the screen a test looks at.
void App::testClient() {
    Client& c = *program.client;
    const std::string what = std::exchange(test.client, "");
    c.me.name = "Player";
    c.me.tag = "VAL";
    c.me.card = "PowerFantasyPhoenix";
    c.me.title = "Deadeye";
    c.me.xp = 14200;
    c.me.counts = {44, 4652, 1, 0, 0};
    c.screenAt = time - 9;
    if (what == "lobby" || what == "queue" || what == "search" || what == "found") c.screen = Client::Lobby;
    if (what == "agents") c.screen = Client::Agents;
    if (what == "career" || what == "store") c.screen = what == "store" ? Client::Store : Client::Career;
    if (what == "custom") c.screen = Client::Custom;
    c.me.liveHome = what == "live";
    c.choosing = what == "queue";
    c.picksCard = what == "cards";
    if (what == "queue") c.queue = 0, c.openedAt = time - 9;
    if (what == "search") c.since = time - 325, c.lasts = 9e9;
    if (what == "found") c.since = time, c.lasts = 0;
    if (what == "victory" || what == "defeat") c.result = Profile::Match{"Ascent", "COMPETITIVE", "Wushu", what == "victory" ? 13 : 11, what == "victory" ? 11 : 13, 18, 6, 364, 31, 0};
    for (int k = 0; k < 6; k++)
        c.me.matches.push_back({"Ascent", Client::kQueues[size_t(k)].name, "Wushu", k % 3 ? 13 : 7, k % 3 ? 5 + k : 13, 14 + k * 2, 9 + k, 190 + k * 17, 22 + k * 3, long(std::time(nullptr)) - k * 40000});
}
