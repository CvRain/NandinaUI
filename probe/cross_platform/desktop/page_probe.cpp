//
// probe/cross_platform/desktop — 「真实页面走 SDL 设备」探测
//
// 与同目录的 CMake 探测（`main.cpp` + `sdl_render_device.*`）分工不同：
//
//   * CMake 那份只依赖 `IRenderDevice` 头文件 + 三个 foundation TU，手写图元调用，
//     回答「这个设备契约能不能在 SDL 上独立实现」；
//   * 本文件链接 libnandina，挂载**真实的 showcase 页面**（`LabelPage`），走真实主题、
//     真实 HarfBuzz 整形与真实 `GlyphAtlasTexture`，然后用 `NanSceneTree::draw(device)`
//     把整棵树画到 SDL 上。它回答的是探测记录 §4 的第 2 件前置条件：「用真实页面负载，
//     而不是 SDK 示例」。
//
// 为什么不用 `NanWindow`：`NanWindow` 同时持有窗口、设备、输入轮询与帧驱动（P4 的待办），
// 它是 raylib 窗口。这里手写一个最小宿主：`NanApplication`（资源/字体/主题/调度）+
// `NanRouter` + `NanSceneTree` + 本 SDL 设备。宿主需要的东西越少，P4 的契约就越清楚。
//
// 运行：`NANDINA_PROBE_CAPTURE=<path.bmp> NANDINA_PROBE_FRAMES=30 ./nandina_sdl_page_probe`

#include <nandina/render/backends/sdl_device.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/recording_device.hpp>

#include <SDL3/SDL.h>

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_render.h>
#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    // windows.h 必须在 psapi.h 之前；空行分段是为了阻止 clang-format 按字母重排。
    #include <windows.h>

    #include <psapi.h>
#else
    #include <sys/resource.h>
#endif

