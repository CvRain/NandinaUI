# 更完整的窗口

```C++
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/widget/controls.hpp>

using namespace nandina;

namespace {
    class FirstPage final: public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext &context) -> widget::View override {
            const auto& ui = context.ui();
            return ui.center(ui.make<widget::Label>("Hello world!")).build();
        }
    };

    class MainWindow final : public app::NanWindow {
    public:
        using NanWindow::NanWindow;

    protected:
        void on_setup() override {
            app::Routes routes;
            routes.add<FirstPage>();

            auto& router = use_routes(std::move(routes));
            (void)router.start<FirstPage>();
        }
    };
}


int main() {
    app::NanApplication application;

    const app::WindowConfig windowConfig{
        .title = "04_layout_system",
        .width = 600,
        .height = 800
    };

    MainWindow main_window{application, windowConfig};

    application.run(main_window);
}


```