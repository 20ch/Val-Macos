// The main menu with the face of the one of the game: what is always there (the bar, the social panel), what it remembers, and where each thing leads.
// The screens are in client_home, client_lobby, client_match and client_pages.
#include "app/app.h"
#include "app/menu/client/client_parts.h"
#include "engine/core/safe_file.h"
#include "game/skirmish/arenas.h"
#include <algorithm>
#include <map>
#include <cmath>
#include <sstream>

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
        else if (what == "ranked") s >> ranked.played >> ranked.points >> ranked.best >> ranked.level >> ranked.held;
        else if (what == "wins") s >> wins;
        else if (what == "medals") for (long& k : medals) s >> k;
        else if (what == "credits") s >> credits;
        else if (what == "steps") s >> steps;
        else if (what == "shows") s >> showsRank;
        else if (what == "seen") s >> seen;
        else if (what == "closed") s >> closedParty;
        else if (what == "days") s >> day >> week;
        else if (what == "drill") std::getline(s, drill);
        else if (what == "mode") s >> mode, mode = std::clamp(mode, 0, int(Client::kModes.size()) - 1);
        else if (what == "spray") {
            if (size_t k; s >> k && k < kSprays) s >> sprays[k];
        } else if (what == "buddy") {
            if (std::string gun, hangs; s >> gun >> hangs) buddies[gun] = hangs;
        } else if (what == "weekly") for (long& c : counts) s >> c;
        else if (what == "done") for (bool& p : paid) s >> p;
        else if (what == "match" && matches.size() < 50) {
            Match m;
            if (s >> m.when >> m.won >> m.lost >> m.kills >> m.deaths >> m.score >> m.headshots >> m.agent >> m.map >> std::ws && std::getline(s, m.mode)) matches.push_back(m);
        } else if (what == "lasted" && !matches.empty()) s >> matches.back().seconds;
        else if (what == "more" && !matches.empty()) s >> matches.back().assists >> matches.back().defends >> matches.back().change >> matches.back().rank;
        else if (what == "row" && !matches.empty() && matches.back().rows.size() < 20) {
            Match::Row q;
            int who = 0;  // 1: me; 2: with me
            if (s >> who >> q.score >> q.kills >> q.deaths >> q.assists >> q.agent >> std::ws && std::getline(s, q.name)) q.me = who == 1, q.ally = who == 2, matches.back().rows.push_back(q);
        }
    }
    xp = std::max(xp, 0l);
    turnPages();
}

void Profile::save(const std::filesystem::path& file) const {
    std::filesystem::path fresh = file;
    fresh += L".tmp";
    std::ofstream out(fresh, std::ios::trunc);
    out << "name " << name << "\ntag " << tag << "\ncard " << card << "\ntitle " << title << "\nxp " << xp << "\nclosed " << closedParty
        << "\ndays " << day << ' ' << week << "\nmode " << mode << "\ndrill " << drill;
    for (size_t k = 0; k < kSprays; k++) out << "\nspray " << k << ' ' << sprays[k];
    for (const auto& [gun, hangs] : buddies) out << "\nbuddy " << gun << ' ' << hangs;
    out << "\nranked " << ranked.played << ' ' << ranked.points << ' ' << ranked.best << ' ' << ranked.level << ' ' << ranked.held << "\nshows " << showsRank << "\ncredits " << credits << "\nsteps " << steps;
    if (!wins.empty()) out << "\nwins " << wins;
    if (!seen.empty()) out << "\nseen " << seen;
    out << "\nmedals";
    for (long k : medals) out << ' ' << k;
    out << "\nweekly";
    for (long c : counts) out << ' ' << c;
    out << "\ndone";
    for (bool p : paid) out << ' ' << p;
    for (size_t k = 0; k < matches.size() && k < 50; k++) {
        const Match& m = matches[k];
        out << "\nmatch " << m.when << ' ' << m.won << ' ' << m.lost << ' ' << m.kills << ' ' << m.deaths << ' ' << m.score << ' ' << m.headshots << ' ' << m.agent << ' ' << m.map << ' ' << m.mode;
        out << "\nmore " << m.assists << ' ' << m.defends << ' ' << m.change << ' ' << m.rank;
        if (m.seconds) out << "\nlasted " << m.seconds;
        for (const Match::Row& q : m.rows) out << "\nrow " << (q.ally ? 2 : int(q.me)) << ' ' << q.score << ' ' << q.kills << ' ' << q.deaths << ' ' << q.assists << ' ' << (q.agent.empty() ? "-" : q.agent) << ' ' << q.name;
    }
    out << '\n';
    out.close();
    if (out) settleFile(fresh, file);
}

