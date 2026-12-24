// Hosts Xenia's GPU emulation (Vulkan backend) inside the runtime.
//
// Xenia's command processor, shader translator, texture / render-target caches
// and presenter are used unchanged. This file provides the few emulator
// services they expect (see runtime/xenia_shim): guest memory, host threads
// that can run the title's interrupt callback, and the "processor" that runs it.
//
// The renderer reads and writes physical memory through its own mapping, which is
// never protected. Pages it caches are write-watched in the title's views: the
// first CPU write invalidates the GPU copy (Xenia's scheme, see xe::Memory).
#include "wet_version.h"
#include "gpu/renderer.h"
#include "game.h"
#include "fnc_fighterlab.h"
#include "options.h"
#include "os.h"
#include "input.h"
#include "achievements.h"
#include "keybinds.h"
#include "gpu_info.h"
#include "photo.h"
#include "music.h"
#include <map>
#include <ctime>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "xenia/base/cvar.h"
#include "xenia/gpu/render_target_cache.h"
#include "third_party/cpptoml/include/cpptoml.h"
#include <sstream>
#include "xenia/base/logging.h"
#include "xenia/base/system.h"
#include "xenia/cpu/processor.h"
#include "xenia/gpu/command_processor.h"
#include "xenia/gpu/graphics_system.h"
#include "xenia/gpu/register_file.h"
#include "xenia/gpu/registers.h"
#include "xenia/gpu/vulkan/vulkan_graphics_system.h"
#if WET_HAVE_D3D12
#include "xenia/gpu/d3d12/d3d12_graphics_system.h"
#include "xenia/gpu/d3d12/pipeline_cache.h"
#include "xenia/gpu/d3d12/wet_colour.h"
#include "xenia/gpu/d3d12/wet_readback.h"
#endif
#include "xenia/kernel/kernel_state.h"
#include "xenia/memory.h"
#include "xenia/ui/presenter.h"
#if XE_PLATFORM_WIN32
#include "xenia/base/platform_win.h"
#include "xenia/ui/window.h"
#include "xenia/ui/window_listener.h"
#include "xenia/ui/windowed_app_context_win.h"
#include "xenia/ui/window_win.h"
#include "xenia/ui/imgui_dialog.h"
#include "xenia/ui/imgui_drawer.h"
#include "xenia/ui/immediate_drawer.h"
#include "third_party/imgui/imgui.h"
#include "gpu/fnc_menu.h"
#endif

DECLARE_bool(log_to_stdout);
DECLARE_bool(host_present_from_non_ui_thread);
DECLARE_int32(log_level);
DECLARE_bool(gpu_allow_invalid_fetch_constants);
DECLARE_int32(draw_resolution_scale_x);
DECLARE_int32(draw_resolution_scale_y);
#if WET_HAVE_D3D12
DECLARE_bool(d3d12_allow_variable_refresh_rate_and_tearing);
DECLARE_string(render_target_path_d3d12);
#endif
DECLARE_bool(vulkan_allow_present_mode_immediate);
DECLARE_uint32(texture_cache_memory_limit_soft);
DECLARE_uint32(texture_cache_memory_limit_hard);
DECLARE_uint32(texture_cache_memory_limit_render_to_texture);
DECLARE_path(dump_shaders);
DECLARE_path(log_file);

// ---------------------------------------------------------------------------
// Shim implementations
// ---------------------------------------------------------------------------
namespace
{
    struct Watch
    {
        xe::Memory::PhysicalMemoryInvalidationCallback callback;
        void* context;
    };
    std::mutex s_watchLock;
    std::vector<std::unique_ptr<Watch>> s_watches;

    thread_local xe::kernel::XThread* t_xthread = nullptr;

    void OnPhysicalWrite(uint32_t physStart, uint32_t length)
    {
        // Like Xenia's PhysicalHeap::TriggerCallbacks: the callbacks may invalidate
        // a wider range than the written page (up to 256 KB around it); unwatching
        // what all of them invalidated saves a fault per neighbouring page.
        // All under s_watchLock, which EnablePhysicalMemoryAccessCallbacks takes
        // too: otherwise the GPU thread could upload a neighbouring page again and
        // watch it between the callbacks and the unwatch below, which then removed
        // that new watch. The GPU kept that page as valid with nothing watching
        // it, so the game's later writes never reached the GPU (NeverDead: models
        // drawn from stale data after pausing until a restart, mostly on Proton).
        std::lock_guard lock(s_watchLock);
        if (s_watches.empty())
            return;
        uint64_t first = 0, last = UINT32_MAX;
        for (auto& w : s_watches)
        {
            auto r = w->callback(w->context, physStart, length, false);
            first = std::max<uint64_t>(first, r.first);
            last = std::min<uint64_t>(last, uint64_t(r.first) + std::max<uint32_t>(r.second, 1) - 1);
        }
        uint64_t reqLast = uint64_t(physStart) + length - 1;
        first = std::min<uint64_t>(first, physStart);
        last = std::max<uint64_t>(last, reqLast);
        constexpr uint64_t kMaxExcess = 4 * 1024 * 1024;
        first = std::max<uint64_t>(first, physStart & ~(kMaxExcess - 1));
        last = std::min<uint64_t>(last, reqLast | (kMaxExcess - 1));
        if (first < physStart || last > reqLast)
            wet::renderer_host::UnwatchPhysical(uint32_t(first), uint32_t(last - first + 1));
    }
}

namespace xe
{
    void* Memory::RegisterPhysicalMemoryInvalidationCallback(PhysicalMemoryInvalidationCallback callback,
                                                             void* callback_context)
    {
        std::lock_guard lock(s_watchLock);
        s_watches.push_back(std::make_unique<Watch>(Watch{ callback, callback_context }));
        return s_watches.back().get();
    }

    void Memory::UnregisterPhysicalMemoryInvalidationCallback(void* callback_handle)
    {
        std::lock_guard lock(s_watchLock);
        for (auto it = s_watches.begin(); it != s_watches.end(); ++it)
            if (it->get() == callback_handle)
            {
                s_watches.erase(it);
                return;
            }
    }

    void Memory::EnablePhysicalMemoryAccessCallbacks(uint32_t physical_address, uint32_t length,
                                                     bool enable_invalidation_notifications, bool)
    {
        if (enable_invalidation_notifications)
        {
            std::lock_guard lock(s_watchLock);   // see OnPhysicalWrite
            wet::renderer_host::WatchPhysical(physical_address, length);
        }
    }

    // No native message boxes: log and carry on (FatalError aborts afterwards).
    void ShowSimpleMessageBox(SimpleMessageBoxType type, std::string_view message)
    {
        std::string text = "Xenia GPU: ";
        text.append(message);
        wet::renderer_host::Log(text.c_str());
    }
    void LaunchWebBrowser(const std::string_view) {}
    void LaunchFileExplorer(const std::filesystem::path&) {}

    namespace cpu
    {
        uint64_t Processor::ExecuteInterrupt(ThreadState* thread_state, uint32_t address, uint64_t args[],
                                             size_t arg_count)
        {
            return wet::renderer_host::CallInterrupt(thread_state, address, args, arg_count);
        }
    }

    namespace kernel
    {
        XThread* XThread::GetCurrentThread() { return t_xthread; }

        void XThread::SetActiveCpu(uint32_t cpu)
        {
            if (thread_state_)
                wet::renderer_host::SetActiveCpu(thread_state_, cpu);
        }

        struct XHostThread::Impl
        {
            std::mutex lock;
            std::condition_variable cv;
            bool done = false;
        };

        XHostThread::~XHostThread() = default;

        void XHostThread::Entry(void* p)
        {
            auto* self = static_cast<XHostThread*>(p);
            auto impl = self->impl_;
            self->thread_state_ = static_cast<cpu::ThreadState*>(wet::renderer_host::AdoptThread(self->name_.c_str()));
            t_xthread = self;
            self->host_fn_();
            t_xthread = nullptr;
            std::lock_guard lock(impl->lock);
            impl->done = true;
            impl->cv.notify_all();
        }

        X_STATUS XHostThread::Create()
        {
            impl_ = std::make_shared<Impl>();
            wet::renderer_host::StartThread(&XHostThread::Entry, this, name_.c_str());
            return X_STATUS_SUCCESS;
        }

        X_STATUS XHostThread::Wait(uint32_t, uint32_t, uint32_t, uint64_t*)
        {
            if (!impl_)
                return X_STATUS_SUCCESS;
            std::unique_lock lock(impl_->lock);
            impl_->cv.wait(lock, [&] { return impl_->done; });
            return X_STATUS_SUCCESS;
        }
    }
}

