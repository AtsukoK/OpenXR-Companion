#pragma once
#include "engine.h"
#include "controller_silhouettes.h"
#include <wrl/client.h>

struct XrFns {
    PFN_xrEnumerateSwapchainFormats EnumerateSwapchainFormats = nullptr;
    PFN_xrCreateSwapchain CreateSwapchain = nullptr;
    PFN_xrDestroySwapchain DestroySwapchain = nullptr;
    PFN_xrEnumerateSwapchainImages EnumerateSwapchainImages = nullptr;
    PFN_xrAcquireSwapchainImage AcquireSwapchainImage = nullptr;
    PFN_xrWaitSwapchainImage WaitSwapchainImage = nullptr;
    PFN_xrReleaseSwapchainImage ReleaseSwapchainImage = nullptr;
};

// The game's graphics device and our upload helpers. GPU objects are held in ComPtr (they free themselves);
// Release() waits for our GPU work first, then drops them.
struct Gfx {
    template <class T> using Com = Microsoft::WRL::ComPtr<T>;
    static const int kVulkan = 2;
    int api = 0; // 0 none, 11 = D3D11, 12 = D3D12, kVulkan = Vulkan
    Com<ID3D11Device> d11;
    Com<ID3D11DeviceContext> ctx;
    Com<ID3D12Device> d12;
    Com<ID3D12CommandQueue> queue;
    // D3D12 uploads: a ring of command lists, so an upload never waits for the game's GPU work.
    // A slot is only waited for when it comes round again (three uploads later, normally long done).
    static const int kRing = 3;
    Com<ID3D12CommandAllocator> alloc[kRing];
    Com<ID3D12GraphicsCommandList> list[kRing];
    UINT64 slotFence[kRing]{};
    int slot = 0;
    Com<ID3D12Fence> fence;
    UINT64 fenceVal = 0;
    HANDLE ev = nullptr; // owned: closed in Release()

    // Vulkan: the game's device and queue (not ours, never destroyed), and our own command pool with a ring of
    // command buffers, each with a fence. slotFence[] / fenceVal number the submissions like on D3D12.
    struct Vk {
        VkInstance instance = VK_NULL_HANDLE;
        VkPhysicalDevice phys = VK_NULL_HANDLE;
        VkDevice device = VK_NULL_HANDLE;
        VkQueue queue = VK_NULL_HANDLE;
        uint32_t family = 0;
        VkPhysicalDeviceMemoryProperties mem{};
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer cmd[kRing]{};
        VkFence done[kRing]{};
        PFN_vkGetDeviceProcAddr GetDeviceProcAddr = nullptr;
        PFN_vkGetDeviceQueue GetDeviceQueue = nullptr;
        PFN_vkCreateCommandPool CreateCommandPool = nullptr;
        PFN_vkDestroyCommandPool DestroyCommandPool = nullptr;
        PFN_vkAllocateCommandBuffers AllocateCommandBuffers = nullptr;
        PFN_vkFreeCommandBuffers FreeCommandBuffers = nullptr;
        PFN_vkBeginCommandBuffer BeginCommandBuffer = nullptr;
        PFN_vkEndCommandBuffer EndCommandBuffer = nullptr;
        PFN_vkResetCommandBuffer ResetCommandBuffer = nullptr;
        PFN_vkCmdPipelineBarrier CmdPipelineBarrier = nullptr;
        PFN_vkCmdCopyBufferToImage CmdCopyBufferToImage = nullptr;
        PFN_vkQueueSubmit QueueSubmit = nullptr;
        PFN_vkCreateFence CreateFence = nullptr;
        PFN_vkDestroyFence DestroyFence = nullptr;
        PFN_vkWaitForFences WaitForFences = nullptr;
        PFN_vkResetFences ResetFences = nullptr;
        PFN_vkCreateBuffer CreateBuffer = nullptr;
        PFN_vkDestroyBuffer DestroyBuffer = nullptr;
        PFN_vkGetBufferMemoryRequirements GetBufferMemoryRequirements = nullptr;
        PFN_vkAllocateMemory AllocateMemory = nullptr;
        PFN_vkFreeMemory FreeMemory = nullptr;
        PFN_vkBindBufferMemory BindBufferMemory = nullptr;
        PFN_vkMapMemory MapMemory = nullptr;
        PFN_vkUnmapMemory UnmapMemory = nullptr;
        bool Load(const XrGraphicsBindingVulkanKHR& b); // false: something is missing, nothing kept
        void Free();                                    // our pool and fences (after the GPU is done with them)
    } vk;