void Profile::turnPages() {
    const long today = long(std::time(nullptr) / 86400), now = (today + 3) / 7;  // weeks start on Monday
    for (size_t k = 0; k < kCounts; k++)
        if (week != now) counts[k] = 0, paid[k] = false;
    if (day != today) steps = 0;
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

void Profile::step(int more) {
    turnPages();
    for (; more > 0 && steps < kCheckpoints * kSteps; more--)
        if (++steps % kSteps == 0) xp += 1000, credits += 150;
}

int Profile::mastery(const std::string& agent) const {
    int played = 0;
    for (const Match& m : matches)
        if (m.agent == agent) played += 1 + m.isWin();
    return played ? 1 + played / 2 : 0;
}

void Profile::remember(Match& m, int bots, bool counts, bool left) {
    const float rounds = float(std::max(m.won + m.lost, 1));
    int place = 0;
    if (m.isDeathmatch()) while (size_t(place) < m.rows.size() && !m.rows[size_t(place)].me) place++;
    const bool win = m.isWin() && !left;  // whoever leaves loses it
    if (counts) m.change = ranked.settle({win, m.won, m.lost, m.kills, m.deaths, place, m.isDeathmatch() ? int(m.rows.size()) : 0, bots});
    if (counts) m.rank = ranked.rank();
    if (counts && win && ranked.isPlaced()) wins += char('a' + ranked.rank());
    if (wins.size() > 400) wins.erase(0, wins.size() - 400);
    medals[MVP] += win && m.isBest();
    medals[Masterful] += m.score >= 300 && !m.isDeathmatch();
    medals[TopFrag] += m.isDeathmatch() ? place == 0 : float(m.kills) >= rounds;
    medals[Clutches] += win && !m.isDeathmatch() && m.won - m.lost <= 2;
    medals[KillsMedal] += m.kills >= 20;
    medals[Assists] += m.assists >= 5;
    medals[Headshots] += m.headshots >= 30;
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
        c.going = Client::Going{L"Ascent", {}, "DRILLS", "A - Main take"};
        c.intro = true;
    }
    if (plays) c.going = Client::Going{L"Ascent", {}, "DRILLS", "", false, 1};
    c.file = (test.on ? test.folder : dataFolder) / L"profile.txt";
    c.me.load(c.file);
}

void App::saveProfile() { program.client->me.save(program.client->file); }