// ---------------------------------------------------------------------------
// The renderer
// ---------------------------------------------------------------------------
namespace
{
#if GAME_FNC
    // Fight Night's button icons are redrawn to match the controller (fnc_prompts.cpp), and
    // the top gore levels paint over its blood textures (gore_paint.h). The check on every draw
    // costs a little, so it's only there once one of them has been wanted.
    void WatchTextures()
    {
        static std::atomic<float> s_gore{ 0.0f };
        static std::atomic<int> s_prompts{ 0 };
        const int gore = wet::options::Gore(), prompts = wet::renderer_host::WantedPrompts();
        const float amount = gore >= 64 ? 1.0f : gore >= 32 ? 0.55f : 0.0f;
        const bool changed = s_gore.exchange(amount) != amount;
        if (s_prompts.exchange(prompts) == prompts && !changed)
            return;
        xe::gpu::wet_texture_seen = [](uint32_t phys, uint8_t* data, uint32_t format, uint32_t w, uint32_t h,
                                       bool tiled, uint32_t endian, uint32_t pitch, uint32_t mipPhys, uint8_t* mipData,
                                       uint32_t mipSize, uint32_t baseSize) {
            wet::renderer_host::PromptTextureSeen(phys, data, format, w, h, tiled, endian, pitch, baseSize,
                                                  s_prompts.load(std::memory_order_relaxed));
            wet::renderer_host::BloodTextureSeen(phys, data, format, w, h, tiled, endian, mipPhys, mipData, mipSize,
                                                 baseSize, s_gore.load(std::memory_order_relaxed));
        };
        xe::gpu::wet_texture_recheck = true;
    }
#endif

    std::unique_ptr<xe::Memory> s_memory;
    std::unique_ptr<xe::cpu::Processor> s_processor;
    std::unique_ptr<xe::kernel::KernelState> s_kernel;
    std::unique_ptr<xe::gpu::GraphicsSystem> s_graphics;
    uint32_t s_resolutionScale = 1;   // rendering resolution = 1280x720 x this

    // Width / height of the main monitor (16:9 if unknown).
    float ScreenAspect()
    {
#if XE_PLATFORM_WIN32
        int x, y, w, h;
        if (!wet::os::GameDisplayRect(x, y, w, h))
            w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
        if (w > 0 && h > 0)
            return float(w) / float(h);
#endif
        return 16.0f / 9.0f;
    }
    const char* s_backend = "Vulkan";
    std::atomic<bool> s_running{ false };

#if XE_PLATFORM_WIN32
    // The game window: Xenia's Win32 window and app context, on their own UI thread.
    struct GameWindow : xe::ui::WindowListener
    {
        std::unique_ptr<xe::ui::Win32WindowedAppContext> app;
        std::unique_ptr<xe::ui::Window> window;
        std::mutex lock;
        std::condition_variable cv;
        bool ready = false, ok = false;

        void OnClosing(xe::ui::UIEvent&) override
        {
            wet::renderer_host::Log("Window closed: exiting");
            wet::renderer_host::ExitProcess();
        }

