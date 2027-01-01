//
// Created by cvrain on 2026/7/4.
//

#include "nan_application.hpp"

#include "../render/image_decoder.hpp"
#include "detail/application_font_access.hpp"
#include "nan_window.hpp"
#include "system_preferences.hpp"

#include "../foundation/nan_logger.hpp"
#include "../resource/backends/builtin_backend.hpp"
#include "../resource/backends/directory_backend.hpp"
#ifdef NANDINA_HAS_RESOURCE_SQLITE
    #include "../resource/backends/sqlite_backend.hpp"
#endif
#include "../resource/build_location.hpp"
#include "../resource/platform_resource_locator.hpp"
#include "../text/font_family.hpp"
#include "../text/font_loader.hpp"
#include "../text/system_fonts.hpp"
#include "../theme/builtin_themes.hpp"
#include "../theme/detail/style_import.hpp"
#if defined(__linux__)
    #include "detail/desktop_font_preferences.hpp"
#elif defined(_WIN32)
    #include "../text/detail/windows_font_backend.hpp"
#endif

#include <cmath>

namespace nandina::app
{

    namespace
    {
        class ConfiguredWindow final: public NanWindow {
        public:
            ConfiguredWindow(
                NanApplication& application,
                WindowConfig config,
                Routes routes,
                std::move_only_function<void(NanRouter&)> setup
            ):
                NanWindow(application, std::move(config)),
                routes_(std::move(routes)),
                setup_(std::move(setup)) {}

        protected:
            void on_setup() override {
                auto& router = use_routes(std::move(routes_));
                auto setup = std::move(setup_);
                std::invoke(setup, router);
            }

        private:
            Routes routes_;
            std::move_only_function<void(NanRouter&)> setup_;
        };

        void install_builtin_services(
            resource::ResourceManager& resources,
            std::vector<std::shared_ptr<resource::IResourceBackend>>& backends,
            text::FontFamilyRegistry& families,
            text::FontLoader& loader,
            const DefaultFontPolicy font_policy
        ) {
            auto builtin = resource::BuiltinBackend::create();
            (void)resources.mount(builtin, -1000);
            backends.push_back(std::move(builtin));
            auto registered = text::register_builtin_default_font_family(families);
            if (!registered) {
                throw std::runtime_error(
                    "NanApplication: cannot register built-in default font family"
                );
            }
            if (font_policy == DefaultFontPolicy::system) {
                text::SystemFontHint hint {};
#if defined(__linux__)
                const auto prefs = detail::query_linux_desktop_font_preferences();
                hint.ui_raw = prefs.ui_font_raw;
                hint.mono_raw = prefs.mono_font_raw;
                hint.ui_is_qt_format = prefs.ui_is_qt_format;
                hint.mono_is_qt_format = prefs.mono_is_qt_format;
                hint.ui_source = prefs.ui_source;
                hint.mono_source = prefs.mono_source;
#elif defined(_WIN32)
                hint = text::detail::query_windows_font_env_hint();
#endif
                if (const auto installed =
                        text::register_system_default_fonts(resources, families, loader, hint);
                    installed && installed->installed_ui_family)
                {
                    log::get("app.application")
                        .info(
                            "NanApplication: system default font ui='{}' ({} faces, {} fallbacks, cjk={}, source={}) mono='{}'",
                            installed->resolved_ui_family,
                            installed->ui_face_count,
                            installed->fallback_face_count,
                            installed->has_cjk_coverage,
                            hint.ui_source.empty() ? "default" : hint.ui_source,
                            installed->installed_mono_family ? installed->resolved_mono_family
                                                             : "none"
                        );
                    return;
                }
            }
            // 确定性内嵌策略或系统默认字体发现失败时，沿用历史目录扫描 CJK 回退；找不到时静默降级。
            (void)text::register_system_cjk_fallback(resources, families);
        }
    } // namespace

    struct NanApplication::FontServices {
        explicit FontServices(resource::ResourceManager& resources): loader(resources) {}

        text::FontFamilyRegistry families;
        text::FontLoader loader;
    };

    auto detail::ApplicationFontAccess::font_loader(NanApplication& app) -> text::FontLoader& {
        return app.font_services_->loader;
    }

    auto detail::ApplicationFontAccess::font_families(NanApplication& app)
        -> text::FontFamilyRegistry& {
        return app.font_services_->families;
    }

    NanApplication::NanApplication(): image_decoder_(render::make_cpu_image_decoder()) {
        log::initialize();
        font_services_ = std::make_unique<FontServices>(resources_);
        install_builtin_services(
            resources_,
            resource_backends_,
            font_services_->families,
            font_services_->loader,
            DefaultFontPolicy::system
        );
        theme::register_default_theme_families(theme_manager_);
        log::get("app.application").info("NanApplication: initialized");
    }

