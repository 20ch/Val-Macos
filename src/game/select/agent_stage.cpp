#include "game/select/agent_stage.h"
#include "engine/core/file_reader.h"
#include "game/bots/bot_renderer.h"
#include "game/weapons/hands.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace fs = std::filesystem;

std::shared_ptr<const AgentShow> AgentStage::read(ID3D11Device* d, const fs::path& file) {
    auto r = std::make_shared<AgentShow>();
    FileReader l = openLook(file, kVersion);
    std::vector<TextureCpu> ts;
    std::vector<PaintCpu> pt;
    readMaterials(l, ts, r->mat);
    readPaints(l, pt, r->mat.size(), ts.size());
    const size_t n = l.count(48);
    for (size_t i = 0; i < n; i++) {
        r->names.push_back(l.text());
        r->parents.push_back(l.one<int>());
        if (r->parents[i] >= int(i)) throw std::runtime_error("bones out of order");
        r->base.push_back(l.one<Bone>());
    }
    for (size_t k = l.count(16); k > 0; k--) {
        const Model& m = r->parts.emplace_back(readModel(l, d, r->mat.size()));
        std::vector<int>& of = r->bones.emplace_back();
        for (const std::string& name : m.names) of.push_back(int(std::find(r->names.begin(), r->names.end(), name) - r->names.begin()));
        if (std::any_of(of.begin(), of.end(), [&](int b) { return size_t(b) >= n; })) throw std::runtime_error("bone that is not of its skeleton");
    }
    for (size_t k = l.count(16); k > 0; k--) r->clips.push_back(readClip(l, n, 1));
    for (size_t k = l.count(8); k > 0; k--) {
        AgentShow::View& v = r->views.emplace_back();
        v.step = std::max(l.one<float>(), 1e-3f);
        v.at.resize(l.count(28));
        l.copy(v.at.data(), v.at.size() * 28);
        if (v.at.empty()) throw std::runtime_error("empty camera");
    }
    if (r->clips.empty() || r->views.empty()) throw std::runtime_error("nothing moves");
    r->sounds = readEvents(l);
    for (size_t k = 0; k < r->sounds.size(); k++) r->heardAt.push_back(l.one<float>());
    for (size_t i = 0; i < r->mat.size() && i < pt.size(); i++)
        if (!r->mat[i].mode && pt[i].exists) r->mat[i].mode = 3;  // drawn only by the game's program, as in the weapons
    smoothGradients(ts, pt);
    r->tex = createTextures(d, ts);
    r->pin = Paints::create(d, pt, r->tex);
    fs::path props = file;
    props.replace_extension(L".props");
    std::error_code e;
    if (fs::exists(props, e))
        try { r->props = FinisherView::read(d, props); } catch (const std::exception&) {}  // it still comes, with empty hands
    return r;
}

void AgentStage::init(Renderer& v, const fs::path& folder) {
    v_ = &v;
    folder_ = folder;
    pi_.init(v.dev());
    props_.open(v);
}

bool AgentStage::has(const std::string& agent) const {
    std::error_code e;
    return fs::exists(folder_ / (agent + ".select"), e);
}

void AgentStage::show(const std::string& agent, double now) {
    wanted_ = agent;
    if (agent.empty() || agent == shown_) return;
    if (const auto known = kept_.find(agent); known != kept_.end()) {
        if (now_) quiet_ = now_;  // what it was saying ends with it
        now_ = known->second;
        shown_ = agent;
        since_ = now;
        said_ = 0;
        fresh_ = true;
    }
}

void AgentStage::update(double now, Sound& sound) {
    if (const auto before = std::exchange(quiet_, nullptr))
        for (const SoundEvent& e : before->sounds) sound.stop(e);
    if (now_ && std::exchange(fresh_, false)) {
        props_.stop(&sound);
        props_.take(now_->props);
        if (now_->props) props_.play({}, 0, 0, &sound);
        stepped_ = now;
    }
    if (load_.valid() && load_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        if (auto r = load_.get()) {
            kept_[loading_] = std::move(r);
            order_.push_back(loading_);
            if (order_.size() > 4) {  // each one is some tens of MB
                const auto old = std::find_if(order_.begin(), order_.end(), [&](const std::string& q) { return q != shown_ && q != wanted_; });
                if (old != order_.end()) {
                    for (const SoundEvent& e : kept_.at(*old)->sounds) sound.release(e);
                    if (kept_.at(*old)->props) FinisherView::release(*kept_.at(*old)->props, sound);
                    kept_.erase(*old);
                    order_.erase(old);
                }
            }
            if (loading_ == wanted_) show(wanted_, now);
        } else if (loading_ == wanted_) wanted_ = shown_;
    }
    if (!load_.valid() && !wanted_.empty() && wanted_ != shown_ && !kept_.contains(wanted_)) {
        loading_ = wanted_;
        load_ = std::async(std::launch::async, [d = v_->dev(), file = folder_ / (wanted_ + ".select")]() -> std::shared_ptr<const AgentShow> {
            try { return read(d, file); } catch (const std::exception&) { return nullptr; }
        });
    }
    if (!now_) return;
    // in the order they come, which is not always the one of the file
    for (size_t k = 0; k < now_->sounds.size() && k < 64; k++)
        if (!(said_ >> k & 1) && now - since_ >= now_->heardAt[k]) {
            said_ |= size_t(1) << k;
            if (now - since_ < now_->heardAt[k] + 1) sound.play(now_->sounds[k]);
        }
}

