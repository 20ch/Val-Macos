#include "game/finisher/finisher_view.h"
#include "engine/core/file_reader.h"
#include "game/weapons/clip_pose.h"
#include "game/weapons/hands.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

struct FinisherShow {
    struct Piece {
        std::string hangs;  // the bone it hangs from, as the effects say theirs; empty: it stands by itself
        bool bones = false, loops = false;
        std::vector<std::string> names;
        std::vector<int> parents;
        std::vector<Bone> base;
        std::vector<Model> models;
        std::vector<std::vector<int>> of;  // the bones of each model, in the whole skeleton
        float began = 0;
        std::vector<BotClip> clips;  // one after the other
        struct Step { int seen; float m[12]; };
        std::vector<Step> steps;
    };
    struct Change {
        int mat = 0;
        std::vector<std::vector<float>> steps;
    };
    std::string name;
    std::vector<MaterialCpu> mat;
    std::vector<P<ID3D11ShaderResourceView>> tex;
    std::vector<Paint> pin;
    float hides = -1, lasts = 6, pace = 1, step = .05f;
    bool hasFall = false, stays = false;
    BotClip fall;
    std::vector<Piece> pieces;
    std::vector<Change> changes;
    WeaponEffects fx;
    std::vector<std::pair<std::string, float>> starts;
    std::vector<SoundEvent> sounds;
    std::vector<float> heardAt;
};

