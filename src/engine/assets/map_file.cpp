#include "engine/core/file_reader.h"
#include "engine/render/model.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace {
    void readParts(FileReader& l, MapCpu& m) {
        m.parts.resize(l.count(76));
        for (size_t k = 0; k < m.parts.size(); k++) {
            PartCpu& p = m.parts[k];
            p.name = l.text();
            p.opens = l.one<Vec3>();
            p.turn = l.one<float>();
            p.hinge = l.one<Vec3>();
            p.pace = l.one<int>();
            p.beginsAt = l.one<float>();
            for (float* v : {&p.openTime, &p.closeTime, &p.wait, &p.life}) *v = l.one<float>();
            p.touch = l.one<int>() != 0;
            p.door = l.one<int>() != 0;
            p.zoneAt = l.one<Vec3>();
            p.zoneHalf = l.one<Vec3>();
            p.zoneYaw = l.one<float>();
            p.out = l.one<Vec3>();
            p.delay = l.one<float>();
            p.starter = l.one<int>();
            if (p.starter >= int(m.parts.size())) throw std::runtime_error("bad starter of a part");
            const auto pieceAt = [&](int i, int least) {
                if (i < least || i >= int(m.pieces.size())) throw std::runtime_error("bad piece of a part");
                return i;
            };
            p.switches.resize(l.count(104));
            for (PartCpu::Switch& q : p.switches) {
                l.copy(q.at, 64);
                q.place = {q.at[12], q.at[13], q.at[14]};
                q.lamp = pieceAt(l.one<int>(), -1);
                q.lever = pieceAt(l.one<int>(), -1);
                q.pivot = l.one<Vec3>();
                q.axis = l.one<Vec3>();
                q.turn = l.one<float>();
                q.time = l.one<float>();
            }
            l.copy(p.at, 64);
            for (std::string* s : {&p.effect, &p.breaks, &p.opening, &p.opened, &p.closing, &p.closed}) *s = l.text();
            p.pieces.resize(l.count(8));
            for (PartCpu::Piece& i : p.pieces) {
                i.index = pieceAt(l.one<int>(), 0);
                i.showsLife = l.one<int>() != 0;
            }
            std::vector<std::array<Vec3, 3>> faces(l.count(38));
            if (faces.empty() || m.parts.size() > 200) throw std::runtime_error("bad part of the map");
            l.copy(faces.data(), faces.size() * 36);
            p.box = {faces[0][0], faces[0][0]};
            for (const auto& f : faces) {
                const int who = l.one<unsigned char>(), surface = l.one<unsigned char>();
                m.collision.add(f[0], f[1], f[2], who, surface, int(k));
                for (const Vec3& v : f) {
                    p.box.min = {std::min(p.box.min.x, v.x), std::min(p.box.min.y, v.y), std::min(p.box.min.z, v.z)};
                    p.box.max = {std::max(p.box.max.x, v.x), std::max(p.box.max.y, v.y), std::max(p.box.max.z, v.z)};
                }
            }
        }
        for (size_t k = 0; k < m.parts.size(); k++) m.collision.reach(int(k), m.parts[k].opens, m.parts[k].turn, m.parts[k].hinge);
        // the events come with the volume of each voice after them, so they are read one by one
        const size_t sounds = l.count(8);
        for (size_t k = 0; k < sounds; k++) {
            PartSound s;
            s.event = readEvent(l);
            s.curves.assign(s.event.voices.size(), std::vector<float>(41));
            for (auto& c : s.curves) l.copy(c.data(), 164);
            m.partSounds.push_back(std::move(s));
        }
        m.ropes.resize(l.count(92));
        for (RopeCpu& r : m.ropes) {
            l.copy(r.box, 64);
            r.half = l.one<Vec3>();
            r.run = l.one<float>();
            r.walk = l.one<float>();
            r.carries = l.one<int>() != 0;
            r.way.resize(l.count(12));
            if (r.way.size() < 2) throw std::runtime_error("bad rope");
            l.copy(r.way.data(), r.way.size() * 12);
            r.lengths.resize(r.way.size());
            for (size_t i = 1; i < r.way.size(); i++) {
                const Vec3 d = r.way[i] - r.way[i - 1];
                r.lengths[i] = r.lengths[i - 1] + std::sqrt(dot(d, d));
            }
        }
        m.portals.resize(l.count(44));
        for (PortalCpu& p : m.portals) {
            p.at = l.one<Vec3>();
            p.yaw = l.one<float>();
            p.half = l.one<Vec3>();
            p.to = l.one<Vec3>();
            p.toYaw = l.one<float>();
        }
        m.lasting.resize(l.count(68));
        for (MapCpu::Lasting& e : m.lasting) {
            e.effect = l.text();
            l.copy(e.at, 64);
        }
    }
}