#include <nandina/app/detail/application_font_access.hpp>
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_router.hpp>
#include <nandina/app/shell_context.hpp>
#include <nandina/foundation/nandina_color.hpp>
#include <nandina/foundation/nandina_color_space.hpp>
#include <nandina/render/texture_cache.hpp>
#include <nandina/resource/backends/memory_backend.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/text/font_context_access.hpp>
#include <nandina/text/font_pipeline.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/dialog.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/primitives/pressable.hpp>
#include <showcase/components/sidebar.hpp>
#include <showcase/pages/anchors_page.hpp>
#include <showcase/pages/collapsible_page.hpp>
#include <showcase/pages/home_page.hpp>
#include <showcase/pages/image_page.hpp>
#include <showcase/pages/input_focus_page.hpp>
#include <showcase/pages/label_page.hpp>
#include <showcase/pages/surface_page.hpp>
#include <showcase/pages/table_page.hpp>
#include <showcase/pages/typography_page.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    using nandina::foundation::NanColor;
    using nandina::foundation::NanHexRgb;
    using nandina::foundation::NanSize;

    void check_sdl(const bool ok, const std::string& operation) {
        if (!ok) {
            throw std::runtime_error(operation + ": " + SDL_GetError());
        }
    }

    auto color_rgba(const std::uint32_t packed) -> NanColor {
        return NanColor::from(NanHexRgb::from_uint32(packed));
    }

    /// 交互回归的可核对结果。全部由**框架自己的状态**读出（Pressable 的 hover/press、
    /// Button 的 treatment 与解析后的圆角、Router 的当前页键），不看截图猜。
    struct InteractionReport {
        bool hovered = false;
        bool pressed = false;
        bool route_switched = false;
        bool selected_treatment = false;
        /// hover 前的基础圆角与过渡结束后的值（shell 的 hover 增益 = +2）。
        float radius_before = 0.0F;
        float radius_after = 0.0F;
        /// 周期模式（NANDINA_PROBE_INTERACTION=cycle）的计数。
        int presses = 0;
        int releases = 0;
        int dialog_opens = 0;
        int dialog_closes = 0;
        int route_switches = 0;
        std::string_view last_page_key;
    };

    [[nodiscard]] auto find_button(nandina::scene::NanNode* node, const std::string_view text)
        -> nandina::widget::Button* {
        if (node == nullptr) {
            return nullptr;
        }
        if (auto* button = dynamic_cast<nandina::widget::Button*>(node->as_control());
            button != nullptr && button->text() == text)
        {
            return button;
        }
        for (std::size_t index = 0; index < node->child_count(); ++index) {
            if (auto* found = find_button(node->get_child(index), text); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    /// Golden captures keep the historical 1200x800 viewport; manual visual acceptance can
    /// request a taller hidden window to photograph content below the fold.
    [[nodiscard]] auto probe_window_dimension(const char* name, const int fallback) -> int {
        const char* value = SDL_getenv(name);
        if (value == nullptr || *value == '\0') {
            return fallback;
        }
        char* end = nullptr;
        const long parsed = std::strtol(value, &end, 10);
        if (end == value || *end != '\0' || parsed < 1 || parsed > 8192) {
            throw std::runtime_error(std::string("invalid ") + name + ": " + value);
        }
        return static_cast<int>(parsed);
    }

    [[nodiscard]] auto image_media_type(const std::filesystem::path& path) -> std::string {
        std::string ext = path.extension().string();
        for (char& ch: ext) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        if (ext == ".png") {
            return "image/png";
        }
        if (ext == ".jpg" || ext == ".jpeg") {
            return "image/jpeg";
        }
        if (ext == ".bmp") {
            return "image/bmp";
        }
        if (ext == ".gif") {
            return "image/gif";
        }
        if (ext == ".tga") {
            return "image/tga";
        }
        return {};
    }

    /// Mount showcase image assets into a snapshot `MemoryBackend` without requiring `nanres` or
    /// `resource_sqlite` (so headless CI `visual-golden` with `-Dresource_tools=false
    /// -Dresource_sqlite=disabled` exercises the exact same `res://` + `TextureCache` path).
    void mount_showcase_assets(nandina::resource::ResourceManager& resources) {
        const char* override_dir = SDL_getenv("NANDINA_PROBE_ASSETS_DIR");
        const std::filesystem::path assets_root = (override_dir != nullptr && *override_dir != '\0')
            ? std::filesystem::path(override_dir)
            : std::filesystem::path(NANDINA_SHOWCASE_ASSETS_DIR);
        if (!std::filesystem::is_directory(assets_root)) {
            throw std::runtime_error(
                "showcase assets directory not found: " + assets_root.string()
            );
        }

        struct PendingAsset {
            std::string key;
            std::filesystem::path path;
            std::string media_type;
        };
        std::vector<PendingAsset> discovered;
        for (const auto& entry: std::filesystem::recursive_directory_iterator(assets_root)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const auto relative = std::filesystem::relative(entry.path(), assets_root);
            bool hidden = false;
            for (const auto& part: relative) {
                const auto name = part.string();
                if (!name.empty() && name.front() == '.') {
                    hidden = true;
                    break;
                }
            }
            const std::string key = relative.generic_string();
            if (hidden || key.empty()) {
                continue;
            }
            std::string media_type = image_media_type(entry.path());
            if (media_type.empty()) {
                continue;
            }
            discovered.push_back(
                PendingAsset {
                    .key = key,
                    .path = entry.path(),
                    .media_type = std::move(media_type),
                }
            );
        }
        std::ranges::sort(discovered, {}, &PendingAsset::key);
        if (discovered.empty()) {
            throw std::runtime_error("no image assets discovered under: " + assets_root.string());
        }

        auto backend = std::make_shared<nandina::resource::MemoryBackend>("showcase-assets");
        std::uint64_t next_id = 1;
        for (const auto& item: discovered) {
            std::ifstream input(item.path, std::ios::binary);
            if (!input) {
                throw std::runtime_error("cannot read showcase asset: " + item.path.string());
            }
            std::vector<std::uint8_t> bytes(
                (std::istreambuf_iterator<char>(input)),
                std::istreambuf_iterator<char>()
            );
            nandina::resource::ResourceId::Bytes id_bytes {};
            const std::uint64_t current = next_id++;
            for (int shift = 0; shift < 8; ++shift) {
                id_bytes[15 - shift] = static_cast<std::uint8_t>((current >> (shift * 8)) & 0xFFU);
            }
            const auto inserted = backend->insert(
                nandina::resource::ResourceId(id_bytes),
                nandina::resource::ResourceKey(item.key),
                item.media_type,
                std::move(bytes)
            );
            if (!inserted) {
                throw std::runtime_error(
                    "failed to insert showcase asset " + item.key + ": " + inserted.error().message
                );
            }
        }
        (void)resources.mount(std::move(backend), 0);
    }
} // namespace

int main() {
    SDL_Window* window = nullptr;
    SDL_GPUDevice* gpu_device = nullptr;
    SDL_Renderer* renderer = nullptr;
    int exit_code = 0;

    try {
        check_sdl(SDL_Init(SDL_INIT_VIDEO), "SDL_Init");
        // 隐藏窗口：可见窗口会被合成器平铺成屏幕相关尺寸（实测 1269x1383），
        // 那样页面像素与性能采样都不可复现。探针只读回渲染结果，不需要显示。
        // `NANDINA_PROBE_WIDTH/HEIGHT` 仅供人工视觉验收拉高视口；golden 始终用 1200x800。
        window = SDL_CreateWindow(
            "Nandina SDL page probe",
            probe_window_dimension("NANDINA_PROBE_WIDTH", 1200),
            probe_window_dimension("NANDINA_PROBE_HEIGHT", 800),
            SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY
        );
        if (window == nullptr) {
            throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
        }
        // 无 GPU/交互桌面时（例如 Windows SSH 会话创建不了 swapchain），可以用
        // `NANDINA_PROBE_RENDERER=sdl2d` 走 SDL 的 2D 渲染器采集 CPU 几何路径。
        const char* renderer_mode = SDL_getenv("NANDINA_PROBE_RENDERER");
        const bool use_sdl2d =
            renderer_mode != nullptr && std::string_view(renderer_mode) == "sdl2d";
        if (use_sdl2d) {
            // 显式指定 software 驱动，避免在有显示服务器的桌面上被 SDL 选到 OpenGL/D3D11 2D 驱动，
            // 确保本地 `--renderer sdl2d` 与无头 CI（`SDL_VIDEODRIVER=dummy`）逐像素一致。
            renderer = SDL_CreateRenderer(window, SDL_SOFTWARE_RENDERER);
            if (renderer == nullptr) {
                throw std::runtime_error(std::string("SDL_CreateRenderer: ") + SDL_GetError());
            }
        }
        else {
            // 每个平台用驱动对应的着色器产物：Windows/D3D12→DXIL，macOS/Metal→MSL，
            // 其余（含 Linux）→SPIR-V。驱动交给 SDL 按格式自动选择。
#if defined(_WIN32)
            constexpr auto gpu_shader_format = SDL_GPU_SHADERFORMAT_DXIL;
#elif defined(__APPLE__)
            constexpr auto gpu_shader_format = SDL_GPU_SHADERFORMAT_METAL;
#else
            constexpr auto gpu_shader_format = SDL_GPU_SHADERFORMAT_SPIRV;
#endif
            gpu_device = SDL_CreateGPUDevice(gpu_shader_format, false, nullptr);
            if (gpu_device == nullptr) {
                throw std::runtime_error(std::string("SDL_CreateGPUDevice: ") + SDL_GetError());
            }
            renderer = SDL_CreateGPURenderer(gpu_device, window);
            if (renderer == nullptr) {
                throw std::runtime_error(std::string("SDL_CreateGPURenderer: ") + SDL_GetError());
            }
        }

        // ---- 最小宿主：应用服务 + 设备 + 字体上下文 + 路由 ----
        auto application = nandina::app::NanApplication(
            nandina::app::NanApplicationConfig::for_process("com.nandina.probe.sdl_page")
        );

        // 逐图元 trace：`NANDINA_PROBE_TRACE=<path>` 时把调用序列录下来，与 raylib 侧的录制
        // （bench 的 `NANDINA_BENCH_TRACE`）逐行对比 —— 像素相同不代表图元相同。
        const auto* trace_path = std::getenv("NANDINA_PROBE_TRACE");
        auto sdl_device = std::make_unique<nandina::render::SdlRenderDevice>(*renderer);
        const auto* sdl_diagnostics = sdl_device.get();
        auto recorder = trace_path != nullptr
            ? std::make_unique<nandina::render::RecordingDevice>(std::move(sdl_device))
            : nullptr;
        nandina::render::IRenderDevice& device = recorder != nullptr
            ? static_cast<nandina::render::IRenderDevice&>(*recorder)
            : static_cast<nandina::render::IRenderDevice&>(*sdl_device);
        // 真实字体管线：FontPipelineCache 直接接收本设备，所以字形图集（GlyphAtlasTexture）
        // 的创建、扩容与子矩形更新都走这个后端 —— 这正是探测记录里未验证的那条路径。
        auto fonts = nandina::text::FontPipelineCache(
            device,
            nandina::app::detail::ApplicationFontAccess::font_loader(application),
            nandina::app::detail::ApplicationFontAccess::font_families(application)
        );
        auto font_context = nandina::text::detail::FontContextAccess::create(fonts);
        // Install CPU image decoder without async worker callbacks so `Image` uses deterministic
        // frame-0 synchronous `TextureCache::load_resolved()` across fast and slow CI runners.
        auto textures = nandina::render::TextureCache(
            device,
            nandina::render::TextureCacheLimits {},
            nandina::render::TextureCacheAsyncServices {
                .decoder = application.image_decoder(),
            }
        );

        nandina::scene::NanSceneTree tree;
        tree.set_font_context(*font_context);
        tree.set_texture_cache(textures);
        tree.set_theme_manager(application.theme_manager());
        const auto default_pipeline = fonts.get({});
        if (!default_pipeline) {
            throw std::runtime_error(
                "cannot create the default text pipeline: " + default_pipeline.error().message
            );
        }
        tree.set_default_text_pipeline((*default_pipeline)->pipeline());

        auto overlay_host = nandina::scene::OverlayHost::create();
        auto router = nandina::app::NanRouter(
            application.graph(),
            application.theme_manager(),
            nullptr,
            {},
            &application.resources(),
            &application.dispatcher(),
            &application.background_executor(),
            overlay_host.get()
        );
        // 路由表：Router 只有 configure() 之后才进入 route 模式，`start<Page>()` 才可用。
        // 注册 showcase 页面，用 NANDINA_PROBE_PAGE 选择挂载哪一个 —— 消费者回归需要
        // 「每个页面都过一遍这个后端」，而不是只看一页。
        //
        // 导航条目的 title 与 Showcase 保持一致，供按标题定位按钮的交互回归使用。
        // 此 probe 保留历史基准所用的路由表：Label 的 address=form/label、nav_group=表单，
        // 与当前 Showcase 的 content_and_display/label、内容与展示不同；对齐这些元数据会改变
        // shell 截图，须另行审阅并重新批准 golden。脚本化交互预算采样（NANDINA_PROBE_INTERACTION）
        // 不追加第 9 个 Image 侧栏按钮、也不预读 3.2 MB 图片包，保持历史 frame_binds 与 RSS 口径。
        const auto* page_env = std::getenv("NANDINA_PROBE_PAGE");
        const std::string_view page = page_env != nullptr ? page_env : "label";
        const char* interaction_env = std::getenv("NANDINA_PROBE_INTERACTION");
        const bool inject_interaction = interaction_env != nullptr;
        const auto routes = nandina::app::Routes {
            nandina::app::route<nandina::showcase::ShowcaseHomePage>(nandina::app::RouteOptions {
                .address = "home",
                .title = "首页",
                .nav_group = "手册",
            }),
            nandina::app::route<nandina::showcase::AnchorsPage>(nandina::app::RouteOptions {
                .address = "anchors",
                .title = "锚点",
                .nav_group = "手册",
            }),
            nandina::app::route<nandina::showcase::LabelPage>(nandina::app::RouteOptions {
                .address = "form/label",
                .title = "标签",
                .nav_group = "表单",
            }),
            nandina::app::route<nandina::showcase::TypographyPage>(nandina::app::RouteOptions {
                .address = "content_and_display/typography",
                .title = "排版",
                .nav_group = "内容与展示"
            }),
            nandina::app::route<nandina::showcase::InputFocusPage>(nandina::app::RouteOptions {
                .address = "input_and_focus/focus",
                .title = "输入与焦点",
                .nav_group = "输入与焦点",
            }),
            nandina::app::route<nandina::showcase::TablePage>(nandina::app::RouteOptions {
                .address = "content_and_display/table",
                .title = "表格",
                .nav_group = "内容与展示",
            }),
            nandina::app::route<nandina::showcase::CollapsiblePage>(nandina::app::RouteOptions {
                .address = "content_and_display/collapsible",
                .title = "折叠内容",
                .nav_group = "内容与展示",
            }),
            nandina::app::route<nandina::showcase::SurfacePage>(nandina::app::RouteOptions {
                .address = "content_and_display/surface",
                .title = "表面与卡片",
                .nav_group = "内容与展示",
            }),
            nandina::app::route<nandina::showcase::ImagePage>(nandina::app::RouteOptions {
                .address = "content_and_display/image",
                .title = "图片",
                .nav_group = "内容与展示",
                .show_in_nav = !inject_interaction,
            }),
        };
        if (const auto configured = router.configure(routes); !configured) {
            throw std::runtime_error("router.configure failed");
        }

        auto outlet = router.outlet();
        if (outlet == nullptr) {
            throw std::runtime_error("router has no outlet");
        }

        const bool shell_enabled = std::getenv("NANDINA_PROBE_SHELL") != nullptr;
        if (page == "image" || (shell_enabled && !inject_interaction)) {
            mount_showcase_assets(application.resources());
        }
        auto shell_scope = std::make_unique<nandina::reactive::ReactiveScope>(application.graph());
        if (shell_enabled) {
            nandina::app::ShellContext shell_context(
                application.graph(),
                *shell_scope,
                application.theme_manager(),
                &application.resources(),
                overlay_host.get(),
                nullptr,
                router.navigation(),
                outlet,
                routes,
                router.current_page()
            );
            const nandina::showcase::Sidebar sidebar(shell_context);
            auto shell_view = sidebar.build_shell();
            auto* shell_control = shell_view ? shell_view->as_control() : nullptr;
            if (shell_control == nullptr) {
                throw std::runtime_error("showcase sidebar did not build a control root");
            }
            auto shell_root =
                std::shared_ptr<nandina::scene::NanControl>(shell_view, shell_control);
            overlay_host->set_content(std::move(shell_root));
            tree.set_root(overlay_host);
        }
        else {
            tree.set_root(outlet);
        }

        auto started = false;
        if (page == "home") {
            started = router.start<nandina::showcase::ShowcaseHomePage>();
        }
        else if (page == "anchors") {
            started = router.start<nandina::showcase::AnchorsPage>();
        }
        else if (page == "label") {
            started = router.start<nandina::showcase::LabelPage>();
        }
        else if (page == "typography") {
            started = router.start<nandina::showcase::TypographyPage>();
        }
        else if (page == "input_focus") {
            started = router.start<nandina::showcase::InputFocusPage>();
        }
        else if (page == "table") {
            started = router.start<nandina::showcase::TablePage>();
        }
        else if (page == "collapsible") {
            started = router.start<nandina::showcase::CollapsiblePage>();
        }
        else if (page == "surface") {
            started = router.start<nandina::showcase::SurfacePage>();
        }
        else if (page == "image") {
            started = router.start<nandina::showcase::ImagePage>();
        }
        else {
            throw std::runtime_error("unknown NANDINA_PROBE_PAGE: " + std::string(page));
        }
        if (!started) {
            throw std::runtime_error("router.start failed for page: " + std::string(page));
        }

        // 可复跑的消费者回归：真实 Sidebar 中「锚点」导航按钮 hover → press → release，
        // 检查 Pressable 状态、shell transition 和 Router 路由结果。无需依赖人工鼠标时序。
        // `cycle`：周期性 press/release 导航按钮并与 Dialog 开关交错，用于交互采样；
        // 其它非空值保持原来的一次性注入（frame 2 按一次）。
        const bool cycle_interaction =
            interaction_env != nullptr && std::string_view(interaction_env) == "cycle";
        const bool dialog_cycle =
            interaction_env != nullptr && std::string_view(interaction_env) == "dialog-cycle";
        InteractionReport interaction {};
        if (inject_interaction && !shell_enabled) {
            throw std::runtime_error("NANDINA_PROBE_INTERACTION requires NANDINA_PROBE_SHELL=1");
        }

        // 可选：浮层回归。浮层走 OverlayHost 的独立层级，必须能越过页面自身的裁剪，
        // 并且关闭后计数归零 —— 这条路径（层级 + clip + present）在 SDL 后端上此前没验证过。
        const bool overlay_enabled =
            dialog_cycle || std::getenv("NANDINA_PROBE_OVERLAY") != nullptr;
        std::shared_ptr<nandina::widget::Dialog> dialog;
        auto overlay_scope =
            std::make_unique<nandina::reactive::ReactiveScope>(application.graph());
        if (overlay_enabled) {
            // 必须走 BuildContext 构建：`ComponentTraits<Dialog>::make` 会注入
            // overlay service。手搓 `Dialog::create()` 拿不到它，`open()` 就会退化成
            // 树内 z 序（实测 overlay_count=0），浮层层级与越裁剪那条路径根本没被走到。
            const auto ui = nandina::widget::BuildContext(
                application.graph(),
                *overlay_scope,
                application.theme_manager(),
                &application.resources(),
                overlay_host.get(),
                nullptr
            );
            auto content = nandina::widget::Label::create(
                application.graph(),
                "Presented through OverlayHost."
            );
            dialog = ui.make<nandina::widget::Dialog>("SDL3 overlay regression", content).build();
            // 挂到 outlet 上：Dialog 需要「在树里」才能拿到样式/字体上下文并沿祖先链解析
            // OverlayHost。不要挂到 tree.root()（shell 模式下那是 LayerStack，会拒绝这种子节点）——
            // 而且 no-shell 模式下 root 就是 outlet 本身，OverlayHost 不在树里，
            // 浮层会被 present 到一个没人绘制的宿主上（实测：count=1 但画面里没有）。
            outlet->add_child(dialog);
        }

        const auto* capture_path = std::getenv("NANDINA_PROBE_CAPTURE");
        const auto frames_to_run = [] {
            const auto* value = std::getenv("NANDINA_PROBE_FRAMES");
            return value != nullptr ? std::max(std::atoi(value), 1) : 30;
        }();

        // 性能 harness：逐帧样本 + 可选设备级压力（不同参数块）。
        const auto* samples_path = std::getenv("NANDINA_PROBE_SAMPLES_OUT");
        std::ofstream samples;
        if (samples_path != nullptr) {
            samples.open(samples_path);
            samples << "frame,total_ms,layout_ms,draw_ms,layout_passes,frame_binds,frame_unbinds,"
                       "hits,misses,cached\n";
        }
        const auto stress_count = [] {
            const auto* value = std::getenv("NANDINA_PROBE_STRESS");
            return value != nullptr ? std::max(std::atoi(value), 0) : 0;
        }();

        std::cout << "SDL " << SDL_GetVersion() << ", renderer="
                  << (SDL_GetRendererName(renderer) ? SDL_GetRendererName(renderer) : "unknown")
                  << ", page=" << page << '\n';
        // 能力摘要就是「这个后端与生产后端的差异清单」的可执行版本：消费者按这些查询选路。
        std::cout << "device capabilities: alpha_textures=" << device.supports_alpha_textures()
                  << " analytic_aa=" << sdl_diagnostics->analytic_antialiasing()
                  << " rounded_rect=" << device.supports_rounded_rect()
                  << " rounded_clip=" << device.supports_rounded_clip()
                  << " soft_shadows=" << device.supports_soft_shadows() << '\n';

        const auto page_name = [&router]() -> std::string_view {
            if (router.current_page_key()
                == nandina::app::page_key<nandina::showcase::ShowcaseHomePage>())
            {
                return "home";
            }
            if (router.current_page_key() == nandina::app::page_key<nandina::showcase::LabelPage>())
            {
                return "label";
            }
            if (router.current_page_key()
                == nandina::app::page_key<nandina::showcase::AnchorsPage>())
            {
                return "anchors";
            }
            if (router.current_page_key() == nandina::app::page_key<nandina::showcase::ImagePage>())
            {
                return "image";
            }
            if (router.current_page_key()
                == nandina::app::page_key<nandina::showcase::InputFocusPage>())
            {
                return "input_focus";
            }
            return "unknown";
        };
        bool running = true;
        auto frame = 0;
        constexpr float kProbeDt = 1.0F / 60.0F;
        // 帧成本：layout + draw + end_frame 的 CPU 时间。真实的页面负载对比需要它
        // （探测记录 §4 第 2 件事），而 draw call 数量由设备统计给出。
        auto layout_ms = 0.0;
        auto draw_ms = 0.0;
        auto measured = 0;
        auto layout_passes_total = std::size_t {0};
        while (running) {
            SDL_Event event {};
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT) {
                    running = false;
                }
                else if (
                    event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat
                    && event.key.key == SDLK_ESCAPE
                )
                {
                    running = false;
                }
            }

            int pixel_width = 0;
            int pixel_height = 0;
            check_sdl(
                SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height),
                "SDL_GetWindowSizeInPixels"
            );
            const auto viewport =
                NanSize(static_cast<float>(pixel_width), static_cast<float>(pixel_height));

            // 宿主契约（P4 的一手证据）：Router 的换页是**投递给 dispatcher** 的，宿主必须在
            // 每帧的 tasks 阶段把它取出来。`NanWindow` 在 `FramePhase::tasks` 里做同一件事
            // （nan_window.cpp:462）。最小宿主漏了这一步时，点击回调执行了、路由却不换 ——
            // 表现为「按了没反应」。
            textures.begin_frame();
            (void)application.dispatcher().drain();
            // 宿主契约（照抄 NanWindow::tick 的阶段顺序）：只调 process() 是不够的 ——
            //   * 动画（浮层淡入、属性过渡）在 `advance_animations()` 里推进，漏了它会出现
            //     「overlay_count=1 但对话框不可见（面板 opacity 停在 0）」「hover 半径不动」；
            //   * 树变更/延迟删除要在 process 之后提交，否则新挂载的节点这一帧不参与渲染。
            // 步长固定而不是墙钟差：这个探测不锁帧（几千 fps），墙钟 dt 会让动画在模拟时间里
            // 几乎不动，交互回归永远看不到过渡终态。
            tree.process(kProbeDt);
            tree.flush_tree_mutations();
            tree.flush_deferred_deletes();
            tree.physics_step(kProbeDt);
            tree.advance_animations(kProbeDt);

            // 真实页面：布局 → 绘制，全部走 Nandina 自己的路径。
            //
            // 与真实宿主同构：宿主开帧 + `tree.render(ctx)` 遍历 + 宿主关帧，每帧一对帧边界、
            // 一次 clear。此前用 `tree.draw(device)` 会再开一次 begin/end 并重复 clear，
            // 逐图元对照因此多出一次清屏（记录在探测文档 §2.3.6）。
            device.begin_frame();
            // 宿主清屏色：与 raylib 窗口的默认清屏色保持一致（白），否则跨后端对照会把
            // 「宿主选择」误读成「后端差异」。页面自己只画卡片/文本，最外层背景由宿主决定 ——
            // 这正是 P4 要说清楚的一件事（见 platform_backend_contract.md §2）。
            device.clear(color_rgba(0xffffffffU));
            const auto layout_started = std::chrono::steady_clock::now();
            const auto layout_passes = tree.layout_root(viewport);
            const auto layout_ended = std::chrono::steady_clock::now();

            const auto click_navigation = [&](const std::string_view text) {
                auto* button = find_button(overlay_host.get(), text);
                if (button == nullptr) {
                    throw std::runtime_error(
                        "could not find navigation button: " + std::string(text)
                    );
                }
                const auto bounds = button->global_bounds();
                const auto point = nandina::foundation::NanPoint(
                    (bounds.get_left() + bounds.get_right()) * 0.5F,
                    (bounds.get_top() + bounds.get_bottom()) * 0.5F
                );
                tree.dispatch_mouse_move(
                    nandina::scene::MouseMoveEvent {point, nandina::foundation::NanPoint::zero()}
                );
                tree.dispatch_mouse_button(
                    nandina::scene::MouseButtonEvent {
                        nandina::scene::MouseButtonEvent::Button::left,
                        nandina::scene::MouseButtonEvent::Action::press,
                        point,
                    }
                );
                tree.dispatch_mouse_button(
                    nandina::scene::MouseButtonEvent {
                        nandina::scene::MouseButtonEvent::Button::left,
                        nandina::scene::MouseButtonEvent::Action::release,
                        point,
                    }
                );
            };
            if (cycle_interaction) {
                // 每 30 帧点一次导航，交替"锚点"/"Label"，保证每次都真的换页。
                if (frame % 30 == 10) {
                    click_navigation(interaction.presses % 2 == 0 ? "锚点" : "标签");
                    ++interaction.presses;
                    ++interaction.releases;
                    (void)application.dispatcher().drain();
                    const auto name = page_name();
                    if (name != interaction.last_page_key) {
                        ++interaction.route_switches;
                        interaction.last_page_key = name;
                    }
                }
            }
            else if (dialog_cycle) {
                // 每 60 帧开关一次 Dialog；模态打开期间不点导航（鼠标会被浮层挡住，真实行为）。
                if (frame % 60 == 30) {
                    dialog->open();
                    ++interaction.dialog_opens;
                }
                else if (frame % 60 == 45) {
                    dialog->close();
                    ++interaction.dialog_closes;
                }
                (void)application.dispatcher().drain();
            }
            else if (inject_interaction && frame == 2) {
                auto* anchors_button = find_button(overlay_host.get(), "锚点");
                if (anchors_button == nullptr) {
                    throw std::runtime_error(
                        "could not find the Anchors navigation button in shell"
                    );
                }
                const auto bounds = anchors_button->global_bounds();
                const auto point = nandina::foundation::NanPoint(
                    (bounds.get_left() + bounds.get_right()) * 0.5F,
                    (bounds.get_top() + bounds.get_bottom()) * 0.5F
                );
                interaction.radius_before = anchors_button->resolved_style().container.radius;
                tree.dispatch_mouse_move(
                    nandina::scene::MouseMoveEvent {point, nandina::foundation::NanPoint::zero()}
                );
                interaction.hovered = anchors_button->hovered();
                tree.dispatch_mouse_button(
                    nandina::scene::MouseButtonEvent {
                        nandina::scene::MouseButtonEvent::Button::left,
                        nandina::scene::MouseButtonEvent::Action::press,
                        point,
                    }
                );
                interaction.pressed = anchors_button->pressed();
                tree.dispatch_mouse_button(
                    nandina::scene::MouseButtonEvent {
                        nandina::scene::MouseButtonEvent::Button::left,
                        nandina::scene::MouseButtonEvent::Action::release,
                        point,
                    }
                );
                // 换页是投递给 dispatcher 的：宿主在 tasks 阶段取出来（与 NanWindow 一致）。
                (void)application.dispatcher().drain();
                interaction.route_switched = router.current_page_key()
                    == nandina::app::page_key<nandina::showcase::AnchorsPage>();
                interaction.selected_treatment =
                    anchors_button->treatment() == nandina::theme::ButtonTreatment::filled;
            }
            else if (inject_interaction && !cycle_interaction && frame == 20) {
                if (auto* button = find_button(overlay_host.get(), "锚点"); button != nullptr) {
                    interaction.radius_after = button->resolved_style().container.radius;
                }
            }
            else if (
                inject_interaction && !cycle_interaction && frame >= 3 && frame <= 24
                && frame % 3 == 0
            )
            {
                auto* button = find_button(overlay_host.get(), "锚点");
                std::cout << "  [anim] frame=" << frame << " radius="
                          << (button != nullptr ? button->resolved_style().container.radius : -1.0F)
                          << " state="
                          << (button != nullptr ? static_cast<int>(button->visual_state()) : -1)
                          << " pending=" << application.graph().has_pending_effects() << '\n';
            }

            if (overlay_enabled && !cycle_interaction && !dialog_cycle && frame == 1) {
                dialog->open();
            }
            nandina::render::DrawContext draw_context {device};
            tree.render(draw_context);
            // 设备级压力：不同尺寸/圆角的圆角矩形会各自生成参数块，用来观察缓存 miss/淘汰，
            // 而不修改页面本身（真实页面没有 300 个不同参数的图元时也能压到缓存）。
            for (int index = 0; index < stress_count; ++index) {
                const auto column = index % 20;
                const auto row = index / 20;
                const auto x = 20.0F + static_cast<float>(column) * 18.0F;
                const auto y = 20.0F + static_cast<float>(row) * 14.0F;
                device.draw_rounded_rect(
                    nandina::foundation::NanRect::from_ltrb(x, y, x + 12.0F, y + 10.0F),
                    2.0F + static_cast<float>(index % 5),
                    nandina::foundation::NanColor::from_hex(0x1F6FEB, 0.35F)
                );
            }
            device.end_frame();
            const auto draw_ended = std::chrono::steady_clock::now();
            if (frame >= 5) {
                const auto frame_layout_ms =
                    std::chrono::duration<double, std::milli>(layout_ended - layout_started)
                        .count();
                const auto frame_draw_ms =
                    std::chrono::duration<double, std::milli>(draw_ended - layout_ended).count();
                layout_passes_total += layout_passes;
                layout_ms += frame_layout_ms;
                draw_ms += frame_draw_ms;
                ++measured;
                if (samples.is_open()) {
                    const auto sdf = sdl_diagnostics->sdf_diagnostics();
                    samples << frame << ',' << (frame_layout_ms + frame_draw_ms) << ','
                            << frame_layout_ms << ',' << frame_draw_ms << ',' << layout_passes
                            << ',' << sdf.frame_binds << ',' << sdf.frame_unbinds << ',' << sdf.hits
                            << ',' << sdf.misses << ',' << sdf.cached << '\n';
                }
            }
            // 读回必须在 present **之前**：present 之后目标内容由驱动决定（曾经读到过空帧），
            // 像素回归的 harness 规则见 docs/references/visual_regression.md §5。
            const bool last_frame = frame + 1 >= frames_to_run;
            if (last_frame && capture_path != nullptr) {
                auto* shot = SDL_RenderReadPixels(renderer, nullptr);
                if (shot == nullptr) {
                    throw std::runtime_error(
                        std::string("SDL_RenderReadPixels: ") + SDL_GetError()
                    );
                }
                check_sdl(SDL_SaveBMP(shot, capture_path), "SDL_SaveBMP");
                SDL_DestroySurface(shot);
                std::cout << "captured frame " << frame + 1 << " to " << capture_path << '\n';
            }
            check_sdl(SDL_RenderPresent(renderer), "SDL_RenderPresent");

            ++frame;
            // 帧数到达就退出；此前只有 capture/trace 才停，性能采样不带截图时会一直跑到超时。
            if (frame >= frames_to_run) {
                if (recorder != nullptr) {
                    std::ofstream trace(trace_path);
                    recorder->dump(trace);
                    std::cout << "trace: " << recorder->call_count() << " calls -> " << trace_path
                              << '\n';
                }
                running = false;
            }
        }

        if (measured > 0) {
            std::cout << "frame cost over " << measured
                      << " frames: layout=" << (layout_ms / measured)
                      << " ms, draw=" << (draw_ms / measured)
                      << " ms, total=" << ((layout_ms + draw_ms) / measured) << " ms\n";
        }

        if (overlay_enabled) {
            std::cout << "overlay report: open=" << dialog->is_open()
                      << " overlay_count=" << overlay_host->overlay_count() << '\n';
        }

        if (cycle_interaction || dialog_cycle) {
            std::cout << "interaction cycle: presses=" << interaction.presses
                      << " releases=" << interaction.releases
                      << " dialog_opens=" << interaction.dialog_opens
                      << " dialog_closes=" << interaction.dialog_closes
                      << " route_switches=" << interaction.route_switches
                      << " page_after=" << page_name() << '\n';
        }
        if (inject_interaction && !cycle_interaction && !dialog_cycle) {
            std::cout << "interaction report: hovered=" << interaction.hovered
                      << " pressed=" << interaction.pressed
                      << " route_switched=" << interaction.route_switched
                      << " selected_treatment=" << interaction.selected_treatment << '\n';
            std::cout << "  hover radius tween: " << interaction.radius_before << " -> "
                      << interaction.radius_after << " (shell gain = +2)\n";
        }

        if (measured > 0) {
            std::cout << "layout passes=" << layout_passes_total << " over " << measured
                      << " frames\n";
        }
        {
            const auto sdf = sdl_diagnostics->sdf_diagnostics();
            std::cout << "sdf: format=" << sdl_diagnostics->sdf_shader_format()
                      << " binds=" << sdf.binds << " hits=" << sdf.hits << " misses=" << sdf.misses
                      << " cached=" << sdf.cached << " capacity=" << sdf.capacity << '\n';
#if defined(_WIN32)
            PROCESS_MEMORY_COUNTERS counters {};
            if (::GetProcessMemoryInfo(
                    ::GetCurrentProcess(),
                    &counters,
                    static_cast<DWORD>(sizeof(counters))
                ))
            {
                std::cout << "resources: max_rss_kb=" << (counters.PeakWorkingSetSize / 1024U)
                          << " texture_bytes=" << sdl_diagnostics->stats().texture_bytes << '\n';
            }
#else
            struct rusage usage {};
            if (getrusage(RUSAGE_SELF, &usage) == 0) {
                std::cout << "resources: max_rss_kb=" << usage.ru_maxrss
                          << " texture_bytes=" << sdl_diagnostics->stats().texture_bytes << '\n';
            }
#endif
        }
        const auto& stats = sdl_diagnostics->stats();
        std::cout << "device stats: frames=" << stats.frames << " rects=" << stats.rects
                  << " outlines=" << stats.rect_outlines << " rounded=" << stats.rounded_rects
                  << " rounded_outlines=" << stats.rounded_outlines << " circles=" << stats.circles
                  << " arcs=" << stats.arcs << " lines=" << stats.lines << " texts=" << stats.texts
                  << " textures=" << stats.texture_draws << " alpha_uploads=" << stats.alpha_uploads
                  << " clips=" << stats.clips << " cpu_vertices=" << stats.generated_vertices
                  << '\n';

        dialog.reset();
        overlay_host->clear_overlays();
        overlay_host->clear_content();
        tree.set_root(nullptr);
        outlet.reset();
        tree.clear_texture_cache();
        textures.clear();
    }
    catch (const std::exception& error) {
        std::cerr << "SDL page probe failed: " << error.what() << '\n';
        exit_code = 1;
    }

    if (renderer != nullptr)
        SDL_DestroyRenderer(renderer);
    if (gpu_device != nullptr)
        SDL_DestroyGPUDevice(gpu_device);
    if (window != nullptr)
        SDL_DestroyWindow(window);
    SDL_Quit();
    return exit_code;
}
