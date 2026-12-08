//
// Created by cvrain on 2026/9/23.
//

#include "main_window.hpp"

#include "components/sidebar.hpp"
#include "page_registry.hpp"

namespace nandina::showcase
{
    MainWindow::MainWindow(app::NanApplication& application, const app::WindowConfig& config):
        NanWindow(application, config) {}

    void MainWindow::on_setup() {
        NanWindow::on_setup();
        auto& router = use_router(build_legacy_showcase_routes());

        set_shell([](const app::ShellContext& context) -> widget::View {
            const Sidebar sidebar {context};
            return sidebar.build_shell();
        });

        if (const auto* home = find_page_by_id(PageId::legacy_home); home != nullptr) {
            (void)home->start_fn(router);
        }
    }
} // namespace nandina::showcase
