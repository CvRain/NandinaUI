//
// Created by cvrain on 2026/9/23.
//

#include "main_window.hpp"

#include "components/lab_shell.hpp"
#include "components/sidebar.hpp"
#include "page_registry.hpp"

#include <nandina/foundation/nan_logger.hpp>

#include <utility>

namespace nandina::showcase
{
    MainWindow::MainWindow(
        app::NanApplication& application,
        const app::WindowConfig& config,
        const bool use_v2,
        std::string initial_page
    ):
        NanWindow(application, config),
        use_v2_(use_v2),
        initial_page_(std::move(initial_page)) {}

    void MainWindow::on_setup() {
        NanWindow::on_setup();
        auto& router = use_router(use_v2_ ? build_v2_routes() : build_legacy_showcase_routes());

        if (use_v2_) {
            set_shell([](const app::ShellContext& context) -> widget::View {
                const LabShell shell {context};
                return shell.build_shell();
            });
        }
        else {
            set_shell([](const app::ShellContext& context) -> widget::View {
                const Sidebar sidebar {context};
                return sidebar.build_shell();
            });
        }

        const PageDescriptor* start_page = nullptr;
        if (!initial_page_.empty()) {
            const auto* requested = find_page_by_key(initial_page_);
            if (requested != nullptr && requested->legacy != use_v2_) {
                start_page = requested;
            }
            else {
                nandina::log::get("showcase")
                    .warn(
                        "showcase: unknown or mismatched initial page \"{}\" (mode={})",
                        initial_page_,
                        use_v2_ ? "v2" : "legacy"
                    );
            }
        }
        if (start_page == nullptr) {
            start_page = find_page_by_id(use_v2_ ? PageId::overview : PageId::legacy_home);
        }
        if (start_page != nullptr) {
            (void)start_page->start_fn(router);
        }
    }
} // namespace nandina::showcase
