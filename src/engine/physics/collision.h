// Collision of the player capsule with triangles, using a grid on the XY plane.
#pragma once
#include <cstdint>
#include <vector>

struct Vec3 { float x = 0, y = 0, z = 0; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

struct Box { Vec3 min, max; };

struct GroundContact {
    float background = 0;
    Vec3 n, point;
    float faceZ = 0;
    bool found = false;
};

// surface: the game's surface type (EAresSurfaceType); plus kClear in the files and in World::add: glass, which one sees through
inline constexpr int kClear = 128;
struct RayHit {
    float t = 1;
    Vec3 n;
    bool found = false;
    int surface = 0;
    int part = -1;  // of the map, when it can move or break
};

// What a ray crosses of one solid, from 0 to 1. A sheet has only one side: it starts and ends at the same
// place.
struct Stretch {
    float in = 0, out = 0;
    Vec3 nIn, nOut;  // both looking out of the solid
    int surface = 0;
    bool sheet = false;
    int part = -1;
};

class World {
public:
    void add(const Box& c, int who = 0, int surface = 0);
    // corners clockwise seen from outside, as in the models of the game
    // part: which one of those that movePart moves; -1: it never does
    void add(const Vec3& a, const Vec3& b, const Vec3& c, int who = 0, int surface = 0, int part = -1);
    void expect(size_t more) { tri_.reserve(tri_.size() + more); }  // before adding many
    void prepare();  // who: 0 blocks everything, 1 only the player (invisible wall), 2 only bullets and sight
    // call after the last add
    GroundContact deeper(Vec3 pes, float radius, float height) const;  // standing capsule
    // t from 0 to 1. Normal: what stops bullets and sight; withInvisible: what stops the player
    RayHit raycast(Vec3 from, Vec3 until, bool withInvisible = false) const;
    // Before prepare: how far a part may go from where its triangles were added
    void reach(int part, const Vec3& move, float turn, const Vec3& hinge);
    void movePart(int part, const Vec3& move, float turn, bool gone);  // turn: around the vertical of its hinge, in radians
    std::vector<Stretch> through(Vec3 from, Vec3 until) const;  // every solid that stops bullets, by the order of its start
    // What hides without stopping anything: smoke. Whoever is inside one, or looks into it, sees only a little way.
    struct Veil { Vec3 center; float radius = 0; };
    std::vector<Veil> veils;
    struct Curtain { Vec3 a, b; float tallA = 0, tallB = 0; };  // from the ground at a to the ground at b, and how high at each end
    std::vector<Curtain> curtains;
    bool sees(Vec3 from, Vec3 until) const;
    bool hides(Vec3 from, Vec3 until) const;  // something that is not glass stands between; the smokes do not count
    size_t triangles() const { return tri_.size(); }
private:

    struct Tri {
        Vec3 a, b, c;
        float zmin, zmax, xmin, xmax, ymin, ymax;
        unsigned char who;
        unsigned char surface;
        unsigned char part = 0;  // plus one
        bool clear = false;
        uint32_t body = 0;  // triangles joined by their corners are one solid
    };

    struct Part {
        Vec3 move, hinge, most;  // most: the whole way
        float c = 1, s = 0;  // of the turn
        bool gone = false, turns = false;
        Vec3 turned(const Vec3& v, float way) const { return turns ? Vec3{v.x * c - v.y * s * way, v.y * c + v.x * s * way, v.z} : v; }
        Vec3 back(const Vec3& p) const { return turned(p - move - hinge, -1) + hinge; }  // from the world to where the triangles were added
        Vec3 now(const Vec3& p) const { return turned(p - hinge, 1) + hinge + move; }
    };

    void joinBodies();
    template <class Visit> void along(const Vec3& from, const Vec3& d, bool withInvisible, float& until, Visit visit) const;

    static constexpr float kCell = 200;
    int cell(float v, float base, int n) const;
    std::vector<Tri> tri_;
    std::vector<Part> parts_{1};  // the first is what never moves
    std::vector<uint32_t> start_, items_;
    float x0_ = 0, y0_ = 0;
    int nx_ = 0, ny_ = 0;
};