        static void Thread(void* p)
        {
            auto* self = static_cast<GameWindow*>(p);
            self->app = std::make_unique<xe::ui::Win32WindowedAppContext>(GetModuleHandleW(nullptr), SW_SHOWNORMAL);
            bool ok = self->app->Initialize();
            if (ok)
            {
                uint32_t height = s_resolutionScale >= 2 ? 1080 : 720;
                float aspect = wet::options::Widescreen() ? std::max(16.0f / 9.0f, ScreenAspect()) : 16.0f / 9.0f;
                self->window = xe::ui::Window::Create(*self->app, GAME_FNC_TU2 ? "Fight Night Champion (recompiled) - Title Update" : "Fight Night Champion (recompiled)", uint32_t(height * aspect + 0.5f),
                                                      height);
                ok = self->window && (self->window->AddListener(self), self->window->Open());
                // On the chosen display (fightnight.ini monitor): centred there, so
                // fullscreen (which uses the window's display) goes there too.
                int mx, my, mw, mh;
                if (ok && !wet::options::Monitor().empty() && wet::os::GameDisplayRect(mx, my, mw, mh))
                {
                    HWND hwnd = static_cast<xe::ui::Win32Window*>(self->window.get())->hwnd();
                    RECT r;
                    GetWindowRect(hwnd, &r);
                    int ww = std::min<int>(r.right - r.left, mw), wh = std::min<int>(r.bottom - r.top, mh);
                    SetWindowPos(hwnd, nullptr, mx + (mw - ww) / 2, my + (mh - wh) / 2, ww, wh,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
            }
            {
                std::lock_guard l(self->lock);
                self->ready = true;
                self->ok = ok;
                self->cv.notify_all();
            }
            if (ok)
                self->app->RunMainMessageLoop();
            wet::renderer_host::ExitProcess();
        }

        // Repaints the window at 60 Hz from its own thread (WM_PAINT), so presentation
        // never depends on a single paint request getting through.
        static void RepaintThread(void* p)
        {
            auto* self = static_cast<GameWindow*>(p);
            // Repaint at (a little above) the guest vblank rate, so the window
            // shows every frame at 120/144 FPS too (it was a fixed 16 ms).
            auto next = std::chrono::steady_clock::now();
            for (;;)
            {
                uint32_t hz = std::max<uint32_t>(xe::gpu::wet_vsync_hz.load(), 60);
                next += std::chrono::microseconds(1000000 / (hz + hz / 8));
                auto now = std::chrono::steady_clock::now();
                if (next < now)
                    next = now;
                else
                    std::this_thread::sleep_until(next);
                if (self->window)
                    self->window->RequestPaint();
#if WET_HAVE_D3D12
                // Every 10 s: draws skipped while their shader was compiling.
                static auto lastReport = std::chrono::steady_clock::now();
                static uint64_t reported = 0;
                if (now - lastReport > std::chrono::seconds(10))
                {
                    lastReport = now;
                    uint64_t skipped = xe::gpu::d3d12::wet_skipped_draws.load();
                    if (skipped != reported)
                    {
                        char text[128];
                        std::snprintf(text, sizeof(text), "Renderer: %llu draws skipped while their shaders compiled (%llu in total)",
                                      (unsigned long long)(skipped - reported), (unsigned long long)skipped);
                        wet::renderer_host::Log(text);
                        reported = skipped;
                    }
                }
#endif
            }
        }

        bool Open()
        {
            wet::renderer_host::StartThread(&GameWindow::Thread, this, "UI");
            std::unique_lock l(lock);
            cv.wait(l, [&] { return ready; });
            return ok;
        }
    };
    GameWindow* s_window = nullptr;

    // ---- Settings overlay (F1) and FPS counter, drawn with Xenia's Dear ImGui ----
    std::unique_ptr<xe::ui::ImmediateDrawer> s_immediateDrawer;
    std::unique_ptr<xe::ui::ImGuiDrawer> s_imgui;
    std::atomic<bool> s_overlayOpen{ false };
    std::atomic<float> s_quitHold{ -1.0f };   // pause menu quit hint (SetQuitHold)
    class OverlayDialog;
    OverlayDialog* s_overlay = nullptr;   // UI thread only
    bool s_nisUnsupported = false;        // UI thread only

    // Achievement pop-ups and icons (UI thread only).
    constexpr double kPopupSeconds = 6.0;
    bool s_popupActive = false;
    wet::achievements::Achievement s_popup;
    std::chrono::steady_clock::time_point s_popupStart;
    std::map<uint32_t, std::unique_ptr<xe::ui::ImmediateTexture>> s_icons;

    xe::ui::ImmediateTexture* AchievementIcon(uint32_t imageId)
    {
        auto it = s_icons.find(imageId);
        if (it != s_icons.end())
            return it->second.get();
        std::unique_ptr<xe::ui::ImmediateTexture> texture;
        auto png = wet::achievements::Image(imageId);
        int w = 0, h = 0, n = 0;
        if (!png.empty() && s_immediateDrawer)
            if (stbi_uc* rgba = stbi_load_from_memory(png.data(), int(png.size()), &w, &h, &n, 4))
            {
                texture = s_immediateDrawer->CreateTexture(uint32_t(w), uint32_t(h),
                                                           xe::ui::ImmediateTextureFilter::kLinear, false, rgba);
                stbi_image_free(rgba);
            }
        auto* raw = texture.get();
        s_icons[imageId] = std::move(texture);
        return raw;
    }

    bool PopupPending()
    {
        return s_popupActive || (wet::options::AchievementPopups() && wet::achievements::HasPopup());
    }

    // Post-processing from the options (UI thread).
    void ApplyPostProcessing()
    {
        xe::gpu::wet_film_grain = float(wet::options::FilmGrain()) / 100.0f;
        xe::gpu::wet_force_aniso = wet::options::AnisotropicFiltering();
#if WET_HAVE_D3D12
        xe::gpu::d3d12::wet_async_pipelines = wet::options::AsyncShaders();
        xe::gpu::d3d12::wet_brightness = wet::options::Brightness();
        xe::gpu::d3d12::wet_contrast = wet::options::Contrast();
        xe::gpu::d3d12::wet_gamma = wet::options::Gamma();
        xe::gpu::d3d12::wet_saturation = wet::options::Saturation();
#endif
        if (!s_graphics)
            return;
        if (auto* cp = s_graphics->command_processor())
            cp->SetDesiredSwapPostEffect(xe::gpu::CommandProcessor::SwapPostEffect(wet::options::Antialiasing()));
        if (auto* presenter = s_graphics->presenter())
        {
            auto config = presenter->GetGuestOutputPaintConfigFromUIThread();
            config.SetEffect(xe::ui::Presenter::GuestOutputPaintConfig::Effect(wet::options::Filter()));
            config.SetNisSharpness(float(wet::options::Sharpness()) / 100.0f);
            presenter->SetGuestOutputPaintConfigFromUIThread(config);
            s_nisUnsupported = !presenter->IsNisSupported();
        }
    }

    wet::menu::Menu s_menu;   // UI thread only

    // What the F1 menu asks of this file.
    void SetUpMenu()
    {
        s_menu.host.applyPicture = ApplyPostProcessing;
        s_menu.host.watchTextures = WatchTextures;
        s_menu.host.close = [] { s_overlayOpen = false; };
        s_menu.host.quit = [] {
            wet::renderer_host::Log("Quit to desktop (settings)");
            wet::renderer_host::ExitProcess();
        };
        s_menu.host.isFullscreen = [] { return s_window && s_window->window && s_window->window->IsFullscreen(); };
        s_menu.host.setFullscreen = [](bool on) {
            // Not while painting: switching resizes the swap chain the
            // presenter is drawing into (that crashed in the driver).
            s_window->app->CallInUIThreadDeferred([on] { s_window->window->SetFullscreen(on); });
        };
        s_menu.host.nisMissing = [] { return s_nisUnsupported; };
        s_menu.host.icon = [](uint32_t image) { return reinterpret_cast<ImTextureID>(AchievementIcon(image)); };
    }

    class OverlayDialog final : public xe::ui::ImGuiDialog
    {
    public:
        explicit OverlayDialog(xe::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

    protected:
        void OnClose() override { s_overlay = nullptr; }

        void OnDraw(ImGuiIO& io) override
        {
            // Readable at any window size. The lettering is the F1 menu's (gpu/fnc_menu.h).
            const float scale = std::max(1.5f, io.DisplaySize.y / 540.0f), k = wet::menu::Menu::ScaleOf(io);
            wet::menu::Menu::Style(io, k);
            if (!s_overlayOpen)
                io.FontGlobalScale *= kSmall;   // the frame rate, pop-ups and hints

            UpdateFps();
            if (wet::options::ShowFps())
            {
                ImGui::SetNextWindowPos(ImVec2(8 * scale, 8 * scale));
                ImGui::SetNextWindowBgAlpha(0.45f);
                ImGui::Begin("##fps", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoNav);
                if (s_overlayOpen)
                    ImGui::SetWindowFontScale(kSmall);
                ImGui::TextColored(ImVec4(0.96f, 0.70f, 0.21f, 1.0f), "%.0f FPS", fps_);
                ImGui::End();
            }

            DrawPopup(io, scale);

            if (s_overlayOpen)
            {
                s_menu.FeedPad(io);
                if (s_overlayOpen)
                    s_menu.Draw(io);
            }
            else
            {
                s_menu.Closed();
                DrawQuitHint(io, scale);
                DrawPhoto(io, scale);
            }

            if (!s_overlayOpen && !wet::options::ShowFps() && !PopupPending() && s_quitHold < 0 &&
                !wet::photo::Active() && wet::photo::Toast().empty())
                Close();
        }

    private:
        static constexpr float kSmall = 0.8f;

        void UpdateFps()
        {
            auto now = std::chrono::steady_clock::now();
            uint32_t frames = s_graphics && s_graphics->command_processor() ? s_graphics->command_processor()->wet_swap_count() : 0;
            double dt = std::chrono::duration<double>(now - fpsStart_).count();
            if (dt >= 0.5)
            {
                fps_ = (frames - fpsFrames_) / dt;
                fpsFrames_ = frames;
                fpsStart_ = now;
            }
        }

        void DrawPopup(ImGuiIO& io, float scale)
        {
            if (!s_popupActive)
            {
                if (!wet::options::AchievementPopups())
                {
                    wet::achievements::Achievement skip;
                    while (wet::achievements::PopPopup(skip)) {}
                    return;
                }
                if (!wet::achievements::PopPopup(s_popup))
                    return;
                s_popupActive = true;
                s_popupStart = std::chrono::steady_clock::now();
            }
            double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - s_popupStart).count();
            if (t >= kPopupSeconds)
            {
                s_popupActive = false;
                return;
            }
            float alpha = float(std::min({ t / 0.3, (kPopupSeconds - t) / 0.5, 1.0 }));
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
            ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 24 * scale), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
            ImGui::SetNextWindowBgAlpha(0.85f);
            ImGui::Begin("##achievement", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                             ImGuiWindowFlags_NoSavedSettings);
            if (auto* icon = AchievementIcon(s_popup.imageId))
            {
                float size = 40 * scale;
                ImGui::Image(reinterpret_cast<ImTextureID>(icon), ImVec2(size, size));
                ImGui::SameLine();
            }
            ImGui::BeginGroup();
            ImGui::TextColored(ImVec4(0.96f, 0.70f, 0.21f, 1.0f), "Achievement unlocked - %uG", s_popup.gamerscore);
            ImGui::TextUnformatted(s_popup.name.c_str());
            if (!s_popup.description.empty())
                ImGui::TextDisabled("%s", s_popup.description.c_str());
            ImGui::EndGroup();
            ImGui::End();
            ImGui::PopStyleVar(2);
        }

        // Photo mode's controls (bottom left) and messages such as "Screenshot saved"
        // (top middle). Screenshots are taken from the game's output, without these.
        static void DrawPhoto(ImGuiIO& io, float scale)
        {
            std::string toast = wet::photo::Toast();
            auto st = wet::photo::GetStatus();
            if (!st.active && toast.empty())
                return;
            float em = ImGui::GetFontSize();
            const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
            if (!toast.empty())
            {
                ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, em * 1.5f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
                ImGui::SetNextWindowBgAlpha(0.85f);
                ImGui::Begin("##toast", nullptr, flags);
                ImGui::TextUnformatted(toast.c_str());
                ImGui::End();
            }
            if (!st.active)
                return;
            ImGui::SetNextWindowPos(ImVec2(em, io.DisplaySize.y - em), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
            ImGui::SetNextWindowBgAlpha(0.55f);
            ImGui::Begin("##photo", nullptr, flags);
            ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.35f, 1.0f), "PHOTO MODE");
            ImGui::SameLine();
            ImGui::TextDisabled("  FOV %.0f%s", st.fov, st.fast ? "  - fast" : "");
            ImGui::Spacing();
            auto row = [](const char* what, const char* keys, const char* pad) {
                ImGui::TextUnformatted(what);
                ImGui::SameLine(ImGui::GetFontSize() * 7);
                ImGui::TextDisabled("%s", keys);
                ImGui::SameLine(ImGui::GetFontSize() * 17);
                ImGui::TextDisabled("%s", pad);
            };
            row("Move", "WASD", "Left stick");
            row("Look", "Mouse", "Right stick");
            row("Up / down", "E / Q", "RB / LB");
            row("Faster", "Hold Shift", "Hold L3");
            row("Zoom in / out", "Left / right click", "RT / LT");
            row(st.hudHidden ? "Show HUD" : "Hide HUD", "Y", "Y");
            row("Screenshot", "Space or F12", "A");
            row("Reset camera", "X", "X");
            row("Exit", "Esc or F5", "B or L3 + R3");
            ImGui::End();
        }

