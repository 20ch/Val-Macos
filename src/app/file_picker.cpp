#include "app/file_picker.h"
#include "app/window.h"
#include "engine/video/mac_media.h"
#include <chrono>

void FilePicker::open() {
    if (!ui.unattended && !choice_.valid()) choice_ = std::async(std::launch::async, [this] { return chooseVideo(cancel_); });
}

std::filesystem::path FilePicker::poll() {
    if (!choice_.valid() || choice_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return {};
    return choice_.get();
}