    NanApplication::NanApplication(NanApplicationConfig config):
        application_id_(std::move(config.application_id)),
        image_decoder_(render::make_cpu_image_decoder()) {
        log::initialize({.name = application_id_.empty() ? "nandina" : application_id_});
        font_services_ = std::make_unique<FontServices>(resources_);
        install_builtin_services(
            resources_,
            resource_backends_,
            font_services_->families,
            font_services_->loader,
            config.default_font_policy
        );
        if (config.register_builtin_themes) {
            theme::register_default_theme_families(theme_manager_);
        }
        // 默认不发现包：只有显式配置 resource_package 才建立平台定位并自动开包。
        // 其他场景由应用通过 mount_resource_backend() 注入后端。
        if (!config.resource_package.empty()) {
            auto locator = resource::PlatformResourceLocator::create({
                .application_id = application_id_,
                .executable_path = std::move(config.executable_path),
                .environment = std::move(config.environment),
            });
            if (!locator) {
                throw std::invalid_argument("NanApplication: " + locator.error());
            }
            platform_paths_ = std::move(*locator);
            [[maybe_unused]] int priority = 1000;
            for (const auto& location: platform_paths_->resource_roots()) {
                // 开发期：优先消费 build-tree 元数据 resource-location.json，挂载其指向的
                // 构建树包；相对 package_root 按元数据所在目录解析；若元数据记录的绝对路径在
                // 目标机不存在（例如直接打包/拷贝构建目录），自动回落挂载同目录本地包。
                std::filesystem::path database = location.root / config.resource_package;
                std::filesystem::path external_root = location.root;
                const auto metadata_path = location.root / "resource-location.json";
                std::error_code metadata_error;
                if (std::filesystem::exists(metadata_path, metadata_error) && !metadata_error) {
                    if (const auto metadata = resource::read_build_location_metadata(metadata_path))
                    {
                        const auto resolved_root = metadata->package_root.is_relative()
                            ? (location.root / metadata->package_root).lexically_normal()
                            : metadata->package_root;
                        const auto metadata_database = resolved_root / metadata->database;
                        std::error_code candidate_error;
                        if (std::filesystem::exists(metadata_database, candidate_error)
                            && !candidate_error)
                        {
                            database = metadata_database;
                            external_root = resolved_root;
                        }
                        else {
                            const auto local_named_database = location.root / metadata->database;
                            std::error_code local_error;
                            if (std::filesystem::exists(local_named_database, local_error)
                                && !local_error)
                            {
                                log::get("app.application")
                                    .warn(
                                        "NanApplication: build metadata {} points to missing {}; "
                                        "falling back to local package {}",
                                        metadata_path.string(),
                                        metadata_database.string(),
                                        local_named_database.string()
                                    );
                                database = local_named_database;
                                external_root = location.root;
                            }
                            else {
                                database = metadata_database;
                                external_root = resolved_root;
                            }
                        }
                    }
                    else {
                        log::get("app.application")
                            .warn(
                                "NanApplication: {}: {}",
                                metadata_path.string(),
                                metadata.error()
                            );
                    }
                }
                std::error_code error;
                if (!std::filesystem::exists(database, error)) {
                    if (error) {
                        throw std::runtime_error(
                            "NanApplication: cannot inspect resource package path"
                        );
                    }
                    --priority;
                    continue;
                }
#ifdef NANDINA_HAS_RESOURCE_SQLITE
                auto backend = resource::SQLiteBackend::open({
                    .name = "package:" + database.string(),
                    .database = database,
                    .external_root = external_root,
                });
                if (!backend) {
                    throw std::runtime_error(
                        "NanApplication: cannot mount resource package " + database.string() + ": "
                        + backend.error().message
                    );
                }
                (void)resources_.mount(*backend, priority);
                resource_backends_.push_back(std::move(*backend));
#else
                throw std::runtime_error(
                    "NanApplication: backend_unavailable: resource package requires resource_sqlite"
                );
#endif
                --priority;
            }
        }
        log::get("app.application").info("NanApplication: initialized {}", application_id_);
    }

    NanApplication::~NanApplication() {
        background_executor_.shutdown();
        dispatcher_.shutdown();
    }

    auto NanApplication::graph() -> reactive::Graph& {
        return graph_;
    }

    void NanApplication::set_theme(theme::NanTheme theme) {
        auto content =
            std::make_shared<const theme::ThemeSchemeContent>(theme::ThemeSchemeContent::from(
                theme::design_system_from_theme(theme),
                theme::ColorAppearance::light
            ));
        (void)theme_manager_.select(
            theme::FixedThemeSelection {
                theme::UnregisteredThemeSource {std::move(content), theme::ColorAppearance::light}
            }
        );
    }

    auto NanApplication::theme() const -> const theme::NanTheme& {
        return theme_manager_.theme();
    }