        // Pause menu: "Hold Back to quit to desktop", with the hold's progress.
        static void DrawQuitHint(ImGuiIO& io, float scale)
        {
            float progress = s_quitHold;
            if (progress < 0)
                return;
            float em = ImGui::GetFontSize();
            ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y - em * 2.5f), ImGuiCond_Always,
                                    ImVec2(0.5f, 1.0f));
            ImGui::SetNextWindowBgAlpha(progress > 0 ? 0.9f : 0.6f);
            ImGui::Begin("##quit", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings);
            // A small "exit door" icon: a frame with an arrow out of it.
            ImDrawList* draw = ImGui::GetWindowDrawList();
            ImVec2 p = ImGui::GetCursorScreenPos();
            float s = em, t = std::max(1.0f, em * 0.09f);
            ImU32 col = ImGui::GetColorU32(progress > 0 ? ImVec4(0.95f, 0.35f, 0.35f, 1.0f) : ImVec4(0.92f, 0.92f, 0.93f, 1.0f));
            draw->AddLine(ImVec2(p.x + s * 0.55f, p.y + s * 0.1f), ImVec2(p.x + s * 0.1f, p.y + s * 0.1f), col, t);
            draw->AddLine(ImVec2(p.x + s * 0.1f, p.y + s * 0.1f), ImVec2(p.x + s * 0.1f, p.y + s * 0.9f), col, t);
            draw->AddLine(ImVec2(p.x + s * 0.1f, p.y + s * 0.9f), ImVec2(p.x + s * 0.55f, p.y + s * 0.9f), col, t);
            draw->AddLine(ImVec2(p.x + s * 0.38f, p.y + s * 0.5f), ImVec2(p.x + s * 0.95f, p.y + s * 0.5f), col, t);
            draw->AddLine(ImVec2(p.x + s * 0.75f, p.y + s * 0.3f), ImVec2(p.x + s * 0.95f, p.y + s * 0.5f), col, t);
            draw->AddLine(ImVec2(p.x + s * 0.75f, p.y + s * 0.7f), ImVec2(p.x + s * 0.95f, p.y + s * 0.5f), col, t);
            ImGui::Dummy(ImVec2(s, s));
            ImGui::SameLine();
            auto pads = wet::ConnectedControllers();
            bool keyboard = std::all_of(pads.begin(), pads.end(), [](const std::string& n) { return n.empty(); });
            ImGui::Text("Hold %s to quit to desktop", keyboard ? "Backspace" : "Back");
            if (progress > 0)
            {
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.784f, 0.063f, 0.18f, 1.0f));
                ImGui::ProgressBar(std::min(progress, 1.0f), ImVec2(-FLT_MIN, em * 0.3f), "");
                ImGui::PopStyleColor();
            }
            ImGui::End();
        }

        double fps_ = 0;
        uint32_t fpsFrames_ = 0;
        std::chrono::steady_clock::time_point fpsStart_ = std::chrono::steady_clock::now();
    };

    // UI thread: make sure the overlay dialog exists if anything needs drawing.
    void UpdateOverlay()
    {
        if (!s_imgui)
            return;
        if (!s_overlay && (s_overlayOpen || wet::options::ShowFps() || PopupPending() || s_quitHold >= 0 ||
                           wet::photo::Active() || !wet::photo::Toast().empty()))
            s_overlay = new OverlayDialog(s_imgui.get());
    }

    // UI thread, after the presenter is attached.
    void SetUpOverlay()
    {
        auto* presenter = s_graphics->presenter();
        s_immediateDrawer = s_graphics->provider()->CreateImmediateDrawer();
        if (!s_immediateDrawer)
        {
            wet::renderer_host::Log("Renderer: no immediate drawer - settings overlay unavailable");
            return;
        }
        s_immediateDrawer->SetPresenter(presenter);
        s_imgui = std::make_unique<xe::ui::ImGuiDrawer>(s_window->window.get(), 64);
        if (!wet::menu::LoadFonts(s_imgui->GetIO()))   // before the font texture is made
            wet::renderer_host::Log("Overlay: the menu's lettering couldn't be loaded");
        SetUpMenu();
        s_imgui->SetPresenterAndImmediateDrawer(presenter, s_immediateDrawer.get());
        ApplyPostProcessing();
        if (wet::options::Fullscreen())
            s_window->app->CallInUIThreadDeferred([] { s_window->window->SetFullscreen(true); });
        UpdateOverlay();
    }