// A match that ends, because it was won, lost or left, goes to the history.
void App::endMatch() {
    if (!hasClient() || level.isMenu) return;
    Client& c = *program.client;
    // what was looked for from the lobby counts for the rank, and not what one opens to train
    const bool defends = c.going && c.going->defends, counts = c.going.has_value();
    const int toWin = c.going ? c.going->rounds : 0;
    c.going.reset();
    const auto score = drill ? drill->score() : std::nullopt;
    Profile& me = c.me;
    me.count(Profile::Abilities, abilitiesUsed);
    me.count(Profile::Damage, damageDealt);
    me.count(Profile::Kills, scoreboard.kills);
    me.medals[Profile::DamageMedal] += damageDealt >= 3000;
    me.xp += scoreboard.kills * 20;
    abilitiesUsed = 0;
    damageDealt = 0;
    if (score && score->first + score->second > 0 && !(brawl && !brawl->ended())) {
        Profile::Match m;
        m.map = textOf(level.name);
        m.mode = upper(drillTitle);
        m.agent = agentInUse;
        std::tie(m.won, m.lost) = *score;
        m.kills = scoreboard.kills;
        m.deaths = deaths;
        const int rounds = m.won + m.lost;
        m.score = m.isDeathmatch() ? scoreboard.kills * 100 : (scoreboard.kills * 205 + m.won * 40) / rounds;
        m.headshots = scoreboard.hits ? 100 * scoreboard.head / scoreboard.hits : 0;
        m.when = long(std::time(nullptr));
        if (brawl) {
            m.seconds = deathmatch ? int(deathmatch->lasted()) : int(matchTime);
            auto table = brawl->table();
            const int shared = deathmatch ? 1 : rounds;  // the score of combat is for each round
            if (!deathmatch) std::stable_sort(table.begin(), table.end(), [](const auto& a, const auto& b) { return a.score > b.score; });
            for (Deathmatch::Standing s : table) {
                s.score /= shared;
                const bool isMe = s.who < 0;
                const AgentBody* a = isMe ? nullptr : botRenderer.agents.at(s.agent);
                m.rows.push_back({isMe ? agentInUse : a ? a->file : "", isMe ? me.name : a ? nameOf(a->file) : "Bot", s.score, s.kills, s.deaths, s.assists, isMe, !isMe && spikeMatch && spikeMatch->isMine(s.who)});
                if (isMe) m.score = s.score, m.assists = s.assists;
            }
            c.summaryTab = 1;
            c.resultSeen = false;
        }
        me.xp += m.xp();
        m.defends = defends;
        me.step(m.isDeathmatch() ? 4 : std::max(1, rounds / 4));
        me.remember(m, std::clamp(int(settings.botsRank), 0, 8), counts, toWin > 0 && std::max(m.won, m.lost) < toWin);
        me.matches.insert(me.matches.begin(), m);
        if (me.matches.size() > 50) me.matches.pop_back();
        c.result = m;
        c.resultAt = -1;
    }
    saveProfile();
}

void App::watchMatch() {
    if (level.isSelect) return stepSelect();
    if (brawl && brawl->finished()) return go(L"Menu");
    if (!hasClient() || !program.client->going || !drill || !drill->over()) return;
    const auto score = drill->score();
    const int rounds = program.client->going->rounds;
    if (score && rounds > 0 && std::max(score->first, score->second) >= rounds) go(L"Menu");
}

void App::sayClient(int sound) {
    if (Client& c = *program.client; size_t(sound) < c.art.sounds.size()) program.menuSound.play(c.art.sounds[size_t(sound)]);
}

// The drill that was chosen, or any of them; or the map, for a deathmatch. A random one is on another map than the last, and each map comes up
// as often as the others, however many drills it has.
std::optional<Client::Going> App::findMatch() {
    Client& c = *program.client;
    const auto draw = [&](const std::vector<std::wstring>& maps) {
        std::vector<std::wstring> others = maps;
        if (others.size() > 1) std::erase(others, c.lastMap);
        return c.lastMap = others[c.rng() % others.size()];
    };
    std::vector<std::wstring> maps;
    if (c.isSkirmish()) {
        for (const Arena& a : kArenas) maps.push_back(a.map);
        return Client::Going{draw(maps), kSkirmish, c.mode().name, "", false, 0, 1};
    }
    if (c.isMatch()) {
        for (const auto& [map, title] : mapNames) maps.push_back(map);
        if (maps.empty()) return std::nullopt;
        return Client::Going{draw(maps), c.isSpikeMatch() ? kSpikeMatch : kDeathmatch, c.mode().name, "", false, 0};
    }
    const SavedDrill* found = nullptr;
    std::map<std::wstring, std::vector<const SavedDrill*>> all;
    for (const auto& [map, title] : mapNames)
        for (const SavedDrill& d : drillsOf(textOf(map))) {
            if (d.spots == 0) continue;
            all[map].push_back(&d);
            if (d.file.filename().string() == c.me.drill) found = &d, maps = {map};
        }
    if (all.empty()) return std::nullopt;
    if (!found) {
        for (const auto& [map, drills] : all) maps.push_back(map);
        const auto& drills = all[draw(maps)];
        found = drills[c.rng() % drills.size()];
    } else c.lastMap = maps[0];
    Client::Going g{c.lastMap, found->file, c.mode().name, found->title, found->defense};
    DrillPlan plan;
    if (loadPlan(plan, found->file)) g.against = std::max(plan.bots().second, 1);
    return g;
}