bool loadMap(const std::wstring& file, MapCpu& m, std::string& error) try {
    FileReader l;
    if (!readWhole(file, l.b)) {
        error = "could not open the map file";
        return false;
    }
    char mark[4];
    l.copy(mark, 4);
    if (std::memcmp(mark, kMapVersion, 4)) {
        error = "map file from another version; convert it again";
        return false;
    }
    m.sun = l.one<Vec3>();
    m.sunColor = l.one<Vec3>();
    m.indirectLight = l.one<Vec3>();
    l.copy(m.fog, 48);
    m.reflection.resize(l.count(4));
    for (size_t k = 0; k < m.reflection.size(); k++) {
        auto& q = m.reflection[k];
        q.resize(l.count(2));
        if (k > 7 || q.size() != (size_t(128) >> k) * (size_t(128) >> k) * 24)
            throw std::runtime_error("bad reflection");
        l.copy(q.data(), q.size() * 2);
    }
    m.spawnPoints.resize(l.count(16));
    for (auto& i : m.spawnPoints) {
        i.pos = l.one<Vec3>();
        i.yaw = l.one<float>();
    }
    readMaterials(l, m.textures, m.materials);
    for (auto& a : m.materials) l.copy(a.x, 80);
    const int nt = int(m.textures.size());
    m.meshes.resize(l.count(16));
    for (auto& a : m.meshes) {
        a.name = l.text();
        const int nv = l.one<int>(), ni = l.one<int>(), ns = l.one<int>();
        const size_t remaining = l.b.size() - l.p;
        if (nv < 0 || ni < 0 || ns < 0 || size_t(nv) * 40 + size_t(ni) * 4 + size_t(ns) * 12 > remaining)
            throw std::runtime_error("bad mesh");
        a.v.resize(nv);
        l.copy(a.v.data(), a.v.size() * sizeof(Vertex));
        a.i.resize(ni);
        l.copy(a.i.data(), a.i.size() * 4);
        a.s.resize(ns);
        l.copy(a.s.data(), a.s.size() * sizeof(SectionCpu));
        for (auto& s : a.s)
            if (s.start < 0 || s.total < 0 || s.start > ni - s.total) throw std::runtime_error("bad section");
    }
    m.colors.resize(l.count(4));
    l.copy(m.colors.data(), m.colors.size() * 4);
    m.pieces.resize(l.count(164));
    for (auto& a : m.pieces) {
        a.mesh = l.one<int>();
        l.copy(a.m, 64);
        a.materials.resize(l.count(4));
        l.copy(a.materials.data(), a.materials.size() * 4);
        a.surfaces.resize(a.materials.size());
        l.copy(a.surfaces.data(), a.surfaces.size());
        a.colors = l.one<int>();
        a.light = l.one<int>();
        a.shadow = l.one<int>();
        l.copy(a.lightDecal, 80);
        if (a.mesh < 0 || a.mesh >= int(m.meshes.size())) throw std::runtime_error("bad part");
        if (a.light < -1 || a.light >= nt || a.shadow < -1 || a.shadow >= nt || a.colors < -1
            || (a.colors >= 0 && a.colors + m.meshes[a.mesh].v.size() > m.colors.size()))
            throw std::runtime_error("bad part lighting");
        for (int k : a.materials)
            if (k < 0 || k >= int(m.materials.size())) throw std::runtime_error("bad part material");
    }
    for (int only = 0; only < 3; only++) {
        std::vector<std::array<Vec3, 3>> ts(l.count(37));
        if (!ts.empty()) l.copy(ts.data(), ts.size() * 36);
        std::vector<unsigned char> ps(ts.size());
        if (!ps.empty()) l.copy(ps.data(), ps.size());
        m.collision.expect(ts.size());
        for (size_t i = 0; i < ts.size(); i++) m.collision.add(ts[i][0], ts[i][1], ts[i][2], only, ps[i]);
    }
    m.fallZones.resize(l.count(24));
    for (auto& q : m.fallZones) {
        q.min = l.one<Vec3>();
        q.max = l.one<Vec3>();
    }
    readParts(l, m);
    m.collision.prepare();
    return true;
}

catch (const std::exception& e) {
    error = e.what();
    return false;
}