#endif

    // F8 burst capture: every newly presented frame for the next 48 frames, kept in
    // memory while capturing (so saving doesn't slow the capture), then written as

    // WET_PASS_PROBE_AT=<seconds>: at that time, switch off each drawing pass
    // (by shader) in turn for a few frames and measure the centre column of the
    // picture - for the dark line down the middle at 1440p / 4K. One line per
    // pass in fightnight.log ("PASS PROBE: ..."); the pass whose removal takes the
    // line away is the one that makes it. Stand still while it runs (~20 s).
    struct ProbeMetric { double centre = 0, control = 0, mean = 0; bool ok = false; };

    ProbeMetric MeasureCentre()
    {
        ProbeMetric m;
        xe::ui::Presenter* presenter = s_graphics ? s_graphics->presenter() : nullptr;
        xe::ui::RawImage img;
        if (!presenter || !presenter->CaptureGuestOutput(img) || img.width < 64 || img.height < 8)
            return m;
        auto lum = [&](uint32_t x, uint32_t y) {
            const uint8_t* p = img.data.data() + y * img.stride + x * 4;
            return (p[0] + p[1] + p[2]) / 3.0;
        };
        uint32_t c = img.width / 2 - 1, k = img.width / 2 - 41;
        double sc = 0, sk = 0, sm = 0;
        for (uint32_t y = 0; y < img.height; y++)
        {
            sc += lum(c, y) - (lum(c - 1, y) + lum(c + 1, y)) / 2;
            sk += lum(k, y) - (lum(k - 1, y) + lum(k + 1, y)) / 2;
            sm += lum(c + 20, y);
        }
        m.centre = sc / img.height;
        m.control = sk / img.height;
        m.mean = sm / img.height;
        m.ok = true;
        return m;
    }

    void WaitSwaps(uint32_t n)
    {
        auto* cp = s_graphics ? s_graphics->command_processor() : nullptr;
        if (!cp)
            return;
        uint32_t start = cp->wet_swap_count();
        auto t0 = std::chrono::steady_clock::now();
        while (cp->wet_swap_count() - start < n && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(2))
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    void PassProbeThread(void*)
    {
        char text[256];
        {
            std::lock_guard lock(xe::gpu::wet_shaders_lock);
            xe::gpu::wet_shaders_seen.clear();
        }
        xe::gpu::wet_collect_shaders = true;
        WaitSwaps(3);
        xe::gpu::wet_collect_shaders = false;
        std::vector<std::pair<uint64_t, uint32_t>> shaders;
        {
            std::lock_guard lock(xe::gpu::wet_shaders_lock);
            shaders.assign(xe::gpu::wet_shaders_seen.begin(), xe::gpu::wet_shaders_seen.end());
        }
        std::snprintf(text, sizeof(text), "PASS PROBE: %zu shaders in use", shaders.size());
        wet::renderer_host::Log(text);
        for (int i = 0; i < 3; i++)
        {
            WaitSwaps(2);
            ProbeMetric m = MeasureCentre();
            std::snprintf(text, sizeof(text), "PASS PROBE: nothing skipped: centre %.2f (control %.2f, brightness %.0f)",
                          m.centre, m.control, m.mean);
            wet::renderer_host::Log(text);
        }
        for (auto& [hash, count] : shaders)
        {
            xe::gpu::wet_skip_shader = hash;
            WaitSwaps(4);
            ProbeMetric m = MeasureCentre();
            xe::gpu::wet_skip_shader = 0;
            std::snprintf(text, sizeof(text),
                          "PASS PROBE: skip %016llX (%u draws in 3 frames): centre %.2f (control %.2f, brightness %.0f)",
                          (unsigned long long)hash, count, m.centre, m.control, m.mean);
            wet::renderer_host::Log(text);
            WaitSwaps(2);
        }
        wet::renderer_host::Log("PASS PROBE: done");
    }

    // frames/burst_<run>_<index>_swap<count>.png.
    std::atomic<bool> s_burstRunning{ false };

    void BurstThread(void*)
    {
        static int run = 0;
        run++;
        struct Shot { uint32_t swap; xe::ui::RawImage image; };
        wet::renderer_host::StartWatchTrace();
        std::vector<Shot> shots;
        uint32_t last = 0xFFFFFFFF;
        // WET_BURST_FRAMES=<n> (default 48) and WET_BURST_SCALE=<1..4> (each
        // frame shrunk by that factor, so a long burst at 4K fits in memory:
        // 360 frames at 2 = 1920x1080, about 3 GB while capturing).
        size_t wantFrames = 48;
        if (const char* v = std::getenv("WET_BURST_FRAMES"))
            wantFrames = std::clamp<size_t>(size_t(std::atoi(v)), 1, 2000);
        uint32_t scale = 1;
        if (const char* v = std::getenv("WET_BURST_SCALE"))
            scale = std::clamp<uint32_t>(uint32_t(std::atoi(v)), 1, 4);
        auto start = std::chrono::steady_clock::now();
        auto limit = std::chrono::seconds(10 + wantFrames / 15);
        while (shots.size() < wantFrames && std::chrono::steady_clock::now() - start < limit)
        {
            auto* cp = s_graphics ? s_graphics->command_processor() : nullptr;
            xe::ui::Presenter* presenter = s_graphics ? s_graphics->presenter() : nullptr;
            uint32_t swap = cp ? cp->wet_swap_count() : 0;
            if (!presenter || swap == last)
            {
                std::this_thread::sleep_for(std::chrono::microseconds(500));
                continue;
            }
            last = swap;
            wet::renderer_host::TraceEvent('C', swap, uint32_t(shots.size()));
            Shot shot{ swap, {} };
            if (presenter->CaptureGuestOutput(shot.image) && shot.image.width)
            {
                if (scale > 1)
                {
                    // Box filter down to width/scale x height/scale, still RGBA.
                    xe::ui::RawImage& src = shot.image;
                    uint32_t w = src.width / scale, h = src.height / scale;
                    std::vector<uint8_t> out(size_t(w) * h * 4);
                    uint32_t n = scale * scale;
                    for (uint32_t y = 0; y < h; y++)
                        for (uint32_t x = 0; x < w; x++)
                            for (uint32_t c = 0; c < 3; c++)
                            {
                                uint32_t sum = 0;
                                for (uint32_t dy = 0; dy < scale; dy++)
                                {
                                    const uint8_t* row = src.data.data() + size_t(y * scale + dy) * src.stride;
                                    for (uint32_t dx = 0; dx < scale; dx++)
                                        sum += row[(x * scale + dx) * 4 + c];
                                }
                                out[(size_t(y) * w + x) * 4 + c] = uint8_t(sum / n);
                            }
                    src.data = std::move(out);
                    src.width = w;
                    src.height = h;
                    src.stride = w * 4;
                }
                shots.push_back(std::move(shot));
            }
        }
        std::error_code ec;
        std::filesystem::create_directories("frames", ec);
        {
            char traceName[64];
            std::snprintf(traceName, sizeof(traceName), "frames/burst_%d_trace.txt", run);
            wet::renderer_host::StopWatchTrace(traceName);
        }
        for (size_t i = 0; i < shots.size(); i++)
        {
            auto& img = shots[i].image;
            // RawImage is RGBA (alpha ignored); stb wants tightly packed RGB.
            std::vector<uint8_t> rgb(size_t(img.width) * img.height * 3);
            for (uint32_t y = 0; y < img.height; y++)
                for (uint32_t x = 0; x < img.width; x++)
                    std::memcpy(&rgb[(size_t(y) * img.width + x) * 3], img.data.data() + y * img.stride + x * 4, 3);
            char name[96];
            std::snprintf(name, sizeof(name), "frames/burst_%d_%02zu_swap%u.png", run, i, shots[i].swap);
            stbi_write_png(name, int(img.width), int(img.height), 3, rgb.data(), int(img.width) * 3);
        }
        char text[128];
        std::snprintf(text, sizeof(text), "Renderer: F8 burst %d: saved %zu frames to frames\\burst_%d_*.png", run, shots.size(), run);
        wet::renderer_host::Log(text);
        s_burstRunning = false;
    }

    // Snapshots of the guest output (what the GPU produced, before the window):
    // with WET_SNAPSHOTS=1, one every 5 s for the first 2 minutes into "frames/", each logged
    // with its average brightness, to tell rendering problems from presentation
    // problems. WET_DUMP_FRAMES=<folder> / WET_DUMP_INTERVAL=<ms> dump continuously.
    void DumpThread(void*)
    {
        const char* env = std::getenv("WET_DUMP_FRAMES");
        std::filesystem::path dir = env ? env : "frames";
        int interval = std::getenv("WET_DUMP_INTERVAL") ? std::atoi(std::getenv("WET_DUMP_INTERVAL")) : (env ? 1000 : 5000);
        int limit = env ? 1 << 30 : 24;
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        for (int n = 0; n < limit; n++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(interval));
            xe::ui::Presenter* presenter = s_graphics ? s_graphics->presenter() : nullptr;
            xe::ui::RawImage image;
            if (!presenter || !presenter->CaptureGuestOutput(image) || !image.width)
            {
                char text[96];
                std::snprintf(text, sizeof(text), "Renderer: snapshot %d: no guest output yet", n);
                wet::renderer_host::Log(text);
                continue;
            }
            char name[64];
            std::snprintf(name, sizeof(name), "frame_%05d.ppm", n);
            FILE* f = std::fopen((dir / name).string().c_str(), "wb");
            uint64_t sum = 0;
            std::vector<uint8_t> row(size_t(image.width) * 3);
            if (f)
                std::fprintf(f, "P6\n%u %u\n255\n", image.width, image.height);
            for (uint32_t y = 0; y < image.height; y++)
            {
                const uint8_t* src = image.data.data() + y * image.stride;
                for (uint32_t x = 0; x < image.width; x++)
                {
                    std::memcpy(&row[x * 3], src + x * 4, 3);
                    sum += src[x * 4] + src[x * 4 + 1] + src[x * 4 + 2];
                }
                if (f)
                    std::fwrite(row.data(), 1, row.size(), f);
            }
            if (f)
                std::fclose(f);
            if (const char* probe = std::getenv("WET_PROBE_PHYS"))  // "addr:len,addr:len" (hex)
            {
                std::string spec(probe);
                for (size_t p = 0; p < spec.size();)
                {
                    size_t e = spec.find(',', p);
                    if (e == std::string::npos) e = spec.size();
                    unsigned a = 0, l = 0;
                    std::sscanf(spec.substr(p, e - p).c_str(), "%x:%x", &a, &l);
                    uint64_t t = 0; unsigned nz = 0;
                    for (unsigned i = 0; i < l; i++) { uint8_t b = s_memory->TranslatePhysical(a)[i]; t += b; nz += b != 0; }
                    if (std::getenv("WET_PROBE_SAVE"))
                    {
                        char fn[64];
                        std::snprintf(fn, sizeof(fn), "probe_%08X_%d.bin", a, n);
                        if (FILE* pf = std::fopen((dir / fn).string().c_str(), "wb"))
                        {
                            std::fwrite(s_memory->TranslatePhysical(a), 1, l, pf);
                            std::fclose(pf);
                        }
                    }
                    char line[160];
                    std::snprintf(line, sizeof(line), "Renderer: probe %08X+%X: sum %llu, nonzero bytes %u", a, l, (unsigned long long)t, nz);
                    wet::renderer_host::Log(line);
                    p = e + 1;
                }
            }
            if (std::getenv("WET_PROBE_FETCH"))
            {
                auto& r = s_graphics->register_file()->values;
                char line[200];
                std::snprintf(line, sizeof(line), "Renderer: RB_COLOR_MASK %08X RB_COLOR_INFO %08X RB_BLENDCONTROL0 %08X RB_COLORCONTROL %08X RB_MODECONTROL %08X SQ_PS_CONST %08X",
                              r[0x2104], r[0x2001], r[0x2201], r[0x2202], r[0x2208], r[0x2181]);
                wet::renderer_host::Log(line);
            }
            if (std::getenv("WET_PROBE_FETCH"))
                for (uint32_t c : { 0u, 1u, 2u, 3u, 254u, 255u })
                {
                    const float* v = reinterpret_cast<const float*>(&s_graphics->register_file()->values[0x4000 + (256 + c) * 4]);
                    char line[160];
                    std::snprintf(line, sizeof(line), "Renderer: ps c%u = %g %g %g %g", c, v[0], v[1], v[2], v[3]);
                    wet::renderer_host::Log(line);
                }
            if (std::getenv("WET_PROBE_FETCH"))
                for (uint32_t t = 0; t < 4; t++)
                {
                    const uint32_t* v = &s_graphics->register_file()->values[0x4800 + t * 6];
                    char line[160];
                    std::snprintf(line, sizeof(line), "Renderer: tf%u = %08X %08X %08X %08X %08X %08X", t, v[0], v[1], v[2], v[3], v[4], v[5]);
                    wet::renderer_host::Log(line);
                }
            char text[160];
            std::snprintf(text, sizeof(text), "Renderer: snapshot %d: %ux%u guest output, average brightness %.1f/255 (%s)", n,
                          image.width, image.height, double(sum) / (3.0 * image.width * image.height),
                          (dir / name).string().c_str());
            wet::renderer_host::Log(text);
        }
    }
}

namespace wet::renderer
{
    bool Enabled()
    {
        const char* e = std::getenv("WET_RENDERER");
        return !(e && e[0] == '0');
    }

    bool Running() { return s_running.load(); }

    std::string s_shaderCacheRoot;
    void SetShaderCacheRoot(const std::string& path) { s_shaderCacheRoot = path; }

