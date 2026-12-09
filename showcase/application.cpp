#include <nandina/app/nan_application.hpp>
#include <nandina/foundation/nan_logger.hpp>
#include <nandina/theme/builtin_themes.hpp>

#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "main_window.hpp"

int main(const int argc, char* argv[]) {
    bool use_v2 = false;
    if (const char* v2_env = std::getenv("NANDINA_SHOWCASE_V2");
        v2_env != nullptr && *v2_env != '\0' && std::string_view(v2_env) != "0")
    {
        use_v2 = true;
    }

    std::string initial_page;
    if (const char* page_env = std::getenv("NANDINA_SHOWCASE_PAGE");
        page_env != nullptr && *page_env != '\0')
    {
        initial_page = page_env;
    }

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg {argv[i]};
        if (arg == "--v2") {
            use_v2 = true;
        }
        else if (arg == "--page" && i + 1 < argc) {
            initial_page = argv[++i];
        }
        else if (arg.starts_with("--page=")) {
            initial_page = std::string(arg.substr(7));
        }
    }

    const auto window_info = nandina::app::WindowConfig {
        .title = use_v2 ? "NandinaUI 组件实验室 (Stage 2 Preview)" : "NandinaUI 组件展示",
        .width = 1200,
        .height = 800,
    };

    auto config = nandina::app::NanApplicationConfig::for_process("com.nandina.showcase");
    // The Meson target writes the package beside the executable; the locator resolves
    // `<exe-dir>/resources` and reads resource-location.json from there.
    config.resource_package = "resources.db";
    nandina::app::NanApplication application(std::move(config));
    // 内置主题族（butter/fluent/material）默认不注册；人工验收用环境变量选择，
    // 例如 butter 的卡片软阴影与按钮涟漪圆角裁剪需要在真实主题下目检。
    nandina::theme::register_default_theme_families(application.theme_manager());
    if (const char* requested = std::getenv("NANDINA_SHOWCASE_THEME");
        requested != nullptr && *requested != '\0')
    {
        const std::string_view family {requested};
        const auto light =
            nandina::theme::ThemeSchemeId::parse("nandina:" + std::string(family) + "/light");
        const auto dark =
            nandina::theme::ThemeSchemeId::parse("nandina:" + std::string(family) + "/dark");
        if (!light || !dark
            || !application.theme_manager().select(
                nandina::theme::AppearanceThemeSelection {
                    *light,
                    *dark,
                    nandina::theme::ThemePreference::system
                }
            ))
        {
            nandina::log::get("showcase")
                .warn(
                    "NANDINA_SHOWCASE_THEME: unknown theme family \"{}\" (known: butter, fluent, material)",
                    family
                );
        }
    }

    nandina::showcase::MainWindow main_window {
        application,
        window_info,
        use_v2,
        std::move(initial_page),
    };

    return application.run(main_window);
}
