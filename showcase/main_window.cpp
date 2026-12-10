//
// Created by cvrain on 2026/9/23.
//

#include "main_window.hpp"

#include "components/lab_shell.hpp"
#include "page_registry.hpp"

#include <nandina/foundation/nan_logger.hpp>

#include <utility>

namespace nandina::showcase
{
    MainWindow::MainWindow(
        app::NanApplication& application,
        const app::WindowConfig& config,
        std::string initial_page
    ):
        NanWindow(application, config),
        initial_page_(std::move(initial_page)) {}

    void MainWindow::on_setup() {
        NanWindow::on_setup();
        auto& router = use_router(build_v2_routes());

        set_shell([](const app::ShellContext& context) -> widget::View {
            const LabShell shell {context};
            return shell.build_shell();
        });

        const PageDescriptor* start_page = nullptr;
        if (!initial_page_.empty()) {
            const auto* requested = find_page_by_key(initial_page_);
            if (requested != nullptr) {
                start_page = requested;
            }
            else {
                nandina::log::get("showcase")
                    .warn("showcase: unknown initial page \"{}\"", initial_page_);
            }
        }
        if (start_page == nullptr) {
            start_page = find_page_by_id(PageId::overview);
        }
        if (start_page != nullptr) {
            (void)start_page->start_fn(router);
        }
    }
} // namespace nandina::showcase