    auto NanApplication::theme_manager() -> theme::ThemeManager& {
        return theme_manager_;
    }

    auto NanApplication::theme_manager() const -> const theme::ThemeManager& {
        return theme_manager_;
    }

    auto NanApplication::apply_styles(const theme::StyleDocument& document)
        -> std::expected<void, std::string> {
        return theme::detail::StyleImport::apply(document, theme_manager_, [&] {
            return register_font_families(document.font_families);
        });
    }

    auto NanApplication::load_styles(const std::filesystem::path& path)
        -> std::expected<void, std::string> {
        auto document = theme::load_style_document(path);
        if (!document) {
            return std::unexpected(document.error());
        }
        return apply_styles(*document);
    }

    auto NanApplication::resources() -> resource::ResourceManager& {
        return resources_;
    }
    auto NanApplication::resources() const -> const resource::ResourceManager& {
        return resources_;
    }

    void NanApplication::mount_resource_backend(
        std::shared_ptr<resource::IResourceBackend> backend,
        const int priority
    ) {
        if (!backend) {
            throw std::invalid_argument("NanApplication::mount_resource_backend: null backend");
        }
        (void)resources_.mount(backend, priority);
        resource_backends_.push_back(std::move(backend));
    }

    auto NanApplication::mount_directory(
        std::filesystem::path root,
        std::string key_prefix,
        const int priority
    ) -> resource::ResourceResult<void> {
        auto backend = resource::DirectoryBackend::open_directory(
            std::move(root),
            resource::DirectoryScanOptions {
                .name = key_prefix.empty() ? "directory" : key_prefix,
                .key_prefix = std::move(key_prefix),
            }
        );
        if (!backend) {
            return std::unexpected(std::move(backend.error()));
        }
        mount_resource_backend(std::move(*backend), priority);
        return {};
    }

    auto NanApplication::register_font_family(const theme::FontFamilyDeclaration& declaration)
        -> std::expected<void, std::string> {
        const std::span<const theme::FontFamilyDeclaration, 1> single {&declaration, 1};
        return register_font_families(single);
    }

    auto NanApplication::register_font_families(
        const std::span<const theme::FontFamilyDeclaration> declarations
    ) -> std::expected<void, std::string> {
        if (auto applied = text::apply_font_declarations(font_services_->families, declarations);
            !applied)
        {
            return std::unexpected(applied.error().message);
        }
        return {};
    }

    auto NanApplication::application_id() const noexcept -> std::string_view {
        return application_id_;
    }

    auto NanApplication::image_decoder() -> std::shared_ptr<render::IImageDecoder> {
        return image_decoder_;
    }

    void NanApplication::set_image_decoder(std::shared_ptr<render::IImageDecoder> decoder) {
        image_decoder_ = std::move(decoder);
    }

    auto NanApplication::platform_paths() const -> const resource::PlatformResourceLocator& {
        if (!platform_paths_) {
            throw std::logic_error(
                "NanApplication::platform_paths: no resource package is configured (resource_package is empty)"
            );
        }
        return *platform_paths_;
    }

    auto NanApplication::dispatcher() -> UiDispatcher& {
        return dispatcher_;
    }

    auto NanApplication::background_executor() -> BackgroundExecutor& {
        return background_executor_;
    }

    auto NanApplication::store_base() -> NanStore* {
        return store_.get();
    }

    auto NanApplication::store_type_key() const -> StoreKey {
        return store_key_;
    }

    namespace
    {
        [[nodiscard]] auto normalized_text_scale(const std::optional<float> value) noexcept
            -> float {
            if (!value.has_value()) {
                return 1.0F;
            }
            const float scale = *value;
            return std::isfinite(scale) && scale > 0.0F ? scale : 1.0F;
        }
    } // namespace

    void NanApplication::attach_system_preferences(ISystemPreferencesSource* source) {
        if (source == nullptr) {
            return;
        }
        // 首个非空来源生效：应用在窗口打开前注入的来源优先于平台窗口随后自动接入的来源。
        if (system_preferences_ != nullptr) {
            return;
        }
        system_preferences_ = source;
    }

    void NanApplication::detach_system_preferences() noexcept {
        system_preferences_ = nullptr;
        os_text_scale_.reset();
        os_appearance_.reset();
        os_reduced_motion_.reset();
        // detach 是 noexcept（且会在窗口析构与打开失败路径调用），不能让 ThemeManager 的
        // require_idle() 或观察者异常触发 std::terminate()。两项复位各自隔离，尽量收敛状态。
        const theme::SystemPreferences default_host {
            .appearance = theme::ColorAppearance::light,
            .reduced_motion = false,
        };
        try {
            if (theme_manager_.system_preferences() != default_host) {
                theme_manager_.set_system_preferences(default_host);
            }
        }
        catch (const std::exception& error) {
            try {
                log::get("app.application")
                    .warn(
                        "NanApplication::detach_system_preferences: failed to reset host "
                        "preferences: {}",
                        error.what()
                    );
            }
            catch (...) {
            }
        }
        catch (...) {
        }
        try {
            (void)apply_effective_text_scale();
        }
        catch (const std::exception& error) {
            try {
                log::get("app.application")
                    .warn(
                        "NanApplication::detach_system_preferences: failed to reset text "
                        "scaling: {}",
                        error.what()
                    );
            }
            catch (...) {
            }
        }
        catch (...) {
        }
    }