std::shared_ptr<FinisherView::Data> FinisherView::read(ID3D11Device* d, const fs::path& file) {
    auto r = std::make_shared<Data>();
    FileReader l = openLook(file, kVersion);
    std::vector<TextureCpu> ts;
    std::vector<PaintCpu> pt;
    readMaterials(l, ts, r->mat);
    readPaints(l, pt, r->mat.size(), ts.size());
    r->hides = l.one<float>();
    r->lasts = l.one<float>();
    r->stays = l.one<int>() != 0;
    r->hasFall = l.one<int>() != 0;
    r->pace = l.one<float>();
    if (r->hasFall) r->fall = readClip(l, kMaxBones, 2);
    r->step = std::max(l.one<float>(), 1e-3f);
    for (size_t left = l.count(4); left > 0; left--) {
        Data::Piece& p = r->pieces.emplace_back();
        p.hangs = l.text();
        p.bones = l.one<int>() != 0;
        if (p.bones) {
            const size_t n = l.count(48);
            for (size_t i = 0; i < n; i++) {
                p.names.push_back(l.text());
                p.parents.push_back(l.one<int>());
                if (p.parents[i] >= int(i)) throw std::runtime_error("bones out of order");
                p.base.push_back(l.one<Bone>());
            }
            for (size_t k = l.count(16); k > 0; k--) {
                const Model& m = p.models.emplace_back(readModel(l, d, r->mat.size()));
                std::vector<int>& of = p.of.emplace_back();
                for (const std::string& name : m.names) {
                    of.push_back(int(std::find(p.names.begin(), p.names.end(), name) - p.names.begin()));
                    if (size_t(of.back()) >= n) throw std::runtime_error("bone that is not of its skeleton");
                }
            }
            p.loops = l.one<int>() != 0;
            p.began = l.one<float>();
            for (size_t k = l.count(16); k > 0; k--) p.clips.push_back(readClip(l, n, 1));
        } else if (l.one<int>()) p.models.push_back(readModel(l, d, r->mat.size()));
        p.steps.resize(l.count(52));
        l.copy(p.steps.data(), p.steps.size() * 52);
    }
    for (size_t left = l.count(12); left > 0; left--) {
        Data::Change& c = r->changes.emplace_back();
        c.mat = l.one<int>();
        const int steps = l.one<int>(), numbers = l.one<int>();
        if (c.mat < 0 || size_t(c.mat) >= r->mat.size() || steps < 0 || steps > 4000 || numbers < 0 || numbers > 4096) throw std::runtime_error("bad material that changes");
        c.steps.assign(size_t(steps), std::vector<float>(size_t(numbers)));
        for (auto& s : c.steps)
            if (numbers) l.copy(s.data(), s.size() * 4);
    }
    r->fx.read(l, d, r->mat.size(), false);
    for (size_t left = l.count(8); left > 0; left--) {
        std::string action = l.text();
        r->starts.emplace_back(std::move(action), l.one<float>());
    }
    r->sounds = readEvents(l);
    for (size_t k = 0; k < r->sounds.size(); k++) r->heardAt.push_back(l.one<float>());
    std::stable_sort(r->starts.begin(), r->starts.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    for (size_t i = 0; i < r->mat.size() && i < pt.size(); i++)
        if (!r->mat[i].mode && pt[i].exists) r->mat[i].mode = 3;
    smoothGradients(ts, pt);
    r->tex = createTextures(d, ts);
    r->pin = Paints::create(d, pt, r->tex);
    return r;
}

void FinisherView::release(FinisherShow& show, Sound& sound) {
    for (const SoundEvent& e : show.sounds) sound.release(e);
}

void FinisherView::open(Renderer& v) {
    v_ = &v;
    pi_.init(v.dev());
    fx_.init(v.dev());
}

void FinisherView::take(std::shared_ptr<FinisherShow> show) {
    data_ = std::move(show);
    if (data_) fx_.prepare(data_, data_->fx, data_->pin);
}

void FinisherView::init(Renderer& v, const fs::path& folder) {
    open(v);
    folder_ = folder;
    readList();
}

void FinisherView::readList() {
    list_.clear();
    std::ifstream f((folder_ / L"list.txt").c_str());
    for (std::string l; std::getline(f, l);) {
        const size_t a = l.find('\t'), b = a == l.npos ? a : l.find('\t', a + 1);
        if (b != l.npos) list_[l.substr(0, a)] = l.substr(a + 1, b - a - 1);
    }
}

std::string FinisherView::of(const std::string& color) const {
    const auto i = list_.find(color);
    return i == list_.end() ? "" : i->second;
}

void FinisherView::want(const std::string& name) {
    wanted_ = name;
    if (load_.valid() && load_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        if (auto r = load_.get()) {
            data_ = std::move(r);
            data_->name = "Finisher:" + loading_;
            fx_.prepare(data_, data_->fx, data_->pin);
        } else data_.reset();
        name_ = loading_;  // the one that cannot be read is not tried again
    }
    if (load_.valid() || wanted_.empty() || wanted_ == name_) return;
    std::error_code e;
    if (!fs::exists(file(wanted_), e)) return;
    loading_ = wanted_;
    load_ = std::async(std::launch::async, [d = v_->dev(), path = file(wanted_)]() -> std::shared_ptr<Data> {
        try { return read(d, path); } catch (const std::exception&) { return nullptr; }
    });
}

const char* FinisherView::clip(BotSkeleton& s) const {
    if (!data_ || !data_->hasFall) return "";
    if (!s.clip(data_->name)) {
        BotClip c = data_->fall;
        if (std::any_of(c.bones.begin(), c.bones.end(), [&](int b) { return size_t(b) >= s.names.size(); })) return "";
        c.dur /= std::max(data_->pace, .1f);
        s.add(data_->name, std::move(c));
    }
    return s.clipNames.find(data_->name)->first.c_str();  // it stays there for as long as the bots
}

float FinisherView::hides() const { return data_ ? data_->hides : -1; }
float FinisherView::lasts() const { return data_ ? data_->lasts : 0; }

void FinisherView::play(const Vec3& feet, float yaw, int victim, Sound* sound) {
    if (!data_) return;
    stop(sound);
    if (playing_ && playing_ != data_ && sound)
        for (const SoundEvent& e : playing_->sounds) sound->release(e);
    playing_ = data_;
    victim_ = victim;
    const float c = std::cos(yaw), s = std::sin(yaw);
    ground_ = {c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, feet.x, feet.y, feet.z, 1};
    t_ = 0;
    started_ = heard_ = 0;
    update(0, sound);
}

void FinisherView::stop(Sound* sound) {
    if (t_ < 0) return;
    if (sound && playing_)
        for (const SoundEvent& e : playing_->sounds) sound->stop(e);
    t_ = -1;
    victim_ = -1;
    fx_.clear();
}

void FinisherView::update(float dt, Sound* sound) {
    if (t_ < 0) return;
    t_ += dt;
    const Data& d = *playing_;
    for (; started_ < d.starts.size() && d.starts[started_].second <= t_; started_++) fx_.bind(playing_, d.fx, d.pin, d.starts[started_].first, false, {});
    for (size_t k = 0; k < d.sounds.size() && k < 64; k++)
        if (!(heard_ >> k & 1) && t_ >= d.heardAt[k]) {
            heard_ |= size_t(1) << k;
            if (sound) sound->play(playing_->sounds[k]);
        }
    if (t_ > d.lasts && !d.stays) stop(nullptr);
}

void FinisherView::draw(Renderer& v, const SpikeView::Frame& f, const BoneAt& bone) {
    if (t_ < 0) return;
    Data& d = *playing_;
    ID3D11DeviceContext* x = v.ctx();
    ModelFrame q{};
    cameraMatrix(f.cam, v.aspect(), q.vp);
    std::memcpy(q.eye, &f.cam.eye, 12);
    std::memcpy(q.sun, &f.sun, 12);
    q.light[0] = f.light.sun;
    q.light[1] = f.light.ambient;
    q.light[2] = f.light.exposure;
    pi_.climb(x, pi_.cb.Get(), &q, sizeof q);
    pi_.bind(x);
    pi_.models(x);
    PaintFrame p;
    p.cam = f.cam;
    p.aspect = v.aspect();
    p.width = v.width();
    p.height = v.height();
    p.air(f.air);
    p.sun = f.sun;
    p.sunColor = Vec3{1, .9f, .75f} * f.light.sun;
    p.reflection = f.reflection;
    pi_.originals.frame(x, p);
    pi_.originals.mark = 0;
    const size_t step = size_t(t_ / d.step);
    for (const Data::Change& c : d.changes) {
        if (c.steps.empty() || c.steps[0].empty() || size_t(c.mat) >= d.pin.size()) continue;
        Paint& ink = d.pin[size_t(c.mat)];
        const auto& now = c.steps[std::min(step, c.steps.size() - 1)];
        const UINT size = UINT(now.size() * 4);
        if (!ink.living) {
            const CD3D11_BUFFER_DESC b(size, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
            v.dev()->CreateBuffer(&b, nullptr, &ink.living);
        }
        if (D3D11_MAPPED_SUBRESOURCE r; ink.living && SUCCEEDED(x->Map(ink.living.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &r))) {
            std::memcpy(r.pData, now.data(), size);
            x->Unmap(ink.living.Get(), 0);
            ink.alive = true;
        }
    }
    struct Ready { const Model* model; BoneMatrices bones; Matrix place; };
    std::vector<Ready> ready;
    std::vector<std::vector<Matrix>> bones(d.pieces.size());  // of each piece, in the world: its animation puts effects on them
    // "#", the number of a piece, ":" and one of its bones; or one of the victim
    const auto find = [&](const std::string& point, Matrix& at) {
        if (const size_t ends = point.find(':'); point.starts_with('#') && ends != point.npos) {
            const size_t n = size_t(std::atoi(point.c_str() + 1));
            if (n >= bones.size() || bones[n].empty()) return false;
            const auto& names = d.pieces[n].names;
            const auto i = std::find(names.begin(), names.end(), point.substr(ends + 1));
            at = bones[n][i == names.end() ? 0 : size_t(i - names.begin())];
            return true;
        }
        if (point == "Root" || point == "Ground" || !bone(point, at)) at = ground_;
        return true;
    };
    for (size_t n = 0; n < d.pieces.size(); n++) {
        const Data::Piece& piece = d.pieces[n];
        if (piece.steps.empty()) continue;
        const Data::Piece::Step& now = piece.steps[std::min(step, piece.steps.size() - 1)];
        const float* m = now.m;
        Matrix from = ground_;
        if (!piece.hangs.empty()) find(piece.hangs, from);
        const Matrix place = Matrix{m[0], m[1], m[2], 0, m[3], m[4], m[5], 0, m[6], m[7], m[8], 0, m[9], m[10], m[11], 1} * from;
        if (!piece.bones) {
            bones[n].push_back(place);
            if (!now.seen || piece.models.empty()) continue;
            Ready& r = ready.emplace_back(Ready{&piece.models[0], {}, place});
            r.bones[0] = place;
            continue;
        }
        std::vector<Bone> pose = piece.base;
        if (!piece.clips.empty()) {
            float at = std::max(t_ - piece.began, 0.f);
            size_t which = 0;
            while (which + 1 < piece.clips.size() && at >= piece.clips[which].dur) at -= piece.clips[which++].dur;
            const BotClip& c = piece.clips[which];
            const auto& frames = c.frames[0];
            const float whole = std::max(c.dur, 1e-3f), in = piece.loops ? std::fmod(at, whole) : std::min(at, whole), part = in / whole * float(frames.size() - 1);
            const size_t a = size_t(part), b = std::min(a + 1, frames.size() - 1);
            for (size_t i = 0; i < c.bones.size(); i++) pose[size_t(c.bones[i])] = mix(frames[a][i], frames[b][i], part - float(a));
        }
        std::vector<Bone> placed(pose.size());
        for (size_t i = 0; i < pose.size(); i++) placed[i] = piece.parents[i] < 0 ? pose[i] : inside(pose[i], placed[size_t(piece.parents[i])]);
        for (const Bone& b : placed) bones[n].push_back(matrix(b) * place);
        if (!now.seen) continue;
        for (size_t k = 0; k < piece.models.size(); k++) {
            Ready& r = ready.emplace_back(Ready{&piece.models[k], {}, place});
            for (size_t i = 0; i < piece.of[k].size(); i++) r.bones[i] = piece.models[k].inverse[i] * matrix(placed[size_t(piece.of[k][i])]) * place;
        }
    }
    for (const Ready& r : ready) pi_.draw(x, *r.model, r.bones, d.mat, d.tex, d.pin, r.place, false);
    fx_.step(f.dt, 0, find, eyeOf(f.cam));
    pi_.originals.scene(v.copyScene());
    ID3D11ShaderResourceView *z = nullptr, *mark = nullptr;
    v.copyDepth(z, mark);
    pi_.originals.depth(z, mark);
    for (const Ready& r : ready) pi_.draw(x, *r.model, r.bones, d.mat, d.tex, d.pin, r.place, true);
    fx_.warm(x, pi_.originals);
    fx_.draw(v, pi_.originals, f.cam);
    pi_.originals.depth(nullptr, nullptr);
    pi_.originals.scene(nullptr);
}
