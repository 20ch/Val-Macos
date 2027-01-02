// Draws a loaded map: grouped instances, only what the camera can see, and sun shadow.
#pragma once
#include "engine/assets/map_file.h"
#include "engine/render/occlusion.h"
#include "engine/render/renderer.h"
#include <map>

class Scene {
public:
    bool init(Renderer& v, const MapCpu& m, std::string& error);
    void draw(Renderer& v, const Camera& cam, const Light& light);
    void drawClear(Renderer& v);  // glass, light shafts and water: once everything solid is drawn
    ID3D11ShaderResourceView* reflection() const { return srvR_.Get(); }
    static float study();  // VAL_VIEW; 1 to 9 show raw data, without the tone curve
    // anisotropy: 1 to 16; blurs: levels of the textures that are left out; least: pieces that look smaller than this are not drawn (their radius by
    // how far they are)
    void quality(Renderer& v, int anisotropy, float blurs, float least);
    int visiblePieces = 0, calls = 0;
    // How a piece of the parts of the map that move or break is now, from where it was loaded: higher, turned around a line, gone, or
    // glowing with another color.
    struct Change {
        Vec3 move;
        float turn = 0;  // radians around the axis that goes through the pivot
        Vec3 pivot, axis;
        bool gone = false, glows = false;
        Vec3 glow;
    };
    void changePiece(Renderer& v, int piece, const Change& now);
private:
    template <class T> using P = Microsoft::WRL::ComPtr<T>;

    struct Mesh {
        P<ID3D11Buffer> v, i;
        Vec3 center, half;
        float radius = 0;
        std::vector<SectionCpu> s;
    };

    struct Group {
        int mesh, section, material, light, shadow;
        std::vector<uint32_t> pieces;
    };

    struct PieceGpu {
        float m[12], light[20];
        int colors, texture, x, glow;  // glow: of the piece instead of its materials, 0 to 10 in 10 bits each; 0: none
    };

    struct Piece {
        Vec3 center;
        float radius;
        bool gone = false;
    };

    struct Moving {
        PieceGpu loaded;
        Vec3 center;
        TurnedBox box;
        Change now;
    };

    // Depth: only the solid part of the scene, so that what ends up covered costs no light
    enum class Pass { Shadow, Depth, Color };
    void findVisible(const float vp[16], const Camera& cam, float width);
    void bind(ID3D11DeviceContext* x);
    void drawGroups(Renderer& v, const std::vector<Group>& gs, Pass pass);
    void makeShadow(Renderer& v);
    std::vector<Mesh> meshes_;
    std::vector<Piece> pieces_;
    std::map<int, Moving> moving_;  // of the parts of the map
    std::vector<TurnedBox> boxes_;  // of each piece
    Occlusion occlusion_;
    float seenFrom_[16]{};  // the camera of visible_
    std::vector<Group> opaque_, transp_, sky_, effects_;
    std::vector<P<ID3D11ShaderResourceView>> tex_;
    std::vector<MaterialCpu> mat_;
    P<ID3D11VertexShader> vs_, vsS_, vsC_, vsE_;
    P<ID3D11PixelShader> ps_, psS_, psC_, psE_;
    P<ID3D11InputLayout> il_;
    P<ID3D11Buffer> cb_, inst_, place_;
    std::vector<P<ID3D11Buffer>> matCb_;
    std::vector<char> visible_;
    P<ID3D11SamplerState> sa_, sc_, sl_;
    int anisotropy_ = 16;
    float blurs_ = 0, least_ = 0;
    P<ID3D11BlendState> blend_, added_;
    P<ID3D11DepthStencilState> writes_, reads_, shadowDs_;
    P<ID3D11RasterizerState> rs_, rsS_;
    P<ID3D11DepthStencilView> dsS_;
    P<ID3D11ShaderResourceView> srvS_, srvP_, srvC_, srvR_;
    float vpS_[16]{};
    Vec3 sun_, sunColor_, indirect_, mn_, mx_;
    float fog_[12]{};
    bool shadowReady_ = false;
};
