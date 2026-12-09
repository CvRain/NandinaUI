//
// Created by cvrain on 2026/9/23.
//

#ifndef NANDINAUI_MAIN_WINDOW_HPP
#define NANDINAUI_MAIN_WINDOW_HPP

#include <nandina/app/nan_window.hpp>

#include <string>

namespace nandina::showcase
{
    class MainWindow final: public app::NanWindow {
    public:
        explicit MainWindow(
            app::NanApplication& application,
            const app::WindowConfig& config,
            bool use_v2 = false,
            std::string initial_page = {}
        );

    protected:
        void on_setup() override;

    private:
        bool use_v2_ = false;
        std::string initial_page_;
    };
} // namespace nandina::showcase

#endif // NANDINAUI_MAIN_WINDOW_HPP
