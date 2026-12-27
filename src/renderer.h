// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <dcomp.h>
#include <wincodec.h>
#include <dwmapi.h>
#define HR(x)                                                                                          \
    do {                                                                                               \
        HRESULT code = (x);                                                                            \
        if (FAILED(code)) {                                                                            \
            LOG("Error 0x%08lx in %s, line %d\n", (unsigned long)code, #x, __LINE__);                  \
            return false;                                                                              \
        }                                                                                              \
    } while (0)
template <typename T> void drop(T *&obj) {
    if (obj) {
        obj->Release();
        obj = nullptr;
    }
}
struct Asset {
    BYTE *bytes = nullptr;
    DWORD length = 0;
    explicit Asset(int id) {
        HRSRC h = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!h) {
            return;
        }
        length = SizeofResource(nullptr, h);
        bytes = (BYTE *)LockResource(LoadResource(nullptr, h));
    }
};
struct State {
    float w, h, t, gain, mouseX, mouseY, vx, vy;
    float mode, prior, transition, photo, centerX, centerY, radius, focus;
};
struct Renderer {
    ID3D11Device *dev = nullptr;
    ID3D11DeviceContext *ctx = nullptr;
    IDXGISwapChain2 *swap = nullptr;
    IDCompositionDevice *dc = nullptr;
    IDCompositionTarget *target = nullptr;
    IDCompositionVisual *visual = nullptr;
    ID3D11RenderTargetView *rt = nullptr;
    ID3D11VertexShader *plane = nullptr, *dust = nullptr;
    ID3D11PixelShader *space = nullptr, *star = nullptr;
    ID3D11BlendState *add = nullptr;
    ID3D11Buffer *constants = nullptr;
    ID3D11ShaderResourceView *maps[5] = {};
    ID3D11SamplerState *samples[2] = {};
    IWICImagingFactory *wic = nullptr;
    UINT width = 0, height = 0;
    HANDLE ready = nullptr;
    bool shader(const char *entry, bool vs, void **out) {
        ID3DBlob *blob = nullptr, *error = nullptr;
        Asset code(106);
        if (!code.bytes) {
            return false;
        }
        HRESULT hr =
            D3DCompile(code.bytes, code.length, "space.hlsl", nullptr, nullptr, entry,
                       vs ? "vs_5_0" : "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &error);
        if (error) {
            LOG("HLSL %s: %s\n", entry, (const char *)error->GetBufferPointer());
            drop(error);
        }
        HR(hr);
        auto data = blob->GetBufferPointer();
        auto len = blob->GetBufferSize();
        hr = vs ? dev->CreateVertexShader(data, len, nullptr, (ID3D11VertexShader **)out)
                : dev->CreatePixelShader(data, len, nullptr, (ID3D11PixelShader **)out);
        drop(blob);
        HR(hr);
        return true;
    }
    bool texture(int i) {
        Asset png(101 + i);
        if (!png.bytes) {
            return false;
        }
        IWICStream *stream = nullptr;
        HR(wic->CreateStream(&stream));
        HR(stream->InitializeFromMemory(png.bytes, png.length));
        IWICBitmapDecoder *dec = nullptr;
        IWICBitmapFrameDecode *frame = nullptr;
        IWICFormatConverter *c = nullptr;
        HR(wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec));
        drop(stream);
        HR(dec->GetFrame(0, &frame));
        HR(wic->CreateFormatConverter(&c));
        HR(c->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                         WICBitmapPaletteTypeCustom));
        UINT w, h;
        HR(c->GetSize(&w, &h));
        if (!w || !h || w > 4096 || h > 4096) {
            return false;
        }
        BYTE *pixels = (BYTE *)malloc(w * h * 4);
        if (!pixels) {
            return false;
        }
        HR(c->CopyPixels(nullptr, w * 4, w * h * 4, pixels));
        drop(c);
        drop(frame);
        drop(dec);
        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = w;
        desc.Height = h;
        desc.ArraySize = 1;
        desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ID3D11Texture2D *tex = nullptr;
        HR(dev->CreateTexture2D(&desc, nullptr, &tex));
        ctx->UpdateSubresource(tex, 0, nullptr, pixels, w * 4, 0);
        free(pixels);
        HR(dev->CreateShaderResourceView(tex, nullptr, &maps[i]));
        ctx->GenerateMips(maps[i]);
        drop(tex);
        return true;
    }
    bool start(HWND hwnd, UINT w, UINT h) {
        D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0};
        HR(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                             D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 1, D3D11_SDK_VERSION, &dev,
                             nullptr, &ctx));
        IDXGIDevice *dx = nullptr;
        IDXGIAdapter *gpu = nullptr;
        IDXGIFactory2 *factory = nullptr;
        HR(dev->QueryInterface(IID_PPV_ARGS(&dx)));
        HR(dx->GetAdapter(&gpu));
        HR(gpu->GetParent(IID_PPV_ARGS(&factory)));
        DXGI_ADAPTER_DESC ad = {};
        gpu->GetDesc(&ad);
        LOG("GPU %ls\n", ad.Description);
        DXGI_SWAP_CHAIN_DESC1 desc = {};
        desc.Width = w;
        desc.Height = h;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 3;
        desc.Scaling = DXGI_SCALING_STRETCH;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        IDXGISwapChain1 *sc = nullptr;
        HR(factory->CreateSwapChainForComposition(dev, &desc, nullptr, &sc));
        HR(sc->QueryInterface(IID_PPV_ARGS(&swap)));
        drop(sc);
        HR(swap->SetMaximumFrameLatency(2));
        ready = swap->GetFrameLatencyWaitableObject();
        HR(DCompositionCreateDevice(dx, IID_PPV_ARGS(&dc)));
        HR(dc->CreateTargetForHwnd(hwnd, TRUE, &target));
        HR(dc->CreateVisual(&visual));
        HR(visual->SetContent(swap));
        HR(target->SetRoot(visual));
        HR(dc->Commit());
        drop(factory);
        drop(gpu);
        drop(dx);
        if (!shader("plane", true, (void **)&plane) || !shader("space", false, (void **)&space) ||
            !shader("dust", true, (void **)&dust) || !shader("star", false, (void **)&star)) {
            return false;
        }
        HR(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                            IID_PPV_ARGS(&wic)));
        for (int i = 0; i < 5; i++) {
            if (!texture(i)) {
                return false;
            }
        }
        for (int i = 0; i < 2; i++) {
            D3D11_SAMPLER_DESC sd = {};
            sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            sd.AddressU = sd.AddressV = sd.AddressW =
                i ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP;
            sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
            sd.MaxLOD = D3D11_FLOAT32_MAX;
            HR(dev->CreateSamplerState(&sd, &samples[i]));
        }
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = sizeof(State);
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        HR(dev->CreateBuffer(&bd, nullptr, &constants));
        D3D11_BLEND_DESC blend = {};
        auto &b = blend.RenderTarget[0];
        b.BlendEnable = TRUE;
        b.SrcBlend = b.SrcBlendAlpha = D3D11_BLEND_ONE;
        b.DestBlend = b.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        b.BlendOp = b.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        b.RenderTargetWriteMask = 15;
        HR(dev->CreateBlendState(&blend, &add));
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetConstantBuffers(0, 1, &constants);
        ctx->PSSetConstantBuffers(0, 1, &constants);
        ctx->PSSetShaderResources(0, 5, maps);
        ctx->PSSetSamplers(0, 2, samples);
        return resize(w, h);
    }
    bool resize(UINT w, UINT h) {
        if (w == width && h == height) {
            return true;
        }
        if (rt) {
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            drop(rt);
            HR(swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN,
                                   DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT));
        }
        ID3D11Texture2D *back = nullptr;
        HR(swap->GetBuffer(0, IID_PPV_ARGS(&back)));
        HR(dev->CreateRenderTargetView(back, nullptr, &rt));
        drop(back);
        D3D11_VIEWPORT vp = {0, 0, (float)w, (float)h, 0, 1};
        ctx->RSSetViewports(1, &vp);
        width = w;
        height = h;
        return true;
    }
    bool draw(const State &state) {
        D3D11_MAPPED_SUBRESOURCE map = {};
        HR(ctx->Map(constants, 0, D3D11_MAP_WRITE_DISCARD, 0, &map));
        memcpy(map.pData, &state, sizeof(state));
        ctx->Unmap(constants, 0);
        ctx->OMSetRenderTargets(1, &rt, nullptr);
        ctx->OMSetBlendState(nullptr, nullptr, 0xffffffff);
        ctx->VSSetShader(plane, nullptr, 0);
        ctx->PSSetShader(space, nullptr, 0);
        ctx->Draw(3, 0);
        ctx->OMSetBlendState(add, nullptr, 0xffffffff);
        ctx->VSSetShader(dust, nullptr, 0);
        ctx->PSSetShader(star, nullptr, 0);
        ctx->DrawInstanced(6, 18150, 0, 0);
        return true;
    }
    bool present() {
        HR(swap->Present(1, 0));
        return true;
    }
    bool shot(const wchar_t *path) {
        ID3D11Texture2D *back = nullptr, *tmp = nullptr;
        HR(swap->GetBuffer(0, IID_PPV_ARGS(&back)));
        D3D11_TEXTURE2D_DESC d;
        back->GetDesc(&d);
        d.Usage = D3D11_USAGE_STAGING;
        d.BindFlags = 0;
        d.MiscFlags = 0;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        HR(dev->CreateTexture2D(&d, nullptr, &tmp));
        ctx->CopyResource(tmp, back);
        drop(back);
        D3D11_MAPPED_SUBRESOURCE m = {};
        HR(ctx->Map(tmp, 0, D3D11_MAP_READ, 0, &m));
        FILE *f = _wfopen(path, L"wb");
        if (!f) {
            return false;
        }
        BITMAPFILEHEADER fh = {0x4d42, 54 + width * height * 4, 0, 0, 54};
        BITMAPINFOHEADER info = {40, (LONG)width, -(LONG)height, 1, 32, BI_RGB};
        fwrite(&fh, 1, 14, f);
        fwrite(&info, 1, 40, f);
        for (UINT i = 0; i < height; i++) {
            fwrite((BYTE *)m.pData + i * m.RowPitch, 4, width, f);
        }
        fclose(f);
        ctx->Unmap(tmp, 0);
        drop(tmp);
        return true;
    }
    void release() {
        if (ctx) {
            ctx->ClearState();
        }
        if (ready) {
            CloseHandle(ready);
        }
        ready = nullptr;
        width = height = 0;
        for (auto &x : maps) {
            drop(x);
        }
        for (auto &x : samples) {
            drop(x);
        }
        drop(plane);
        drop(dust);
        drop(star);
        drop(space);
        drop(constants);
        drop(add);
        drop(rt);
        drop(wic);
        drop(target);
        drop(visual);
        drop(dc);
        drop(swap);
        drop(ctx);
        drop(dev);
    }
    ~Renderer() { release(); }
};
