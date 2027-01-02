// The agent one is choosing, as the game shows it: its own model arrives with its camera and its sounds, and then waits. Files of data/select.
#pragma once
#include "engine/audio/sound.h"
#include "engine/render/air_light.h"
#include "engine/render/model.h"
#include "game/bots/bot_pose.h"
#include "game/finisher/finisher_view.h"
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>

struct AgentShow {
    struct View {
        float step = 1;  // seconds from one place to the next
        struct At { Vec3 pos; Quat turn; };
        std::vector<At> at;
        float lasts() const { return step * float(at.size() > 1 ? at.size() - 1 : 1); }
    };
    std::vector<std::string> names;  // of the whole skeleton
    std::vector<int> parents;
    std::vector<Bone> base;
    std::vector<Model> parts;
    std::vector<std::vector<int>> bones;  // of each part: the ones of the skeleton
    std::vector<MaterialCpu> mat;
    std::vector<P<ID3D11ShaderResourceView>> tex;
    std::vector<Paint> pin;
    std::vector<BotClip> clips;  // one after the other, and the last one again and again
    std::vector<View> views;
    mutable std::vector<SoundEvent> sounds;
    std::vector<float> heardAt;
    std::shared_ptr<FinisherShow> props;  // what it holds and what is around it; null: nothing
};

class AgentStage {
public:
    static constexpr const char* kVersion = "TRC1";
    ~AgentStage() { if (load_.valid()) load_.wait(); }
    void init(Renderer& v, const std::filesystem::path& folder);
    bool has(const std::string& agent) const;
    void show(const std::string& agent, double now);  // the file of the agent; empty: nobody. The one before stays until this one is ready
    void leave() { shown_.clear(); wanted_.clear(); now_.reset(); }
    const std::string& shown() const { return shown_; }
    bool isLoading() const { return load_.valid(); }
    void update(double now, Sound& sound);
    std::optional<Camera> camera(double now) const;  // empty while there is nobody
    void draw(Renderer& v, const Camera& cam, const Light& light, const Vec3& sun, const Vec3& air, ID3D11ShaderResourceView* reflection, double now);
    static std::shared_ptr<const AgentShow> read(ID3D11Device* d, const std::filesystem::path& file);  // throws when it cannot be read
private:
    Renderer* v_ = nullptr;
    std::filesystem::path folder_;
    Painter pi_;
    FinisherView props_;
    double stepped_ = 0;
    std::string wanted_, loading_, shown_;
    std::future<std::shared_ptr<const AgentShow>> load_;
    std::shared_ptr<const AgentShow> now_, quiet_;  // quiet_: who was there before, whose sounds have to end
    std::map<std::string, std::shared_ptr<const AgentShow>> kept_;  // the last ones, to go back to them at once
    std::vector<std::string> order_;
    double since_ = 0;
    bool fresh_ = false;  // somebody else came
    size_t said_ = 0;  // sounds already started
};