// From the list of drills: the lobby plays it. An empty file is any of them.
void App::chooseDrill(const std::filesystem::path& file) {
    Client& c = *program.client;
    c.me.drill = file.filename().string();
    saveProfile();
    c.go(Client::Lobby, time);
}

void App::pollSearch() {
    Client& c = *program.client;
    if (!c.searches()) return;
    if (c.found < 0) {
        if (time - c.since < c.lasts) return;
        c.going = findMatch();
        if (!c.going) {
            c.since = -1;
            return;
        }
        c.found = time;
        c.intro = !c.isMatch() || c.isSpikeMatch();  // there are no teams in the others
        sayClient(ClientArt::MatchFound);
        return;
    }
    if (time - c.found < Client::kFoundLasts) return;
    c.since = c.found = -1;
    const Client::Going g = *c.going;
    if (choosesAgent()) go(L"Select");
    else go(g.map, g.drill);
}

void App::startSearch() {
    Client& c = *program.client;
    if (c.searches()) return;
    if (c.mode().place) return go(c.mode().place);
    c.since = time;
    c.found = -1;
    c.lasts = std::uniform_real_distribution<double>(1.5, 3.5)(c.rng);
    sayClient(ClientArt::StartPressed);
}

// Every screen of the client. Esc comes back from what is open, and then to the home.
void App::drawClient() {
    Client& c = *program.client;
    if (mapNames.empty() || time - mapsRead > 2) readMaps();
    if (!test.client.empty()) testClient();
    pollSearch();
    if (program.next) return;
    if (c.result) return c.result->rows.empty() || (!c.result->isDeathmatch() && !c.resultSeen) ? clientResult() : clientSummary();
    ImGui::PushID("client");
    const bool over = c.picks() || c.choosing || c.found >= 0;
    if (over) ImGui::BeginDisabled();
    switch (c.screen) {
    case Client::Lobby: clientLobby(); break;
    case Client::Progression: clientProgression(); break;
    case Client::Agents: clientAgents(); break;
    case Client::Career: clientCareer(); break;
    case Client::Store: clientStore(); break;
    case Client::Custom: clientCustom(); break;
    }
    if (over) ImGui::EndDisabled();
    clientTold();
    if (c.picksCard) clientCards();
    if (c.news) clientNews();
    if (c.choosing) clientModes();
    if (c.found >= 0) clientFound();
    ImGui::PopID();
}

// The cards and the sprays open over the page. False: neither was open.
bool App::closePicker() {
    if (!program.client || !program.client->picks()) return false;
    Client& c = *program.client;
    c.picksCard = c.renames = c.news = false;
    c.picksSpray = -1;
    saveProfile();
    return true;
}

bool App::clientBack() {
    Client& c = *program.client;
    if (c.result) c.result.reset();
    else if (c.choosing) c.choosing = false;
    else if (c.found < 0 && c.searches()) c.since = -1, sayClient(ClientArt::Cancelled);
    else if (c.screen == Client::Custom) c.go(Client::Lobby, time);
    else if (c.screen != Client::Lobby) c.go(Client::Lobby, time);
    else return false;
    return true;
}

