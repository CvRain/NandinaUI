#include <nandina/app/nan_application.hpp>
#include <nandina/foundation/nan_logger.hpp>

#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "main_window.hpp"

int main(const int argc, char* argv[]) {
    std::string initial_page;
    if (const char* page_env = std::getenv("NANDINA_SHOWCASE_PAGE");
        page_env != nullptr && *page_env != '\0')
    {
        initial_page = page_env;
    }

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg {argv[i]};
        if (arg == "--page" && i + 1 < argc) {
            initial_page = argv[++i];
        }
        else if (arg.starts_with("--page=")) {
            initial_page = std::string(arg.substr(7));
        }
    }

    const auto window_info = nandina::app::WindowConfig {
        .title = "NandinaUI 组件实验室",
        .width = 1200,
        .height = 800,
    };

    auto config = nandina::app::NanApplicationConfig::for_process("com.nandina.showcase");
    // The Meson target writes the package beside the executable; the locator resolves
    // `<exe-dir>/resources` and reads resource-location.json from there.
    config.resource_package = "resources.db";
    nandina::app::NanApplication application(std::move(config));
    // NanApplication 默认已注册全部内置主题族（default / butter / fluent / material）；
    // 人工验收可直接通过环境变量选择，例如 NANDINA_SHOWCASE_THEME=butter。
    if (const char* requested = std::getenv("NANDINA_SHOWCASE_THEME");
        requested != nullptr && *requested != '\0')
    {
        const std::string_view family {requested};
        const std::string full_id = family.find(':') != std::string_view::npos
            ? std::string(family)
            : "nandina:" + std::string(family);
        if (const auto selected = application.theme_manager().select_family(full_id); !selected) {
            nandina::log::get("showcase")
                .warn(
                    "NANDINA_SHOWCASE_THEME: cannot select \"{}\" ({})",
                    family,
                    nandina::theme::describe(selected.error())
                );
        }
    }

    nandina::showcase::MainWindow main_window {
        application,
        window_info,
        std::move(initial_page),
    };

    return application.run(main_window);
}