    bool Start(uint8_t* membase, uint32_t titleId)
    {
        // In-world button prompts (prompts.cpp) are redrawn as draws first read them.
        // (WET only: Conan has nothing to redraw there, and the check costs a few
        // percent of the GPU thread's time on every draw.)
        if (GAME_WET)
        xe::gpu::wet_texture_seen = [](uint32_t phys, uint8_t* data, uint32_t format, uint32_t w, uint32_t h,
                                       bool tiled, uint32_t endian, uint32_t pitch, uint32_t mipPhys,
                                       uint8_t* mipData, uint32_t mipSize, uint32_t baseSize) {
            wet::renderer_host::WorldTextureSeen(phys, data, format, w, h, tiled, endian, pitch, mipPhys, mipData,
                                                 mipSize, baseSize);
        };
#if GAME_FNC
        WatchTextures();
#endif
        if (s_running)
            return true;
        cvars::log_to_stdout = false;
        cvars::log_file = "xenia_gpu.log";
        // Present from the window's thread on WM_PAINT (Xenia's most conservative mode).
        cvars::host_present_from_non_ui_thread = false;
        if (const char* dir = std::getenv("WET_DUMP_SHADERS"))
            cvars::dump_shaders = dir;
        // Warnings and errors only by default: at the info level Xenia logs every
        // texture upload and shader, megabytes a minute.
        cvars::log_level = 1;
        // Rendering resolution: the game's 1280x720 times the option's scale.
        cvars::draw_resolution_scale_x = int32_t(s_resolutionScale);
        cvars::draw_resolution_scale_y = int32_t(s_resolutionScale);
        cvars::texture_cache_memory_limit_render_to_texture = 64;
        // Fight Night binds textures whose fetch constants have the "invalid"
        // type: Xenia skipped them (and logged a warning per draw, hundreds of
        // thousands a session). Xenia Canary now uses them by default.
        cvars::gpu_allow_invalid_fetch_constants = GAME_FNC != 0;
        // EDRAM emulation: render targets (Xenia's default on NVIDIA/AMD) or
        // rasterizer-ordered views, which need no render target copies.
#if WET_HAVE_D3D12
        cvars::render_target_path_d3d12 = wet::options::Rov() ? "rov" : "";
        if (const char* path = std::getenv("WET_RENDER_PATH"))
            cvars::render_target_path_d3d12 = path;
#endif
        // V-Sync option: no tearing (otherwise frames are shown at once, for VRR).
#if WET_HAVE_D3D12
        cvars::d3d12_allow_variable_refresh_rate_and_tearing = !wet::options::Vsync();
#endif
        cvars::vulkan_allow_present_mode_immediate = !wet::options::Vsync();
        // Widescreen: the 16:9 frame is shown stretched across the wider screen
        // (with the game's view widened to match), so render more columns to keep
        // it sharp: X scale = Y scale x how much wider than 16:9 the screen is.
        if (float wide = ScreenAspect() / (16.0f / 9.0f); wet::options::Widescreen() && wide > 1.01f)
        {
            int x = int(std::ceil(float(s_resolutionScale) * wide - 0.1f));
            cvars::draw_resolution_scale_x = std::clamp(x, int(s_resolutionScale), 6);
            char text[128];
            std::snprintf(text, sizeof(text), "Renderer: widescreen %.2f:1 - rendering at %dx%d", ScreenAspect(),
                          1280 * cvars::draw_resolution_scale_x, 720 * cvars::draw_resolution_scale_y);
            wet::renderer_host::Log(text);
        }
        // Texture memory: Xenia's defaults (384 MB soft, 768 MB hard) are for 720p;
        // at 1440p / 4K the render-to-texture targets grow with the scale squared
        // and textures got destroyed while still being drawn (surfaces flashing
        // black). Up to 2 GB soft / 4 GB hard, but within about half of the
        // card's video memory, so a 4 GB card doesn't spill into system memory
        // (which shows up as stutter).
        {
            gpu_info::Info gpu = gpu_info::Query();
            uint32_t soft, hard;
            gpu_info::TextureCacheLimits(gpu, cvars::draw_resolution_scale_x, cvars::draw_resolution_scale_y,
                                         uint32_t(cvars::texture_cache_memory_limit_render_to_texture), soft, hard);
            cvars::texture_cache_memory_limit_soft = soft;
            cvars::texture_cache_memory_limit_hard = hard;
            char text[256];
            std::snprintf(text, sizeof(text),
                          "Renderer: %s, %llu MB video memory (%llu MB available to the game); texture cache %u / %u MB",
                          gpu.found ? gpu.name.c_str() : "graphics card unknown", (unsigned long long)gpu.dedicatedMB,
                          (unsigned long long)gpu.budgetMB, soft, hard);
            wet::renderer_host::Log(text);
        }
        if (const char* level = std::getenv("WET_GPU_LOG_LEVEL"))
            cvars::log_level = std::atoi(level);
        xe::InitializeLogging("xenia_gpu");
        // WET_CVARS="name=value;name=value": any of Xenia's settings, for testing
        // (values as in a Xenia config file: true, 2, "text").
        if (const char* list = std::getenv("WET_CVARS"))
        {
            std::string toml(list);
            for (auto& ch : toml)
                if (ch == ';')
                    ch = '\n';
            try
            {
                std::istringstream in(toml);
                auto table = cpptoml::parser(in).parse();
                for (auto& [name, value] : *table)
                {
                    auto it = cvar::ConfigVars ? cvar::ConfigVars->find(name) : decltype(cvar::ConfigVars->end()){};
                    if (cvar::ConfigVars && it != cvar::ConfigVars->end())
                    {
                        it->second->LoadConfigValue(value);
                        wet::renderer_host::Log(("WET_CVARS: " + name + " = " + it->second->config_value()).c_str());
                    }
                    else
                        wet::renderer_host::Log(("WET_CVARS: no setting called " + name).c_str());
                }
            }
            catch (const std::exception& e)
            {
                wet::renderer_host::Log((std::string("WET_CVARS: couldn't read it: ") + e.what()).c_str());
            }
        }

        uint8_t* physical = renderer_host::PhysicalHostView();
        if (!physical)
            return false;
        s_memory = std::make_unique<xe::Memory>(membase, physical);
        renderer_host::SetPhysicalWriteCallback(OnPhysicalWrite);
        // Diagnostics: which shader / constant the film grain slider scales.
        if (const char* v = std::getenv("WET_GRAIN_PS"))
            xe::gpu::wet_grain_ps_hash = std::strtoull(v, nullptr, 16);
        if (const char* v = std::getenv("WET_GRAIN_CONST"))   // "<constant><component>", e.g. 14x
        {
            uint32_t c = uint32_t(std::atoi(v));
            const char* comp = v;
            while (*comp >= '0' && *comp <= '9')
                comp++;
            uint32_t k = *comp == 'y' ? 1 : *comp == 'z' ? 2 : *comp == 'w' ? 3 : 0;
            xe::gpu::wet_grain_const = (256 + c) * 4 + k;
        }
        xe::gpu::wet_film_grain = float(options::FilmGrain()) / 100.0f;
        xe::gpu::wet_force_aniso = options::AnisotropicFiltering();
#if WET_HAVE_D3D12
        xe::gpu::d3d12::wet_async_pipelines = options::AsyncShaders();
        xe::gpu::d3d12::wet_refresh_memory_every_frame = options::RefreshGpuMemory();
        // Render-to-texture results the CPU reads (Fight Night recolours
        // fighters' clothing on the GPU, then reads it): read back into guest
        // memory. WET_READBACK_RESOLVE=0/1 overrides.
        {
            // Fight Night turns it on only while it recolours kit (fnc_game.cpp):
            // reading every resolve back corrupted game memory now and then.
            int readback = 0;
            if (const char* v = std::getenv("WET_READBACK_RESOLVE"))
                readback = std::atoi(v);
            xe::gpu::d3d12::wet_readback_resolve = readback;
        }
        // Occlusion queries: Xenia answers them with a fixed sample count.
        // WET_OCCLUSION_SAMPLES=<n> sets it (diagnostics: the Fight Night camera).
        if (const char* v = std::getenv("WET_OCCLUSION_SAMPLES"))
            cvars::query_occlusion_fake_sample_count = std::atoi(v);
        // Fight Night's camera decides where to go from occlusion queries (how
        // much of each fighter it can see): with a fixed answer it swung out to
        // the crowd near the ropes. They're measured on the host GPU instead
        // (D3D12; WET_REAL_OCCLUSION=0/1 overrides).
        // Fight Night's shadow maps are 24-bit float depth: converted from the
        // host's 32-bit depth only at resolve time, characters' self-shadowing
        // flickered (worse with resolution scaling). Rounded to the guest's
        // precision in the pixel shaders instead. WET_DEPTH24_PS=0/1 overrides.
        {
            bool ps = GAME_FNC;
            if (const char* v = std::getenv("WET_DEPTH24_PS"))
                ps = std::atoi(v) != 0;
            cvars::depth_float24_convert_in_pixel_shader = ps;
            // Rounding to nearest (WET_DEPTH24_ROUND=1) eased the last flicker
            // on necks at 4K but broke the camera again (its visibility checks
            // came back 0 more often): truncated, as Xenia does by default.
            bool round = false;
            if (const char* v = std::getenv("WET_DEPTH24_ROUND"))
                round = std::atoi(v) != 0;
            cvars::depth_float24_round = round;
        }
        // As FNC Reborn (another Fight Night port) sets it: Fight Night's 2x MSAA
        // emulated with 4x samples rather than the host's own 2x pattern.
        // WET_NATIVE_2X_MSAA=0/1 overrides.
        if (GAME_FNC)
            cvars::native_2x_msaa = false;
        xe::gpu::wet_rt_no_edram_wrap = GAME_FNC;
        if (const char* v = std::getenv("WET_RT_NO_EDRAM_WRAP"))
            xe::gpu::wet_rt_no_edram_wrap = std::atoi(v) != 0;
        if (const char* v = std::getenv("WET_NATIVE_2X_MSAA"))
            cvars::native_2x_msaa = std::atoi(v) != 0;
        xe::gpu::wet_real_occlusion = GAME_FNC;
        if (const char* v = std::getenv("WET_REAL_OCCLUSION"))
            xe::gpu::wet_real_occlusion = std::atoi(v);
        // Skipping render target copies back to an unchanged target: right for
        // WET, but in Conan, with resolution scaling, it now and then shows a
        // stale (black) frame - about once a second.
        xe::gpu::wet_rt_copy_skip = GAME_WET;
        xe::gpu::d3d12::wet_brightness = options::Brightness();
        xe::gpu::d3d12::wet_contrast = options::Contrast();
        xe::gpu::d3d12::wet_gamma = options::Gamma();
        xe::gpu::d3d12::wet_saturation = options::Saturation();
        xe::gpu::d3d12::wet_preload_pipelines = options::ShaderPreload();
#endif
        xe::gpu::wet_gpu_progress = renderer_host::GpuProgress;
        xe::gpu::wet_log_hook = [](const char* text) { renderer_host::Log(text); };
        xe::gpu::wet_register_sync_hook = [] { renderer_host::RequestRegisterSync(); };
        s_processor = std::make_unique<xe::cpu::Processor>(s_memory.get());
        s_kernel = std::make_unique<xe::kernel::KernelState>(titleId);
        xe::ui::WindowedAppContext* appContext = nullptr;
#if XE_PLATFORM_WIN32
        if (!std::getenv("WET_HEADLESS"))
        {
            s_window = new GameWindow();
            if (s_window->Open())
                appContext = s_window->app.get();
            else
                renderer_host::Log("Renderer: could not open the game window; running without one");
        }
#endif
        // WET_GPU=d3d12 | vulkan. Direct3D 12 is Xenia's most complete backend and
        // the default on Windows; Vulkan is the fallback (and the only one on Linux).
        std::string want = std::getenv("WET_GPU") ? std::getenv("WET_GPU") : "";
        for (auto& ch : want) ch = char(std::tolower((unsigned char)ch));
        xe::X_STATUS status = xe::X_STATUS(0xC0000001);
#if WET_HAVE_D3D12
        if (want != "vulkan")
        {
            s_backend = "Direct3D 12";
            s_graphics = std::make_unique<xe::gpu::d3d12::D3D12GraphicsSystem>();
            status = s_graphics->Setup(s_processor.get(), s_kernel.get(), appContext, true);
            if (XFAILED(status))
            {
                renderer_host::Log("Renderer: Direct3D 12 initialisation failed (see xenia_gpu.log); trying Vulkan");
                s_graphics.reset();
            }
        }
#endif
        if (!s_graphics)
        {
            s_backend = "Vulkan";
            s_graphics = std::make_unique<xe::gpu::vulkan::VulkanGraphicsSystem>();
            status = s_graphics->Setup(s_processor.get(), s_kernel.get(), appContext, true);
        }
        if (XFAILED(status))
        {
            renderer_host::Log("Renderer: Vulkan initialisation failed (see xenia_gpu.log); using the stand-in GPU");
            s_graphics.reset();
            return false;
        }
#if XE_PLATFORM_WIN32
        if (appContext && s_graphics->presenter())
        {
            appContext->CallInUIThreadSynchronous([] {
                s_window->window->SetPresenter(s_graphics->presenter());
                SetUpOverlay();
            });
            renderer_host::StartThread(&GameWindow::RepaintThread, s_window, "Repaint");
        }
#endif
        s_running = true;
        char text[160];
        std::snprintf(text, sizeof(text), "Renderer: Xenia GPU emulation on %s started (%s)", s_backend, s_graphics->name().c_str());
        renderer_host::Log(text);
        // Shader / pipeline cache: everything the game has used is saved and, on
        // later runs, rebuilt before the first frame instead of when first drawn.
        if (!s_shaderCacheRoot.empty())
        {
            auto started = std::chrono::steady_clock::now();
            s_graphics->InitializeShaderStorage(std::filesystem::path(s_shaderCacheRoot), titleId, true);
            double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
            bool background = false;
#if WET_HAVE_D3D12
            background = xe::gpu::d3d12::wet_async_pipelines && !xe::gpu::d3d12::wet_preload_pipelines;
#endif
            std::snprintf(text, sizeof(text), "Renderer: shader cache in %s loaded in %.1f s%s", s_shaderCacheRoot.c_str(), seconds,
                          background ? " (pipelines finish building in the background: see xenia_gpu.log)" : "");
            renderer_host::Log(text);
        }
        // Guest output snapshots are for testing only: one every 5 s, written next to
        // the exe, filled players' drives (several GB). WET_SNAPSHOTS=1 turns on the
        // first 2 minutes' worth, WET_DUMP_FRAMES=<folder> dumps continuously.
        if (std::getenv("WET_SNAPSHOTS") || std::getenv("WET_DUMP_FRAMES"))
            renderer_host::StartThread(DumpThread, nullptr, "Frame dump");
        return true;
    }

