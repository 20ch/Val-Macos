// The doors, the glass and the plates of a map: what opens with a switch, alone or when its target breaks, and what breaks. Each round starts
// with them as the game leaves them. Only rules and collision: whoever draws and plays reads the places and the news.
#pragma once
#include "engine/assets/map_file.h"
#include <vector>

class MapParts {
public:
    enum What { Starts, Arrives, Breaks };

    struct News {
        What what;
        int part;
        bool opening = true;
    };

    struct State {
        float open = 1, life = 0, wait = 0;  // open: 0 as in the file, 1 at the other end; wait: seconds until the switch works
        float lever = 0;  // of the switches, from 0 to 1
        float alone = 0;  // seconds until it closes alone
        bool opening = true, gone = false, pulled = false;
    };

    struct Hand {
        int part = -1, which = 0;  // one of the switches of the part
        explicit operator bool() const { return part >= 0; }
    };

    void init(MapCpu& map);
    void reset();
    void step(float dt, const Vec3& feet, float radius, float height);  // the player
    Hand atHand(const Vec3& eye) const;  // the switch at hand
    void use(int part);
    void damage(int part, float amount);
    Vec3 moved(int part) const;
    float turned(int part) const;
    Box box(int part) const;  // where it is now, with some room
    bool broken(int part) const { return states_[size_t(part)].gone; }
    float lever(int part) const { return states_[size_t(part)].lever; }
    Vec3 glow(int part) const;  // of what shows its life
    Vec3 lamp(int part) const;  // of the switch: green when it works
    float wait(int part) const { return states_[size_t(part)].wait; }
    size_t count() const { return states_.size(); }
    std::vector<News> takeNews() { return std::exchange(news_, {}); }
private:
    void place(size_t k);
    void go(size_t k, bool opening);
    bool inZone(const PartCpu& p, const Vec3& feet, float radius, float height) const;
    MapCpu* map_ = nullptr;
    std::vector<State> states_;
    std::vector<News> news_;
};
