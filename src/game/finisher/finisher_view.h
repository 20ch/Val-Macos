// The finisher of a skin: what the last kill of a round brings where the victim was. Each one is a file of data/finishers
// (tools/extractor/Weapons/Weapon.Finisher.cs), and list.txt says which one each color of each skin has.
#pragma once
#include "game/bots/bot_pose.h"
#include "game/spike/spike_view.h"
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <string>

struct FinisherShow;  // what a file has

class FinisherView {
public:
    static constexpr const char* kVersion = "TRF2";
    ~FinisherView() { if (load_.valid()) load_.wait(); }
    void init(Renderer& v, const std::filesystem::path& folder);
    bool isOpen() const { return v_ != nullptr; }
    void readList();  // after it was written again
    std::string of(const std::string& color) const;  // the name of the finisher; empty: none
    std::filesystem::path file(const std::string& name) const { return folder_ / (name + ".finisher"); }
    void want(const std::string& name);  // the one of the weapon in hand. Opens in the background
    bool isReady() const { return data_ && load_.valid() == false; }
    const std::string& ready() const { return name_; }
    // The clip of the victim goes in the skeleton of the bots, once. Empty: it falls as always.
    const char* clip(BotSkeleton& s) const;
    float hides() const;  // second the body goes; below 0: it stays
    float lasts() const;

    void play(const Vec3& feet, float yaw, int victim, Sound* sound);
    void stop(Sound* sound);
    bool isPlaying() const { return t_ >= 0; }
    int victim() const { return victim_; }
    // One that was read elsewhere: what an agent has in its hands while it is chosen. elapsed: seconds since it came.
    static std::shared_ptr<FinisherShow> read(ID3D11Device* d, const std::filesystem::path& file);  // throws
    static void release(FinisherShow& show, Sound& sound);  // its sounds, before it goes
    void open(Renderer& v);
    void take(std::shared_ptr<FinisherShow> show);
    // bone: where one of the victim is
    using BoneAt = std::function<bool(const std::string& name, Matrix& m)>;
    void update(float dt, Sound* sound);
    void draw(Renderer& v, const SpikeView::Frame& f, const BoneAt& bone);
private:
    using Data = FinisherShow;
    Renderer* v_ = nullptr;
    std::filesystem::path folder_;
    std::map<std::string, std::string> list_;
    std::shared_ptr<Data> data_, playing_;
    std::string name_, loading_, wanted_;
    std::future<std::shared_ptr<Data>> load_;
    Painter pi_;
    Particles fx_;
    Matrix ground_{};
    float t_ = -1;
    int victim_ = -1;
    size_t started_ = 0, heard_ = 0;
};