namespace {
    // Which one of the pieces is going on, and for how long: the last one starts again, unless it is the only one.
    template <class T, class F> std::pair<size_t, float> pieceAt(const std::vector<T>& all, float t, F lasts) {
        for (size_t k = 0; k + 1 < all.size(); k++) {
            if (t < lasts(all[k])) return {k, t};
            t -= lasts(all[k]);
        }
        const float whole = std::max(lasts(all.back()), 1e-3f);
        return {all.size() - 1, all.size() > 1 ? std::fmod(t, whole) : std::min(t, whole)};
    }
}

std::optional<Camera> AgentStage::camera(double now) const {
    if (!now_) return std::nullopt;
    const auto [k, t] = pieceAt(now_->views, float(now - since_), [](const AgentShow::View& v) { return v.lasts(); });
    const AgentShow::View& v = now_->views[k];
    const float f = std::min(t / v.step, float(v.at.size() - 1));
    const size_t a = size_t(f), b = std::min(a + 1, v.at.size() - 1);
    const Quat q = mix(v.at[a].turn, v.at[b].turn, f - float(a));
    const Matrix m = matrix(Bone{q, {}, {1, 1, 1}});
    const Vec3 ahead{-m[0], -m[1], -m[2]};  // the camera of the game looks at the back of its bone
    Camera c;
    c.eye = v.at[a].pos + (v.at[b].pos - v.at[a].pos) * (f - float(a));
    c.yaw = std::atan2(ahead.y, ahead.x);
    c.tilt = std::asin(std::clamp(ahead.z, -1.f, 1.f));
    c.fovH = 54;
    return c;
}

void AgentStage::draw(Renderer& v, const Camera& cam, const Light& light, const Vec3& sun, const Vec3& air, ID3D11ShaderResourceView* reflection, double now) {
    if (!now_) return;
    const AgentShow& s = *now_;
    const auto [k, t] = pieceAt(s.clips, float(now - since_), [](const BotClip& c) { return c.dur; });
    const BotClip& clip = s.clips[k];
    std::vector<Bone> pose = s.base;
    const auto& frames = clip.frames[0];
    const float f = std::min(t / std::max(clip.dur, 1e-3f), 1.f) * float(frames.size() - 1);
    const size_t a = size_t(f), b = std::min(a + 1, frames.size() - 1);
    for (size_t i = 0; i < clip.bones.size(); i++) pose[size_t(clip.bones[i])] = mix(frames[a][i], frames[b][i], f - float(a));
    std::vector<Bone> placed(pose.size());
    for (size_t i = 0; i < pose.size(); i++) placed[i] = s.parents[i] < 0 ? pose[i] : inside(pose[i], placed[size_t(s.parents[i])]);

    ID3D11DeviceContext* x = v.ctx();
    ModelFrame q{};
    cameraMatrix(cam, v.aspect(), q.vp);
    std::memcpy(q.eye, &cam.eye, 12);
    std::memcpy(q.sun, &sun, 12);
    q.light[0] = light.sun;
    q.light[1] = light.ambient;
    q.light[2] = light.exposure;
    q.sun[3] = 1;
    pi_.bind(x);
    pi_.models(x);
    pi_.climb(x, pi_.cb.Get(), &q, sizeof q);
    PaintFrame qp;
    qp.cam = cam;
    qp.aspect = v.aspect();
    qp.width = v.width();
    qp.height = v.height();
    qp.air(air);
    qp.sun = sun;
    qp.sunColor = Vec3{1, .9f, .75f} * light.sun;
    qp.reflection = reflection;
    pi_.originals.frame(x, qp);
    const Matrix here{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    std::vector<BoneMatrices> bones(s.parts.size());
    for (size_t p = 0; p < s.parts.size(); p++)
        for (size_t i = 0; i < s.bones[p].size(); i++) bones[p][i] = s.parts[p].inverse[i] * matrix(placed[size_t(s.bones[p][i])]);
    for (bool clear : {false, true})
        for (size_t p = 0; p < s.parts.size(); p++) pi_.draw(x, s.parts[p], bones[p], s.mat, s.tex, s.pin, here, clear);
    SpikeView::Frame seen{cam, light, air, 1, sun, reflection, float(std::clamp(now - stepped_, 0., .1))};
    stepped_ = now;
    props_.update(seen.dt, nullptr);
    props_.draw(v, seen, [&](const std::string& name, Matrix& m) {
        const auto i = std::find(s.names.begin(), s.names.end(), name);
        if (i == s.names.end()) return false;
        m = matrix(placed[size_t(i - s.names.begin())]);
        return true;
    });
}
