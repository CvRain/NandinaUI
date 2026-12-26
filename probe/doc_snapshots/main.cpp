//
// probe/doc_snapshots/main — 组件文档交互演示与批量离屏截图工具。
//
// 用法：
//   1. 交互模式（默认或 `--interactive`）：打开真实窗口，左侧切换场景并支持亮/暗色切换。
//        ./nandina_doc_snapshots [--scene button]
//   2. 批量/单场景离屏截图（输出 BMP，配合 tools/capture_doc_snapshots.py 转为压缩 PNG）：
//        ./nandina_doc_snapshots --capture-all --out /tmp/shots [--appearance both] [--scale 2]
//        ./nandina_doc_snapshots --capture button --out /tmp/shots [--renderer auto|gpu|sdl2d]
//   3. 列出所有已注册场景：
//        ./nandina_doc_snapshots --list
//

#include "scene_registry.hpp"

#include <nandina/app/detail/application_font_access.hpp>
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/foundation/nandina_color.hpp>
#include <nandina/foundation/transform2d.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/render/backends/sdl_device.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/texture_cache.hpp>
#include <nandina/resource/backends/memory_backend.hpp>
#include <nandina/scene/animation_host.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/text/font_context_access.hpp>
#include <nandina/text/font_pipeline.hpp>
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/scroll_view.hpp>
#include <nandina/widget/surface.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_render.h>

