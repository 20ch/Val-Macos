// shaders <folder> : compiles every program of the video card, each one in a file with the name compileShader looks for.
// The Mac has no compiler for them, so they go inside the application. It runs on Windows, or with Wine.
// A new program, or a new function of one, has to be added to the list: without it the Mac says "shader that did not come ready".
#include <windows.h>
#include "engine/render/shader.h"
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace renderer {
#include "engine/render/renderer_shader.h"
}
namespace scene {
#include "engine/render/scene_shader.h"
}
namespace model {
#include "engine/render/model_shader.h"
}
namespace sign {
#include "engine/render/sign_shader.h"
}
namespace screen {
#include "engine/render/screen_shader.h"
}
namespace glass {
#include "engine/render/glass_shader.h"
}
namespace ball {
#include "engine/render/ball_shader.h"
}
namespace hud {
#include "app/game_hud/hud_art_shader.h"
}
namespace space {
#include "app/rhythm/space_shader.h"
}
namespace banner {
#include "game/ui/kill_banner_shader.h"
}
namespace impacts {
#include "game/weapons/impacts_shader.h"
}
namespace trace {
#include "game/weapons/trace_shader.h"
}
namespace ui {
#include "platform/mac/ui_shaders.h"
}

int wmain(int n, wchar_t** a) {
    if (n < 2) return std::puts("shaders <folder>"), 2;
    keepShaders(a[1]);
    // the functions of each one; the first letters say what they are for, except where it is written
    const struct { const char* source; std::vector<std::string> functions; } all[] = {
        {renderer::kShader, {"vs", "ps", "vsF", "psF", "psDownscale", "psBlur", "psToScreen", "psFromScreen", "psRoom", "psStretch", "psLook", "psArena"}},
        {scene::kFx, {"vs", "ps", "vsS", "psS", "vsC", "psC", "vsE", "psE"}},
        {model::kFxModel, {"vs", "ps", "vsR", "psR", "vsC", "psC", "vsM", "psM"}},
        {sign::kShader, {"vs", "ps"}},
        {screen::kShader, {"vs", "ps"}},
        {glass::kGlassShader, {"vs", "ps"}},
        {ball::kBallShader, {"vs", "ps", "ps:sight"}},
        {hud::kFx, {"ps:main"}},
        {space::kSpaceShader, {"vsFull", "psPaint", "psSky", "vsMusic", "psMusic", "vsFloor", "psFloor", "vsWalls", "psWalls", "vsRocks", "psRocks",
            "vsBalls", "psBalls", "vsPieces", "psPieces", "psStill"}},
        {banner::kFx, {"vs", "ps", "psM"}},
        {impacts::kFxMark, {"vs", "ps", "ps:spray"}},
        {impacts::kFxDart, {"vs", "ps"}},
        {impacts::kFxMeasure, {"cs"}},
        {trace::kTraceShader, {"vs"}},
        {ui::kUiVertex, {"4vs:main"}},
        {ui::kUiPixel, {"4ps:main"}},
    };
    int made = 0, bad = 0;
    for (const auto& [source, functions] : all)
        for (std::string f : functions) {
            const bool ui = f[0] == '4';
            if (ui) f.erase(0, 1);
            const std::string target = f.substr(0, 2) + (ui ? "_4_0" : "_5_0");
            if (f.size() > 2 && f[2] == ':') f.erase(0, 3);
            Microsoft::WRL::ComPtr<ID3DBlob> code, why;
            if (SUCCEEDED(compileShader(source, std::strlen(source), f.c_str(), target.c_str(), ui ? 0 : D3DCOMPILE_OPTIMIZATION_LEVEL3, &code, &why))) made++;
            else {
                bad++;
                std::printf("%s %s: %s\n", f.c_str(), target.c_str(), why ? static_cast<const char*>(why->GetBufferPointer()) : "refused");
            }
        }
    std::printf("%d shaders ready, %d refused\n", made, bad);
    return bad ? 1 : 0;
}