    void SetInterruptCallback(uint32_t callback, uint32_t userData)
    {
        if (s_graphics)
            s_graphics->SetInterruptCallback(callback, userData);
    }

    void InitializeRingBuffer(uint32_t physicalAddress, uint32_t sizeLog2)
    {
        if (s_graphics)
            s_graphics->InitializeRingBuffer(physicalAddress, sizeLog2);
    }

    void EnableReadPointerWriteBack(uint32_t physicalAddress, uint32_t blockSizeLog2)
    {
        if (s_graphics)
            s_graphics->EnableReadPointerWriteBack(physicalAddress, blockSizeLog2);
    }

    void UpdateWritePointer(uint32_t value)
    {
        if (s_graphics)
        {
            if (std::getenv("WET_GPU_INVALIDATE_ALL"))   // diagnostic: bypass write watches
                OnPhysicalWrite(0, 0x20000000);
            // WET_DRAW_TRACE_AT=<seconds>: trace two frames' draws at that time.
            static const double traceAt = [] {
                const char* v = std::getenv("WET_DRAW_TRACE_AT");
                return v ? std::atof(v) : -1.0;
            }();
            static const auto t0 = std::chrono::steady_clock::now();
            static bool traced = false;
            if (traceAt >= 0 && !traced &&
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() >= traceAt)
            {
                traced = true;
                RequestDrawTrace(2);
            }
            static const double probeAt = [] {
                const char* v = std::getenv("WET_PASS_PROBE_AT");
                return v ? std::atof(v) : -1.0;
            }();
            static bool probed = false;
            if (probeAt >= 0 && !probed &&
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() >= probeAt)
            {
                probed = true;
                os::StartThread(PassProbeThread, nullptr, 1 << 20);
            }
            s_graphics->command_processor()->UpdateWritePointer(value);
        }
    }

    void WriteRegister(uint32_t index, uint32_t value)
    {
        if (!s_graphics || index >= xe::gpu::RegisterFile::kRegisterCount)
            return;
        auto& regs = *s_graphics->register_file();
        regs.values[index] = value;
        // Scratch registers written by the CPU are written back like the CP's own.
        if (index >= xe::gpu::XE_GPU_REG_SCRATCH_REG0 && index <= xe::gpu::XE_GPU_REG_SCRATCH_REG7)
        {
            uint32_t n = index - xe::gpu::XE_GPU_REG_SCRATCH_REG0;
            if ((1u << n) & regs.values[xe::gpu::XE_GPU_REG_SCRATCH_UMSK])
                xe::store_and_swap<uint32_t>(
                    s_memory->TranslatePhysical(regs.values[xe::gpu::XE_GPU_REG_SCRATCH_ADDR] + n * 4), value);
        }
    }

    void SetVsyncRate(uint32_t hz)
    {
        xe::gpu::wet_vsync_hz = hz;
        // One present per vblank (above 30 FPS): a late frame goes out at once
        // instead of waiting a whole extra vblank. WET_NO_ADAPTIVE_VBLANK=1 turns it off.
        static const bool off = std::getenv("WET_NO_ADAPTIVE_VBLANK") != nullptr;
        // WET only: tuned for one vblank per frame (Conan waits for two).
        xe::gpu::wet_adaptive_vblank = GAME_WET && !off && wet::options::Fps() > 30;
    }

    void SetResolveReadback(bool on)
    {
#if WET_HAVE_D3D12
        static const bool forced = std::getenv("WET_READBACK_RESOLVE") != nullptr;
        if (!forced)
            xe::gpu::d3d12::wet_readback_resolve = on ? 1 : 0;
#endif
    }

