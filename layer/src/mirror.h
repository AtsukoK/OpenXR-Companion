#pragma once
#include "common.h"
#include <functional>
#include <map>
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

// Headset mirror: a desktop window showing one eye of what the headset shows, the game's picture
// WITH our own panels (wheel, wrist panels, screen, lasers...) drawn in where they really are.
// The game's own mirror can't show them: they are separate layers the runtime adds later.
// D3D11 games only for now.
class HeadsetMirror {
public:
    // Swapchain bookkeeping (the game's and ours), always on: it's cheap and needed the moment the mirror opens.
    void OnCreate(XrSwapchain sc, const XrSwapchainCreateInfo* ci);
    void OnImages(XrSwapchain sc, const XrSwapchainImageBaseHeader* imgs, uint32_t n);
    void OnAcquire(XrSwapchain sc, uint32_t idx);
    void OnRelease(XrSwapchain sc);
    void OnDestroy(XrSwapchain sc);

    // Called in xrEndFrame with every layer that will be submitted (game's + ours), on the game's thread.
    using LocateFn = std::function<bool(XrSpace space, XrSpace base, XrTime t, XrPosef& out)>;
    void Frame(ID3D11Device* dev, ID3D11DeviceContext* ctx, const std::vector<const XrCompositionLayerBaseHeader*>& layers, XrTime t,
               const LocateFn& locate);

    void SetOn(bool on); // opens / closes the window
    bool On() const { return on; }
    bool ClosedByUser();    // the window's X was clicked since the last call
    int eye = 1;            // 0 left, 1 right
    float smoothing = 0.f;  // steady the picture against head shake (0 = off .. 1 = strongest)
    bool onTop = false;     // keep the window above other windows (it never takes focus either way)
    bool topApplied = false;
    // Light: draw straight from the game's eye image (no full-size copy, no mipmaps), much cheaper; the full
    // copy is still used when the image can't be read directly or the window is under a third of the picture's size.
    bool light = true;
    bool centerOnGaze = true; // centre sideways on where the eye looks; false = the middle of the picture
    bool steadyRoom = false;  // steadying crops in by itself to always have room to lag
    float sideMargin = 0.12f; // keep this much (share of the picture's width) from its side edges
    bool bothEyes = false; // fill the nose side from the other eye, so the view centres on where this eye looks
    float sharpness = 0.f; // edge sharpening of the game's picture (0 = off .. 1 = strongest); our panels stay as they are
    bool lastDirect = false; // the last frame was drawn the light way (tests)
    float zoom = 1.3f; // 1 = the whole eye picture, more = cropped in like a normal camera
    int fps = 60;      // most frames a second the window updates (0 = every headset frame)
    void Shutdown();   // release GPU things (session ending)
    bool grab = false; // tests: copy the next finished picture into grabbed (BGRA)
    std::vector<uint32_t> grabbed;
    int grabW = 0, grabH = 0;
    HWND Window() const { return hwnd; }

private:
    struct Sw {
        int64_t format = 0;
        uint32_t w = 0, h = 0, arraySize = 1, mips = 1, samples = 1;
        std::vector<ID3D11Texture2D*> imgs;
        std::vector<uint32_t> pending;
        int last = -1;
    };
    std::mutex mx;
    std::map<uint64_t, Sw> sws;
    bool on = false;
    double lastFrame = 0;
    // window (its own thread so the game's message loop doesn't matter)
    void StartWindow();
    void StopWindow();
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    // Borderless full screen over the whole monitor (taskbar too). Window thread only.
    void SetFullScreen(HWND window, bool on);
    bool isFullScreen = false;
    LONG styleBeforeFullScreen = 0;
    WINDOWPLACEMENT placeBeforeFullScreen{ sizeof(WINDOWPLACEMENT) };
    HANDLE thread = nullptr;
    volatile HWND hwnd = nullptr;
    volatile LONG clientW = 1280, clientH = 720, sized = 0, userClosed = 0;
    // GPU
    // GPU objects free themselves (ComPtr); ReleaseGpu() resets them all.
    template <class T> using Com = Microsoft::WRL::ComPtr<T>;
    Com<ID3D11Device> dev;
    Com<IDXGISwapChain1> chain;
    bool flipModel = false; // the window swapchain fell back to the flip model (see PrepareWindow)
    Com<ID3D11RenderTargetView> rtv;
    Com<ID3D11VertexShader> vs;
    Com<ID3D11PixelShader> ps, psSharpen;
    // Sharpening: the game's picture is drawn into this window-sized texture first, then sharpened into the window
    Com<ID3D11Texture2D> sharpTex;
    Com<ID3D11RenderTargetView> sharpRtv;
    Com<ID3D11ShaderResourceView> sharpSrv;
    UINT sharpW = 0, sharpH = 0;
    bool PrepareSharpen(UINT w, UINT h);
    Com<ID3D11Buffer> cb;
    Com<ID3D11SamplerState> samp;
    Com<ID3D11BlendState> blendOpaque, blendPremul;
    Com<ID3D11RasterizerState> rast;
    Com<ID3DDeviceContextState> state;
    Com<ID3D11Texture2D> eyeCopy;
    bool eyeMips = false; // eyeCopy has a mip chain (made each frame)
    Com<ID3D11ShaderResourceView> eyeSrv;
    D3D11_TEXTURE2D_DESC eyeDesc{};
    int64_t eyeFmt = 0;
    std::map<ID3D11Texture2D*, Com<ID3D11ShaderResourceView>> srvs; // keyed by the swapchain image (not owned)
    bool failed = false;
    PoseSmoother camSmooth;
    XrTime lastT = 0;
    bool InitGpu(ID3D11Device* d);
    void ReleaseGpu();
    ID3D11ShaderResourceView* Srv(ID3D11Texture2D* t, int64_t fmt);
    bool PrepareWindow(HWND h, float& W, float& H);
    void GrabIfAsked(ID3D11DeviceContext* ctx); // tests
    void FlatFrame(ID3D11DeviceContext* ctx, const std::vector<const XrCompositionLayerBaseHeader*>& layers, HWND h);
    const void* flatShown = nullptr; // the flat screen last shown (for the log)
};