// VAL_CLIENT: the screen a test looks at.
void App::testClient() {
    Client& c = *program.client;
    if (test.client == "music") return;  // it goes from page to page: testSound
    const std::string what = std::exchange(test.client, "");
    c.me.name = "Player";
    c.me.tag = "VAL";
    c.me.card = "Tacti_Summit";
    c.me.title = "Peak";
    c.me.xp = 353200;
    c.me.credits = 7405;
    c.me.counts = {200, 98, 18000};
    c.me.paid = {true, false, true};
    c.me.steps = 10;
    c.me.ranked = {Ranked::kPlacements, 472, 540, 480, false};
    c.me.wins = std::string(33, 'i') + "hhh";
    c.me.medals = {4, 2, 5, 1, 14, 7, 13, 5, 15, 0, 10, 0};
    c.screenAt = time - 9;
    if (what == "progression") c.screen = Client::Progression;
    if (what == "agents") c.screen = Client::Agents, c.agent = "Rift";
    if (what == "store") c.screen = Client::Store;
    static constexpr const char* kTabs[]{"career", "rank", "legacy", "maps", "accolades"};
    for (int k = 0; k < 5; k++)
        if (what == kTabs[k]) c.screen = Client::Career, c.tab = k;
    if (what == "modes") c.choosing = true, c.openedAt = time - 9;
    if (what == "deathmatch") c.me.mode = 1;
    if (what == "spike") c.me.mode = 4;
    if (what == "skirmish") c.me.mode = 5;
    if (what == "custom") c.screen = Client::Custom;
    c.picksCard = what == "cards";
    c.news = what == "news";
    if (what == "collection" || what == "sprays") page = CollectionPage;
    if (what == "sprays") c.picksSpray = 1;
    if (what == "search") c.since = time - 325, c.lasts = 9e9;
    if (what == "found") c.since = time, c.lasts = 1.5;
    if (what == "victory" || what == "defeat") c.result = Profile::Match{"Ascent", "A - MAIN TAKE", "Wushu", what == "victory" ? 13 : 11, what == "victory" ? 11 : 13, 18, 6, 364, 31, 0, 900, 4, false, what == "victory" ? 23 : -18, 7};
    if (what.starts_with("summary")) {
        static const std::array<const char*, 14> kWho{"Pandemic", "Wraith", "Phoenix", "Wushu", "Killjoy", "Hunter", "Sarge", "Breach", "Vampire", "Thorne", "Clay", "Stealth", "Rift", "Gumshoe"};
        Profile::Match m{"Ascent", "DEATHMATCH", "Pandemic", 40, 31, 40, 22, 11434, 34, 1761580000};
        m.seconds = 489;
        for (int k = 0; k < 14; k++) m.rows.push_back({kWho[size_t(k)], k ? nameOf(kWho[size_t(k)]) : c.me.name, 11434 - k * 760, 40 - k * 2 - (k > 0) * 7, 12 + k, k % 4, k == 0});
        m.change = 23, m.rank = 7;
        c.result = m;
        c.summaryTab = what == "summary0" ? 0 : what == "summary2" ? 2 : 1;
    }
    if (what == "teams") {
        static const std::array<const char*, 10> kWho{"Wushu", "Wraith", "Killjoy", "Hunter", "Clay", "Sarge", "Breach", "Vampire", "Thorne", "Rift"};
        Profile::Match m{"Duality", "SPIKE 5V5", "Wushu", 13, 9, 24, 14, 268, 31, 1761580000, 1720, 5};
        for (int k = 0; k < 10; k++) m.rows.push_back({kWho[size_t(k)], k ? nameOf(kWho[size_t(k)]) : c.me.name, 268 - k * 19, 24 - k * 2, 14 + k % 4, 5 + k % 4, k == 0, k % 2 == 0 && k > 0});
        m.change = 21, m.rank = 7;
        c.result = m;
        c.resultSeen = true;
    }
    static constexpr std::pair<const char*, const char*> kPlayed[]{{"Triad", "Clay"}, {"Infinity", "Clay"}, {"Duality", "Sprinter"}, {"Jam", "Gumshoe"}, {"Ascent", "Sprinter"}, {"Juliett", "Vampire"}};
    for (int k = 0; k < 24; k++)
        c.me.matches.push_back({kPlayed[k % 6].first, k % 2 ? "B - MAIN TAKE" : "A - SITE EXECUTE", kPlayed[(k * 5 + k / 6) % 6].second, k % 3 ? 13 : 7, k % 3 ? 5 + k % 7 : 13, 14 + k % 9, 9 + k % 6, 190 + (k * 37) % 200, 22 + k, long(std::time(nullptr)) - k * 40000, 900, 4, k % 4 < 2, k % 3 ? 21 - k % 5 : -17 - k % 4, 7});
}