#include <algorithm>
#include <cctype>
#include <cmath>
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
    using nandina::doc_snapshots::SnapshotScene;
    using nandina::foundation::NanInsets;
    using nandina::foundation::NanSize;
    using nandina::theme::ColorAppearance;
    using nandina::theme::ColorToken;
    using nandina::theme::ScalarToken;
    using nandina::theme::ThemeColor;
    using nandina::theme::ThemePreference;
    using nandina::theme::ThemeScalar;
    using nandina::theme::ThemeSchemeId;
    using nandina::theme::TypographyRole;

    enum class RunMode {
        interactive,
        list,
        capture_one,
        capture_all,
    };

    enum class RendererMode {
        automatic,
        gpu,
        sdl2d,
    };

    enum class AppearanceMode {
        light,
        dark,
        both,
    };

    struct CliOptions {
        RunMode mode = RunMode::interactive;
        std::string scene_id;
        std::filesystem::path out_dir;
        RendererMode renderer = RendererMode::automatic;
        AppearanceMode appearance = AppearanceMode::both;
        float scale = 2.0F;
        std::string theme_family = "default";
        nandina::app::DefaultFontPolicy font_policy = nandina::app::DefaultFontPolicy::system;
    };

    void print_usage() {
        std::cout
            << "Usage: nandina_doc_snapshots [options]\n"
            << "  --list                             List registered doc scenes\n"
            << "  --interactive [--scene <id>]       Open interactive preview window (default)\n"
            << "  --capture <id> --out <dir>         Render one scene to BMP(s)\n"
            << "  --capture-all --out <dir>          Render all scenes to BMP(s)\n"
            << "  --appearance light|dark|both       Appearance(s) to capture (default: both)\n"
            << "  --scale <float>                    Pixel density scale (default: 2.0)\n"
            << "  --renderer auto|gpu|sdl2d          Offscreen backend (default: auto)\n"
            << "  --theme-family <name>              default|butter|fluent|material\n"
            << "  --font-policy system|legacy        Font discovery policy (default: system)\n";
    }

    auto parse_args(const int argc, char* argv[]) -> CliOptions {
        CliOptions opt;
        auto require_value = [&](int& i, const std::string_view flag) -> std::string_view {
            if (i + 1 >= argc) {
                throw std::invalid_argument(std::string("missing value for ") + std::string(flag));
            }
            return argv[++i];
        };
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg {argv[i]};
            if (arg == "--help" || arg == "-h") {
                print_usage();
                std::exit(0);
            }
            else if (arg == "--list") {
                opt.mode = RunMode::list;
            }
            else if (arg == "--interactive") {
                opt.mode = RunMode::interactive;
            }
            else if (arg == "--scene") {
                opt.scene_id = std::string(require_value(i, arg));
            }
            else if (arg == "--capture") {
                opt.mode = RunMode::capture_one;
                opt.scene_id = std::string(require_value(i, arg));
            }
            else if (arg == "--capture-all") {
                opt.mode = RunMode::capture_all;
            }
            else if (arg == "--out") {
                opt.out_dir = std::filesystem::path(require_value(i, arg));
            }
            else if (arg == "--appearance") {
                const auto v = require_value(i, arg);
                if (v == "light") {
                    opt.appearance = AppearanceMode::light;
                }
                else if (v == "dark") {
                    opt.appearance = AppearanceMode::dark;
                }
                else if (v == "both") {
                    opt.appearance = AppearanceMode::both;
                }
                else {
                    throw std::invalid_argument("invalid --appearance: " + std::string(v));
                }
            }
            else if (arg == "--scale") {
                const auto v = std::string(require_value(i, arg));
                opt.scale = std::stof(v);
                if (!std::isfinite(opt.scale) || opt.scale < 0.5F || opt.scale > 4.0F) {
                    throw std::invalid_argument("--scale must be in [0.5, 4.0]");
                }
            }
            else if (arg == "--renderer") {
                const auto v = require_value(i, arg);
                if (v == "auto") {
                    opt.renderer = RendererMode::automatic;
                }
                else if (v == "gpu") {
                    opt.renderer = RendererMode::gpu;
                }
                else if (v == "sdl2d") {
                    opt.renderer = RendererMode::sdl2d;
                }
                else {
                    throw std::invalid_argument("invalid --renderer: " + std::string(v));
                }
            }
            else if (arg == "--theme-family") {
                opt.theme_family = std::string(require_value(i, arg));
            }
            else if (arg == "--font-policy") {
                const auto v = require_value(i, arg);
                if (v == "system") {
                    opt.font_policy = nandina::app::DefaultFontPolicy::system;
                }
                else if (v == "legacy") {
                    opt.font_policy = nandina::app::DefaultFontPolicy::legacy_builtin;
                }
                else {
                    throw std::invalid_argument("invalid --font-policy: " + std::string(v));
                }
            }
            else {
                throw std::invalid_argument("unknown argument: " + std::string(arg));
            }
        }
        return opt;
    }

    void check_sdl(const bool ok, const std::string& operation) {
        if (!ok) {
            throw std::runtime_error(operation + ": " + SDL_GetError());
        }
    }

    void mount_snapshot_assets(nandina::resource::ResourceManager& resources) {
        const std::filesystem::path assets_root {NANDINA_DOC_SNAPSHOTS_ASSETS_DIR};
        if (!std::filesystem::is_directory(assets_root)) {
            return;
        }
        auto backend = std::make_shared<nandina::resource::MemoryBackend>("doc-snapshot-assets");
        std::uint64_t next_id = 1;
        for (const auto& entry: std::filesystem::recursive_directory_iterator(assets_root)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            std::string ext = entry.path().extension().string();
            for (char& ch: ext) {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
            std::string media_type;
            if (ext == ".jpg" || ext == ".jpeg") {
                media_type = "image/jpeg";
            }
            else if (ext == ".png") {
                media_type = "image/png";
            }
            else {
                continue;
            }
            const std::string key =
                std::filesystem::relative(entry.path(), assets_root).generic_string();
            std::ifstream input(entry.path(), std::ios::binary);
            if (!input) {
                continue;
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
            (void)backend->insert(
                nandina::resource::ResourceId(id_bytes),
                nandina::resource::ResourceKey(key),
                media_type,
                std::move(bytes)
            );
        }
        (void)resources.mount(std::move(backend), 0);
    }

    void select_theme_appearance(
        nandina::theme::ThemeManager& manager,
        const std::string& family,
        const ColorAppearance appearance
    ) {
        const std::string prefix = "nandina:" + family;
        const auto light = ThemeSchemeId::parse(prefix + "/light");
        const auto dark = ThemeSchemeId::parse(prefix + "/dark");
        if (!light || !dark) {
            throw std::invalid_argument("invalid theme family: " + family);
        }
        const auto preference =
            appearance == ColorAppearance::dark ? ThemePreference::dark : ThemePreference::light;
        const auto selected =
            manager.select(nandina::theme::AppearanceThemeSelection {*light, *dark, preference});
        if (!selected) {
            throw std::runtime_error(
                "failed to select theme family '" + family + "': " + selected.error().detail
            );
        }
    }

    // ─── 离线批量截图引擎（无窗口 GPU SDF 优先，自动回落 SDL software） ────
    class OffscreenRenderer {
    public:
        explicit OffscreenRenderer(const RendererMode mode) {
            check_sdl(SDL_Init(SDL_INIT_VIDEO), "SDL_Init");
            if (mode != RendererMode::sdl2d) {
#if defined(_WIN32)
                constexpr auto shader_format = SDL_GPU_SHADERFORMAT_DXIL;
#elif defined(__APPLE__)
                constexpr auto shader_format = SDL_GPU_SHADERFORMAT_METAL;
#else
                constexpr auto shader_format = SDL_GPU_SHADERFORMAT_SPIRV;
#endif
                gpu_device_ = SDL_CreateGPUDevice(shader_format, false, nullptr);
                if (gpu_device_ != nullptr) {
                    renderer_ = SDL_CreateGPURenderer(gpu_device_, nullptr);
                    if (renderer_ == nullptr) {
                        SDL_DestroyGPUDevice(gpu_device_);
                        gpu_device_ = nullptr;
                    }
                    else {
                        backend_name_ = "gpu-sdf";
                    }
                }
                if (renderer_ == nullptr && mode == RendererMode::gpu) {
                    throw std::runtime_error(
                        std::string("failed to create GPU renderer: ") + SDL_GetError()
                    );
                }
            }
            if (renderer_ == nullptr) {
                hidden_window_ = SDL_CreateWindow("doc_snapshots", 64, 64, SDL_WINDOW_HIDDEN);
                if (hidden_window_ == nullptr) {
                    throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
                }
                renderer_ = SDL_CreateRenderer(hidden_window_, SDL_SOFTWARE_RENDERER);
                if (renderer_ == nullptr) {
                    throw std::runtime_error(std::string("SDL_CreateRenderer: ") + SDL_GetError());
                }
                backend_name_ = "sdl2d-software";
            }
        }

        ~OffscreenRenderer() {
            if (renderer_ != nullptr) {
                SDL_DestroyRenderer(renderer_);
            }
            if (gpu_device_ != nullptr) {
                SDL_DestroyGPUDevice(gpu_device_);
            }
            if (hidden_window_ != nullptr) {
                SDL_DestroyWindow(hidden_window_);
            }
            SDL_Quit();
        }

        OffscreenRenderer(const OffscreenRenderer&) = delete;
        auto operator=(const OffscreenRenderer&) -> OffscreenRenderer& = delete;

        [[nodiscard]] auto renderer() noexcept -> SDL_Renderer& {
            return *renderer_;
        }

        [[nodiscard]] auto backend_name() const noexcept -> std::string_view {
            return backend_name_;
        }

    private:
        SDL_Window* hidden_window_ = nullptr;
        SDL_GPUDevice* gpu_device_ = nullptr;
        SDL_Renderer* renderer_ = nullptr;
        std::string backend_name_;
    };

    void capture_scene_once(
        OffscreenRenderer& host,
        nandina::app::NanApplication& app,
        nandina::render::SdlRenderDevice& device,
        nandina::text::FontContext& font_context,
        const nandina::text::TextPipeline& default_pipeline,
        nandina::render::TextureCache& textures,
        const SnapshotScene& scene,
        const ColorAppearance appearance,
        const std::string& theme_family,
        const float scale,
        const std::filesystem::path& output_bmp
    ) {
        select_theme_appearance(app.theme_manager(), theme_family, appearance);

        const int pixel_w = std::max(1, static_cast<int>(std::lround(scene.width * scale)));
        const int pixel_h = std::max(1, static_cast<int>(std::lround(scene.height * scale)));
        SDL_Texture* target = SDL_CreateTexture(
            &host.renderer(),
            SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_TARGET,
            pixel_w,
            pixel_h
        );
        if (target == nullptr) {
            throw std::runtime_error(std::string("SDL_CreateTexture(target): ") + SDL_GetError());
        }
        struct TargetGuard {
            SDL_Renderer* renderer;
            SDL_Texture* texture;
            ~TargetGuard() {
                (void)SDL_SetRenderTarget(renderer, nullptr);
                SDL_DestroyTexture(texture);
            }
        } target_guard {&host.renderer(), target};

        check_sdl(SDL_SetRenderTarget(&host.renderer(), target), "SDL_SetRenderTarget");
        check_sdl(SDL_SetRenderScale(&host.renderer(), scale, scale), "SDL_SetRenderScale");

        nandina::scene::NanSceneTree tree;
        tree.set_font_context(font_context);
        tree.set_texture_cache(textures);
        tree.set_theme_manager(app.theme_manager());
        tree.set_default_text_pipeline(default_pipeline);

        auto overlay_host = nandina::scene::OverlayHost::create();
        auto scope = std::make_unique<nandina::reactive::ReactiveScope>(app.graph());
        const auto ui = nandina::widget::BuildContext(
            app.graph(),
            *scope,
            app.theme_manager(),
            &app.resources(),
            overlay_host.get()
        );

        std::function<void()> after_mount;
        auto content = scene.build(ui, after_mount);
        if (!content) {
            throw std::runtime_error("scene '" + scene.id + "' returned null root");
        }
        overlay_host->set_content(std::move(content));
        tree.set_root(overlay_host);

        const NanSize logical_size {
            static_cast<float>(scene.width),
            static_cast<float>(scene.height),
        };
        const int frames = std::max(2, scene.settle_frames);
        constexpr float step_dt = 0.05F;
        for (int frame = 0; frame < frames; ++frame) {
            textures.begin_frame();
            (void)app.dispatcher().drain();
            if (frame == 1 && after_mount) {
                after_mount();
            }
            tree.process(step_dt);
            tree.flush_tree_mutations();
            tree.flush_deferred_deletes();
            app.graph().flush();
            tree.advance_animations(step_dt);
            (void)tree.layout_root(logical_size);
            (void)tree.update_semantics();

            const auto bg = app.theme_manager().theme().palette.background;
            device.begin_frame();
            device.clear(bg);
            nandina::render::DrawContext draw_context(
                device,
                nandina::foundation::NanTransform2D::identity(),
                nandina::render::RenderScale {
                    .logical_to_screen = 1.0F,
                    .screen_to_physical = scale,
                }
            );
            tree.render(draw_context);
            device.end_frame();
        }

        // 确保渲染管线提交完成后读回目标纹理像素
        check_sdl(SDL_FlushRenderer(&host.renderer()), "SDL_FlushRenderer");
        auto* surface = SDL_RenderReadPixels(&host.renderer(), nullptr);
        if (surface == nullptr) {
            throw std::runtime_error(std::string("SDL_RenderReadPixels: ") + SDL_GetError());
        }
        struct SurfaceGuard {
            SDL_Surface* ptr;
            ~SurfaceGuard() {
                SDL_DestroySurface(ptr);
            }
        } surface_guard {surface};

        std::filesystem::create_directories(output_bmp.parent_path());
        check_sdl(SDL_SaveBMP(surface, output_bmp.string().c_str()), "SDL_SaveBMP");

        overlay_host->clear_overlays();
        overlay_host->clear_content();
        tree.set_root(nullptr);
        scope->clear();
        tree.clear_texture_cache();

        std::cout << "captured " << scene.id << " ("
                  << (appearance == ColorAppearance::dark ? "dark" : "light") << ", " << pixel_w
                  << "x" << pixel_h << ", " << host.backend_name() << ") -> " << output_bmp.string()
                  << '\n';
    }

    auto run_capture(const CliOptions& opt) -> int {
        if (opt.out_dir.empty()) {
            throw std::invalid_argument("--capture / --capture-all requires --out <dir>");
        }
        std::vector<const SnapshotScene*> targets;
        if (opt.mode == RunMode::capture_all) {
            for (const auto& s: nandina::doc_snapshots::all_scenes()) {
                targets.push_back(&s);
            }
        }
        else {
            const auto* found = nandina::doc_snapshots::find_scene(opt.scene_id);
            if (found == nullptr) {
                throw std::invalid_argument("unknown scene id: " + opt.scene_id);
            }
            targets.push_back(found);
        }

        std::vector<ColorAppearance> appearances;
        if (opt.appearance == AppearanceMode::light || opt.appearance == AppearanceMode::both) {
            appearances.push_back(ColorAppearance::light);
        }
        if (opt.appearance == AppearanceMode::dark || opt.appearance == AppearanceMode::both) {
            appearances.push_back(ColorAppearance::dark);
        }

        OffscreenRenderer host(opt.renderer);
        auto config = nandina::app::NanApplicationConfig::for_process("com.nandina.doc_snapshots");
        config.default_font_policy = opt.font_policy;
        nandina::app::NanApplication app(std::move(config));
        mount_snapshot_assets(app.resources());
        nandina::theme::register_default_theme_families(app.theme_manager());

        auto device = nandina::render::SdlRenderDevice(host.renderer());
        auto fonts = nandina::text::FontPipelineCache(
            device,
            nandina::app::detail::ApplicationFontAccess::font_loader(app),
            nandina::app::detail::ApplicationFontAccess::font_families(app)
        );
        auto font_context = nandina::text::detail::FontContextAccess::create(fonts);
        const auto default_pipeline = fonts.get({});
        if (!default_pipeline) {
            throw std::runtime_error(
                "failed to create default text pipeline: " + default_pipeline.error().message
            );
        }
        auto textures = nandina::render::TextureCache(
            device,
            nandina::render::TextureCacheLimits {},
            nandina::render::TextureCacheAsyncServices {
                .decoder = app.image_decoder(),
            }
        );

        for (const auto* scene: targets) {
            for (const auto appearance: appearances) {
                const std::string suffix =
                    appearance == ColorAppearance::dark ? "_dark.bmp" : "_light.bmp";
                capture_scene_once(
                    host,
                    app,
                    device,
                    *font_context,
                    (*default_pipeline)->pipeline(),
                    textures,
                    *scene,
                    appearance,
                    opt.theme_family,
                    opt.scale,
                    opt.out_dir / (scene->id + suffix)
                );
            }
        }
        textures.clear();
        return 0;
    }

    // ─── 交互式演示窗口（左侧场景列表 + 亮暗切换 + 右侧实时预览） ───────────
    class DocSnapshotsWindow final: public nandina::app::NanWindow {
    public:
        DocSnapshotsWindow(
            nandina::app::NanApplication& app,
            const nandina::app::WindowConfig& config,
            std::string initial_scene,
            std::string theme_family
        ):
            NanWindow(app, config),
            app_(app),
            initial_scene_(std::move(initial_scene)),
            theme_family_(std::move(theme_family)) {}

    protected:
        void on_setup() override {
            NanWindow::on_setup();
            shell_scope_ = std::make_unique<nandina::reactive::ReactiveScope>(graph());
            const auto ui = nandina::widget::BuildContext(
                graph(),
                *shell_scope_,
                app_.theme_manager(),
                &app_.resources(),
                &overlay_host()
            );

            auto sidebar_items = nandina::widget::authoring::column()
                                     .gap(4.0F)
                                     .width(nandina::widget::authoring::fill)
                                     .build();

            sidebar_items->add(ui.make<nandina::widget::Label>("文档示例预览")
                                   .typography_role(TypographyRole::subtitle)
                                   .build());
            sidebar_items->add(ui.make<nandina::widget::Label>("点击切换组件并实时交互")
                                   .typography_role(TypographyRole::caption)
                                   .color_token(ColorToken::muted_foreground)
                                   .build());
            sidebar_items->add(
                ui.make<nandina::widget::Divider>().width(nandina::widget::authoring::fill).build()
            );

            for (const auto& scene: nandina::doc_snapshots::all_scenes()) {
                auto btn = ui.make<nandina::widget::Button>(scene.title)
                               .treatment(nandina::theme::ButtonTreatment::ghost)
                               .label_align(nandina::theme::TextAlign::start)
                               .width(nandina::widget::authoring::fill)
                               .on_click([this, id = scene.id] { load_scene(id); })
                               .build();
                nav_buttons_.emplace_back(scene.id, btn);
                sidebar_items->add(std::move(btn));
            }

            auto toggle_btn =
                ui.make<nandina::widget::Button>("切换 亮 / 暗 外观")
                    .treatment(nandina::theme::ButtonTreatment::outlined)
                    .width(nandina::widget::authoring::fill)
                    .on_click([this] {
                        dark_mode_ = !dark_mode_;
                        select_theme_appearance(
                            app_.theme_manager(),
                            theme_family_,
                            dark_mode_ ? ColorAppearance::dark : ColorAppearance::light
                        );
                    })
                    .build();

            auto sidebar_col =
                ui.column(
                      ui.expanded(ui.scroll_view(std::move(sidebar_items))
                                      .width(nandina::widget::authoring::fill)
                                      .height(nandina::widget::authoring::fill)),
                      ui.make<nandina::widget::Divider>().width(nandina::widget::authoring::fill),
                      std::move(toggle_btn)
                )
                    .gap(12.0F)
                    .width(220.0F)
                    .height(nandina::widget::authoring::fill)
                    .build();

            auto sidebar = ui.surface(std::move(sidebar_col))
                               .box_style(
                                   nandina::theme::BoxStyle {
                                       .fill = ThemeColor::token(ColorToken::surface),
                                       .border = ThemeColor::token(ColorToken::border),
                                       .border_width = ThemeScalar::token(ScalarToken::border_thin),
                                       .radius = ThemeScalar::literal(0.0F),
                                   }
                               )
                               .padding(NanInsets::all(14.0F))
                               .height(nandina::widget::authoring::fill)
                               .build();

            scene_title_ =
                ui.make<nandina::widget::Label>("").typography_role(TypographyRole::title).build();
            scene_meta_ = ui.make<nandina::widget::Label>("")
                              .typography_role(TypographyRole::caption)
                              .color_token(ColorToken::muted_foreground)
                              .build();

            stage_host_ = ui.center()
                              .width(nandina::widget::authoring::fill)
                              .height(nandina::widget::authoring::fill)
                              .build();

            auto right_pane =
                ui.padding(
                      NanInsets::all(24.0F),
                      ui.column(
                            ui.row(scene_title_, scene_meta_)
                                .gap(12.0F)
                                .cross_alignment(nandina::widget::LayoutAlignment::end),
                            ui.expanded(stage_host_)
                      )
                          .gap(12.0F)
                          .width(nandina::widget::authoring::fill)
                          .height(nandina::widget::authoring::fill)
                )
                    .width(nandina::widget::authoring::fill)
                    .height(nandina::widget::authoring::fill)
                    .build();

            auto root = ui.row(std::move(sidebar), ui.expanded(std::move(right_pane)))
                            .width(nandina::widget::authoring::fill)
                            .height(nandina::widget::authoring::fill)
                            .build();

            set_content(std::move(root));

            const auto& scenes = nandina::doc_snapshots::all_scenes();
            if (!initial_scene_.empty()
                && nandina::doc_snapshots::find_scene(initial_scene_) != nullptr)
            {
                load_scene(initial_scene_);
            }
            else if (!scenes.empty()) {
                load_scene(scenes.front().id);
            }
        }

        void on_frame(const float /*dt*/) override {
            if (pending_after_mount_) {
                auto action = std::move(pending_after_mount_);
                pending_after_mount_ = {};
                action();
            }
        }

    private:
        void load_scene(const std::string& id) {
            const auto* scene = nandina::doc_snapshots::find_scene(id);
            if (scene == nullptr || !stage_host_) {
                return;
            }
            overlay_host().clear_overlays();
            scene_scope_ = std::make_unique<nandina::reactive::ReactiveScope>(graph());
            const auto ui = nandina::widget::BuildContext(
                graph(),
                *scene_scope_,
                app_.theme_manager(),
                &app_.resources(),
                &overlay_host()
            );
            std::function<void()> after_mount;
            auto built = scene->build(ui, after_mount);
            built->set_width(static_cast<float>(scene->width));
            built->set_height(static_cast<float>(scene->height));
            stage_host_->set_child(std::move(built));
            pending_after_mount_ = std::move(after_mount);

            if (scene_title_) {
                scene_title_->set_text(scene->title);
            }
            if (scene_meta_) {
                scene_meta_->set_text(
                    scene->category + " · " + std::to_string(scene->width) + "×"
                    + std::to_string(scene->height) + " 逻辑 px"
                );
            }
            for (const auto& [btn_id, button]: nav_buttons_) {
                button->set_treatment(
                    btn_id == id ? nandina::theme::ButtonTreatment::tonal
                                 : nandina::theme::ButtonTreatment::ghost
                );
            }
        }

        nandina::app::NanApplication& app_;
        std::string initial_scene_;
        std::string theme_family_;
        bool dark_mode_ = false;
        std::unique_ptr<nandina::reactive::ReactiveScope> shell_scope_;
        std::unique_ptr<nandina::reactive::ReactiveScope> scene_scope_;
        std::shared_ptr<nandina::widget::Label> scene_title_;
        std::shared_ptr<nandina::widget::Label> scene_meta_;
        std::shared_ptr<nandina::widget::Center> stage_host_;
        std::vector<std::pair<std::string, std::shared_ptr<nandina::widget::Button>>> nav_buttons_;
        std::function<void()> pending_after_mount_;
    };

    auto run_interactive(const CliOptions& opt) -> int {
        auto config = nandina::app::NanApplicationConfig::for_process("com.nandina.doc_snapshots");
        config.default_font_policy = opt.font_policy;
        nandina::app::NanApplication app(std::move(config));
        mount_snapshot_assets(app.resources());
        nandina::theme::register_default_theme_families(app.theme_manager());
        select_theme_appearance(app.theme_manager(), opt.theme_family, ColorAppearance::light);

        DocSnapshotsWindow window(
            app,
            nandina::app::WindowConfig {
                .title = "NandinaUI 组件文档示例预览",
                .width = 1080,
                .height = 680,
            },
            opt.scene_id,
            opt.theme_family
        );
        return app.run(window);
    }

} // namespace

int main(const int argc, char* argv[]) {
    try {
        const auto opt = parse_args(argc, argv);
        if (opt.mode == RunMode::list) {
            for (const auto& s: nandina::doc_snapshots::all_scenes()) {
                std::cout << s.id << '\t' << s.width << 'x' << s.height << '\t' << s.category
                          << '\t' << s.title << '\n';
            }
            return 0;
        }
        if (opt.mode == RunMode::capture_one || opt.mode == RunMode::capture_all) {
            return run_capture(opt);
        }
        return run_interactive(opt);
    }
    catch (const std::exception& error) {
        std::cerr << "nandina_doc_snapshots error: " << error.what() << '\n';
        return 1;
    }
}