    uint32_t EarlyVblanks() { return xe::gpu::wet_early_vblanks.load(std::memory_order_relaxed); }

    void SetPresentInterval(uint32_t n)
    {
        if (xe::ui::wet_present_interval.exchange(n) == n)
            return;
        char text[128];
        if (n)
            std::snprintf(text, sizeof(text), "Frame pacing: each frame shown for exactly %u refreshes of the display", n);
        else
            std::snprintf(text, sizeof(text), "Frame pacing: frames presented as soon as they are ready");
        wet::renderer_host::Log(text);
    }

    bool PacingBins(int what, uint32_t bins[64])
    {
        auto& src = what ? xe::gpu::wet_flip_interval_ms : xe::gpu::wet_swap_interval_ms;
        for (int i = 0; i < 64; i++)
            bins[i] = src[i].load(std::memory_order_relaxed);
        return true;
    }

    bool VideoMemory(uint64_t& usedMB, uint64_t& budgetMB)
    {
#ifdef _WIN32
        static IDXGIAdapter3* adapter = [] {
            IDXGIAdapter3* a3 = nullptr;
            if (IDXGIAdapter1* a = gpu_info::HighPerformanceAdapter())
            {
                a->QueryInterface(IID_PPV_ARGS(&a3));
                a->Release();
            }
            return a3;
        }();
        DXGI_QUERY_VIDEO_MEMORY_INFO memory;
        if (adapter && SUCCEEDED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &memory)))
        {
            usedMB = memory.CurrentUsage >> 20;
            budgetMB = memory.Budget >> 20;
            return true;
        }
#endif
        return false;
    }

    bool GpuTimes(uint64_t us[8], uint64_t& frames)
    {
        frames = xe::gpu::wet_gpu_frames.load(std::memory_order_relaxed);
        for (int i = 0; i < 8; i++)
            us[i] = xe::gpu::wet_gpu_time_us[i].load(std::memory_order_relaxed);
        return frames != 0;
    }

    void SetResolutionScale(uint32_t scale) { s_resolutionScale = std::clamp<uint32_t>(scale, 1, 3); }

    float DisplayAspect()
    {
        constexpr float k169 = 16.0f / 9.0f;
        uint32_t w = 1280, h = 720;
#if XE_PLATFORM_WIN32
        if (wet::options::Widescreen() && s_window && s_window->window)
        {
            uint32_t ww = s_window->window->GetActualPhysicalWidth(), wh = s_window->window->GetActualPhysicalHeight();
            if (ww && wh && float(ww) / float(wh) > k169 + 0.01f)
            {
                w = ww;
                h = wh;
                if (float(w) / float(h) > 4.0f)
                    w = h * 4;   // wider than 36:9 isn't worth it
            }
        }
#endif
        xe::gpu::wet_display_aspect_x.store(w, std::memory_order_relaxed);
        xe::gpu::wet_display_aspect_y.store(h, std::memory_order_relaxed);
        // The HUD (drawn after the final composite) stays 16:9 in the middle.
        xe::gpu::wet_hud_squeeze.store(wet::options::WidescreenHud() ? (16.0f / 9.0f) * float(h) / float(w) : 1.0f,
                                       std::memory_order_relaxed);
        xe::gpu::wet_hide_borders.store(wet::options::HideBorders(), std::memory_order_relaxed);
        return float(w) / float(h);
    }

    void ToggleFullscreen()
    {
#if XE_PLATFORM_WIN32
        if (s_window && s_window->app && s_window->window)
            s_window->app->CallInUIThreadDeferred([] {
                bool on = !s_window->window->IsFullscreen();
                s_window->window->SetFullscreen(on);
                options::SetFullscreen(on);
            });
#endif
    }

    void SetCursorHidden(bool hidden)
    {
#if XE_PLATFORM_WIN32
        if (s_window && s_window->app && s_window->window)
            s_window->app->CallInUIThread([hidden] {
                s_window->window->SetCursorVisibility(hidden ? xe::ui::Window::CursorVisibility::kHidden
                                                             : xe::ui::Window::CursorVisibility::kVisible);
            });
#endif
    }

    void RequestBurstCapture()
    {
        if (!s_graphics || s_burstRunning.exchange(true))
            return;
        wet::renderer_host::Log("Renderer: F8 - capturing frames (WET_BURST_FRAMES, default 48)");
        wet::renderer_host::StartThread(BurstThread, nullptr, "Burst capture");
    }

    void RefreshOverlay()
    {
#if XE_PLATFORM_WIN32
        if (s_window && s_window->app && s_imgui)
            s_window->app->CallInUIThread([] { UpdateOverlay(); });
#endif
    }

    // F12 / photo mode: the next presented frame as a PNG in screenshots\.
    std::atomic<bool> s_screenshotRunning{ false };

    void ScreenshotThread(void*)
    {
        auto* cp = s_graphics ? s_graphics->command_processor() : nullptr;
        xe::ui::Presenter* presenter = s_graphics ? s_graphics->presenter() : nullptr;
        xe::ui::RawImage img;
        bool ok = false;
        if (cp && presenter)
        {
            // A frame presented after the key press (the overlay isn't in it).
            uint32_t swap = cp->wet_swap_count();
            auto start = std::chrono::steady_clock::now();
            while (cp->wet_swap_count() == swap && std::chrono::steady_clock::now() - start < std::chrono::seconds(1))
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            ok = presenter->CaptureGuestOutput(img) && img.width;
        }
        if (ok)
        {
            std::error_code ec;
            std::filesystem::create_directories("screenshots", ec);
            std::time_t t = std::time(nullptr);
            std::tm tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif
            char name[96];
            std::strftime(name, sizeof(name), "screenshots/WET_%Y-%m-%d_%H-%M-%S", &tm);
            std::string path = name;
            for (int n = 2; std::filesystem::exists(path + ".png", ec); n++)
                path = std::string(name) + "_" + std::to_string(n);
            path += ".png";
            std::vector<uint8_t> rgb(size_t(img.width) * img.height * 3);
            for (uint32_t y = 0; y < img.height; y++)
                for (uint32_t x = 0; x < img.width; x++)
                    std::memcpy(&rgb[(size_t(y) * img.width + x) * 3], img.data.data() + y * img.stride + x * 4, 3);
            ok = stbi_write_png(path.c_str(), int(img.width), int(img.height), 3, rgb.data(), int(img.width) * 3) != 0;
            std::string shown = path;
            std::replace(shown.begin(), shown.end(), '/', '\\');
            wet::renderer_host::Log(((ok ? "Screenshot saved: " : "Screenshot failed: ") + shown).c_str());
            wet::photo::SetToast(ok ? "Screenshot saved: " + shown + " (" + std::to_string(img.width) + "x" +
                                          std::to_string(img.height) + ")"
                                    : "Couldn't save the screenshot");
        }
        else
            wet::photo::SetToast("Couldn't capture the screenshot");
        s_screenshotRunning = false;
    }

    void SaveScreenshot()
    {
        if (!s_graphics || s_screenshotRunning.exchange(true))
            return;
        wet::renderer_host::StartThread(ScreenshotThread, nullptr, "Screenshot");
    }

    void SetQuitHold(float progress)
    {
#if XE_PLATFORM_WIN32
        float was = s_quitHold.exchange(progress);
        if (was < 0 && progress >= 0 && s_window && s_window->app && s_imgui)
            s_window->app->CallInUIThread([] { UpdateOverlay(); });
#else
        (void)progress;
#endif
    }

    void AchievementUnlocked()
    {
#if XE_PLATFORM_WIN32
        if (s_window && s_window->app && s_imgui)
            s_window->app->CallInUIThread([] { UpdateOverlay(); });
#endif
    }

    void ToggleOverlay()
    {
#if XE_PLATFORM_WIN32
        if (s_window && s_window->app && s_imgui)
        {
            s_overlayOpen = !s_overlayOpen;
            s_window->app->CallInUIThread([] { UpdateOverlay(); });
        }
#endif
    }

    bool OverlayOpen()
    {
#if XE_PLATFORM_WIN32
        return s_overlayOpen;
#else
        return false;
#endif
    }

    void RequestDrawTrace(int frames)
    {
        xe::gpu::wet_draw_trace_frames = frames;
    }

    void WatchGameTextures()
    {
#if GAME_FNC
        WatchTextures();
#endif
    }

    void RecheckTextures()
    {
        xe::gpu::wet_texture_recheck = true;
    }

    void RequestTextureDump()
    {
        xe::gpu::wet_texture_dump_frames = 2;
    }

    uint32_t ReadRegister(uint32_t index)
    {
        if (!s_graphics || index >= xe::gpu::RegisterFile::kRegisterCount)
            return 0;
        return s_graphics->register_file()->values[index];
    }
}