    auto NanApplication::system_preferences_source() const noexcept -> ISystemPreferencesSource* {
        return system_preferences_;
    }

    auto NanApplication::sync_system_preferences() -> bool {
        if (system_preferences_ == nullptr) {
            os_text_scale_.reset();
            os_appearance_.reset();
            os_reduced_motion_.reset();
        }
        else {
            const auto snapshot = system_preferences_->snapshot();
            os_text_scale_ = snapshot.text_scale;
            os_appearance_ = snapshot.appearance;
            os_reduced_motion_ = snapshot.reduced_motion;
        }
        return apply_system_preferences();
    }

    auto NanApplication::poll_system_preferences() -> bool {
        if (system_preferences_ == nullptr) {
            return false;
        }
        // 平台来源自己节流；未变化时不会产生 theme revision。
        const auto changed = system_preferences_->poll_changes();
        if (!changed.has_value()) {
            return false;
        }
        os_text_scale_ = changed->text_scale;
        os_appearance_ = changed->appearance;
        os_reduced_motion_ = changed->reduced_motion;
        return apply_system_preferences();
    }

    void NanApplication::set_text_scale_override(
        const std::optional<float> scale,
        const float max_text_px
    ) {
        // 显式给出但非法的值按 1.0 处理；nullopt 表示"跟随 OS 来源"。
        text_scale_override_ =
            scale.has_value() ? std::optional<float>(normalized_text_scale(scale)) : std::nullopt;
        text_scale_max_px_ = std::isfinite(max_text_px) && max_text_px >= 0.0F ? max_text_px : 0.0F;
        (void)apply_effective_text_scale();
    }

    auto NanApplication::text_scale_override() const noexcept -> std::optional<float> {
        return text_scale_override_;
    }

    auto NanApplication::effective_text_scale() const noexcept -> float {
        return effective_text_scale_;
    }

    auto NanApplication::apply_system_preferences() -> bool {
        const theme::SystemPreferences desired_host {
            .appearance = os_appearance_.value_or(theme::ColorAppearance::light),
            .reduced_motion = os_reduced_motion_.value_or(false),
        };
        bool changed = false;
        if (theme_manager_.system_preferences() != desired_host) {
            theme_manager_.set_system_preferences(desired_host);
            changed = true;
        }
        if (apply_effective_text_scale()) {
            changed = true;
        }
        return changed;
    }

    auto NanApplication::apply_effective_text_scale() -> bool {
        const float desired = text_scale_override_.has_value()
            ? *text_scale_override_
            : normalized_text_scale(os_text_scale_);
        if (applied_text_scale_.has_value() && *applied_text_scale_ == desired
            && applied_max_text_px_ == text_scale_max_px_)
        {
            return false;
        }
        const auto previous_applied = applied_text_scale_;
        const float previous_max_px = applied_max_text_px_;
        const float previous_effective = effective_text_scale_;
        applied_text_scale_ = desired;
        applied_max_text_px_ = text_scale_max_px_;
        effective_text_scale_ = desired;
        try {
            theme_manager_.set_text_scaling(desired, text_scale_max_px_);
        }
        catch (...) {
            // 若 ThemeManager 在 require_idle() 处拒绝提交（状态未变更），回滚本地缓存，
            // 避免下次同步误判为“已生效”而与 ThemeManager 永久失步。
            if (theme_manager_.text_scale() != desired
                || theme_manager_.max_text_px() != text_scale_max_px_)
            {
                applied_text_scale_ = previous_applied;
                applied_max_text_px_ = previous_max_px;
                effective_text_scale_ = previous_effective;
            }
            throw;
        }
        return true;
    }

    auto NanApplication::run(NanWindow& window) -> int {
        dispatcher_.require_ui_thread();
        window.open();
        while (!window.should_close()) {
            window.wait_if_idle();
            window.tick();
        }
        window.close();
        log::get("app.application").info("NanApplication: exited");
        return 0;
    }

    auto NanApplication::run_configured(WindowConfig config, Routes routes, WindowSetup setup)
        -> int {
        if (!setup) {
            throw std::invalid_argument("NanApplication::run_page: setup is empty");
        }
        ConfiguredWindow window {*this, std::move(config), std::move(routes), std::move(setup)};
        return run(window);
    }

} // namespace nandina::app
