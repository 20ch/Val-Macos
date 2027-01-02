// The helpers that the headers for other systems leave out.
#pragma once
#include_next <d3d11.h>

struct CD3D11_VIEWPORT : D3D11_VIEWPORT {
    CD3D11_VIEWPORT(float x, float y, float wide, float tall, float from = 0, float to = 1) : D3D11_VIEWPORT{x, y, wide, tall, from, to} {}
};
struct CD3D11_DEPTH_STENCIL_VIEW_DESC : D3D11_DEPTH_STENCIL_VIEW_DESC {
    CD3D11_DEPTH_STENCIL_VIEW_DESC(D3D11_DSV_DIMENSION dimension, DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN, UINT mip = 0, UINT first = 0, UINT size = UINT(-1), UINT flags = 0) : D3D11_DEPTH_STENCIL_VIEW_DESC{} {
        Format = format;
        ViewDimension = dimension;
        Flags = flags;
        if (dimension == D3D11_DSV_DIMENSION_TEXTURE2D) Texture2D.MipSlice = mip;
        else if (dimension == D3D11_DSV_DIMENSION_TEXTURE2DARRAY) Texture2DArray = {mip, first, size};
        else if (dimension == D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY) Texture2DMSArray = {first, size};
    }
};