    void WaitFence(UINT64 v); // until the GPU has passed v (no-op when it has)
    void Init(const void* bindingChain);
    void Release();
};

// One Vulkan staging buffer (host visible, mapped for its whole life).
struct VkStaging {
    VkBuffer buf = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    void* map = nullptr;
    VkDeviceSize size = 0;
    bool Ensure(Gfx& g, VkDeviceSize need); // reuses this buffer when big enough
    void Free(Gfx& g);
};

class Panel {
public:
    int w = 0, h = 0;
    XrSwapchain sc = XR_NULL_HANDLE;
    bool ready = false; // at least one image released
    bool Create(XrSession s, Gfx& g, const XrFns& f, int w, int h);
    bool Upload(Gfx& g, const XrFns& f, const std::vector<uint32_t>& bgraPremul);
    void Destroy(const XrFns& f);

private:
    bool swapRB = false;
    std::vector<void*> imgs;
    Gfx::Com<ID3D12Resource> upload[Gfx::kRing]; // D3D12: one staging buffer per ring slot of this panel
    UINT64 uploadFence[Gfx::kRing]{};
    UINT64 uploadSize[Gfx::kRing]{};
    int uploadNext = 0;
    ID3D12Fence* fence = nullptr; // the Gfx fence (outlives the panel, not owned), for Destroy
    // Vulkan: swapchain images, staging buffers (ring like upload[]), and the Gfx they belong to (for Destroy;
    // the session's Gfx outlives its panels).
    std::vector<VkImage> vkImgs;
    VkStaging vkUp[Gfx::kRing];
    Gfx* vkGfx = nullptr;
    bool UploadVulkan(Gfx& g, VkImage img, const uint32_t* src);
};

// CPU drawing (GDI+), output is premultiplied BGRA.
void DrawWheel(std::vector<uint32_t>& out, int size, const Profile& p, const WheelView& v);
void DrawToast(std::vector<uint32_t>& out, int w, int h, const std::string& text, const Style& st);
// The guided setup card: "title\nbody\nfooter".
void DrawGuide(std::vector<uint32_t>& out, int w, int h, const std::string& text, const Style& st);
void DrawKeyboard(std::vector<uint32_t>& out, int w, int h, const KeyboardView& kb, const Style& st);
void DrawWrist(std::vector<uint32_t>& out, int size, const Profile& p, const WristStyle& w, const WristView& v);
// One hand's binding cards (each at its place in the picture), and the presses strip of the wrist panels.
void DrawBindingLabels(std::vector<uint32_t>& out, int w, int h, const BindingLabelsView& v, const Style& st);
void DrawPressFeed(std::vector<uint32_t>& out, int w, int h, const PressFeedView& v, const Style& st);
void DrawFinger(std::vector<uint32_t>& out, int w, int h, const Style& st);
void DrawCursor(std::vector<uint32_t>& out, int size, int level, const Style& st);
void DrawMarkers(std::vector<uint32_t>& out, const CalibrationMarkers& v, const Style& st);
void DrawGrabHint(std::vector<uint32_t>& out, int W, int H, const std::string& label, bool active, const Style& st);
void DrawPointerDot(std::vector<uint32_t>& out, int size, const Style& st);
void DrawBeam(std::vector<uint32_t>& out, int w, int h, const Style& st);
void DrawShutdown();
// The in-game settings menu (rows placed by MenuLayout).
void DrawMenu(std::vector<uint32_t>& out, int w, int h, const MenuView& v, const Style& st);
// Buttons in a grid (see ListLayout); labels may hold a second line after '\n'.
void DrawList(std::vector<uint32_t>& out, int w, int h, const std::string& title, const std::vector<std::string>& labels, int cols,
              int hover, int pressed, const Style& st);
