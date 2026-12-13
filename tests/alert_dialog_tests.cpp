#include "theme_test_support.hpp"
//
// AlertDialog tests: Dialog constrained to "the user must choose".
//

#include <nandina/reactive/graph.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/alert_dialog.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/dialog.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace nandina;

namespace
{
    struct DrawnText {
        std::string text;
        float clip_height = 0.0F;
    };

    class RecordingDevice final: public render::IRenderDevice {
    public:
        std::vector<DrawnText> texts;
        float clip_height = 0.0F;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect& rect) override {
            clip_height = rect.get_height();
        }
        void clear_clip() override {
            clip_height = 0.0F;
        }
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_rounded_rect_outline(
            const foundation::NanRect&,
            float,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view text,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            texts.push_back(DrawnText {.text = std::string(text), .clip_height = clip_height});
        }
    };

    [[nodiscard]] auto description_draws(const RecordingDevice& device, std::string_view title)
        -> std::vector<DrawnText> {
        std::vector<DrawnText> result;
        for (const auto& entry: device.texts) {
            if (entry.text == title || entry.text == "取消" || entry.text == "确定") {
                continue;
            }
            result.push_back(entry);
        }
        return result;
    }

    struct AlertHarness {
        reactive::Graph graph;
        theme_test::Manager themes;
        std::shared_ptr<scene::OverlayHost> host = scene::OverlayHost::create();
        std::shared_ptr<scene::NanControl> body =
            std::make_shared<scene::NanControl>(foundation::NanSize(640.0F, 400.0F));
        std::shared_ptr<widget::AlertDialog> alert;
        scene::NanSceneTree tree;
        foundation::NanSize viewport {640.0F, 400.0F};

        explicit AlertHarness(
            std::string title = "删除这个文件？",
            std::string description = "删除后无法恢复。"
        ):
            alert(widget::AlertDialog::create(std::move(title), std::move(description))) {
            tree.set_theme_manager(themes);
            body->add_child(alert);
            body->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
            host->set_content(body);
            tree.set_root(host);
        }

        void layout() {
            (void)tree.layout_root(viewport);
        }
        void open() {
            layout();
            alert->open();
            layout();
        }
        /// 浮层链路：overlay surface → DismissLayer → FocusScope → DialogPanel。
        [[nodiscard]] auto panel() const -> scene::NanControl* {
            auto* layer = host->layer_at(1);
            auto* root = layer != nullptr ? layer->layout_root() : nullptr;
            if (root == nullptr || root->child_count() == 0) {
                return nullptr;
            }
            auto* dismiss =
                root->get_child(0) != nullptr ? root->get_child(0)->as_control() : nullptr;
            auto* scope = dismiss != nullptr && dismiss->child_count() > 0
                ? dismiss->get_child(0)->as_control()
                : nullptr;
            return scope != nullptr && scope->child_count() > 0 ? scope->get_child(0)->as_control()
                                                                : nullptr;
        }
        void press_escape() {
            tree.dispatch_key(
                scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
            );
        }
        /// 按语义在浮层子树里找按钮：比写死节点层级耐改，也顺带验证按钮语义暴露正确。
        [[nodiscard]] static auto find_button(scene::NanControl* node, const std::string_view label)
            -> scene::NanControl* {
            if (node == nullptr) {
                return nullptr;
            }
            const auto props = node->semantics_properties();
            if (props.role == semantics::Role::button && props.label == label) {
                return node;
            }
            for (std::size_t i = 0; i < node->child_count(); ++i) {
                auto* child = node->get_child(i);
                if (auto* found =
                        find_button(child != nullptr ? child->as_control() : nullptr, label);
                    found != nullptr)
                {
                    return found;
                }
            }
            return nullptr;
        }

        void click(scene::NanControl& node) {
            // 按钮的 on_click 是 press + release 且当时 hovered（Pressable::emit_click），
            // 所以先 move 建立悬停，再一次完整的按下 / 抬起。
            const auto point = node.global_bounds().get_center();
            tree.dispatch_mouse_move(scene::MouseMoveEvent(point, foundation::NanPoint {}));
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent(
                    scene::MouseButtonEvent::Button::left,
                    scene::MouseButtonEvent::Action::press,
                    point
                )
            );
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent(
                    scene::MouseButtonEvent::Button::left,
                    scene::MouseButtonEvent::Action::release,
                    point
                )
            );
        }

        void click_outside() {
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent(
                    scene::MouseButtonEvent::Button::left,
                    scene::MouseButtonEvent::Action::press,
                    foundation::NanPoint(2.0F, 2.0F)
                )
            );
        }
        /// 把淡出动画推完，让 phase 真正走到 closed。
        ///
        /// 必须走 `tree.process()`（逐节点调用 on_process）而不是 `alert->on_process()`：
        /// 内部 Dialog 是独立节点，自己会收到 tick。AlertDialog **刻意不转发**
        /// on_process —— 转发了它就会一帧被推进两次，动画与计时都会跑飞。
        void settle() {
            // 淡出是动画：`process()` 只跑 on_process，**动画要单独 advance**
            // （真实窗口每帧两个都做，顺序也是先推进动画再处理节点）。
            // 浮层撤出还复用既有 deferred mutation，移除发生在下一轮 process 开头，
            // 所以多推几帧。
            for (int frame = 0; frame < 4; ++frame) {
                tree.advance_animations(0.5F);
                tree.process(0.5F);
            }
        }
    };
} // namespace

TEST_CASE("alert dialog requires a description and a confirm action", "[alert-dialog][boundary]") {
    // 这两条不是风格约束，是可用性约束（见 alert_dialog.hpp 的文件头）：
    // 没有描述时用户不知道自己在确认什么；没有确认动作时不可关闭的模态会把用户困住。
    REQUIRE_THROWS_AS(widget::AlertDialog::create("标题", ""), std::invalid_argument);

    auto alert = widget::AlertDialog::create("标题", "描述");
    REQUIRE_THROWS_AS(alert->set_description(""), std::invalid_argument);
    REQUIRE_THROWS_AS(alert->set_confirm_text(""), std::invalid_argument);

    // 取消按钮允许留空：表示"只留确认一条出路"。
    REQUIRE_NOTHROW(alert->set_cancel_text(""));
    REQUIRE(alert->cancel_text().empty());
    // 拒绝非法输入后原值保持不变（不是"先改坏再抛"）。
    REQUIRE(alert->description() == "描述");
    REQUIRE(alert->confirm_text() == "确定");
}

TEST_CASE("alert dialog exposes alertdialog semantics", "[alert-dialog][semantics]") {
    AlertHarness harness;
    harness.open();
    REQUIRE(harness.panel() != nullptr);
    const auto props = harness.panel()->semantics_properties();
    REQUIRE(props.role == semantics::Role::alert_dialog);
    REQUIRE(props.label == "删除这个文件？");
    REQUIRE(semantics::role_name(props.role) == "alertdialog");

    // 对照：普通 Dialog 仍是 dialog —— 这条确认 role 变体是被 AlertDialog 打开的，
    // 而不是把 Dialog 的语义整体改掉了。
    auto plain = widget::Dialog::create();
    plain->set_title("普通对话框");
    // 不注入服务：host 是树根，Dialog 沿祖先链就能找到它。
    harness.body->add_child(plain);
    harness.layout();
    plain->open();
    harness.layout();
    // 普通 Dialog 是第二个浮层。
    auto* layer = harness.host->layer_at(1);
    auto* root = layer->layout_root();
    REQUIRE(root->child_count() == 2);
    auto* dismiss = root->get_child(1)->as_control();
    auto* scope = dismiss->get_child(0)->as_control();
    auto* dialog_panel = scope->get_child(0)->as_control();
    REQUIRE(dialog_panel->semantics_properties().role == semantics::Role::dialog);
}

TEST_CASE(
    "alert dialog cannot be dismissed by escape or an outside click",
    "[alert-dialog][interaction]"
) {
    AlertHarness harness;
    harness.open();
    REQUIRE(harness.alert->is_open());
    REQUIRE_FALSE(widget::AlertDialog::dismissible());

    harness.press_escape();
    harness.settle();
    REQUIRE(harness.alert->is_open());

    harness.click_outside();
    harness.settle();
    REQUIRE(harness.alert->is_open());

    // 程序化关闭仍然可用（应用自己决定要走哪条路时必须能收掉它）。
    harness.alert->close();
    harness.settle();
    REQUIRE_FALSE(harness.alert->is_open());
}

TEST_CASE("a plain dialog in the same setup does dismiss", "[alert-dialog][interaction]") {
    // 对照实验：同样的浮层、同样的 Escape，普通 Dialog 必须关掉。
    // 没有这条，"不可关闭"可能只是因为按钮/事件根本没接通，而不是语义约束生效。
    auto dialog = widget::Dialog::create();
    dialog->set_title("可关闭");
    int plain_closes = 0;
    dialog->set_on_close([&plain_closes] { ++plain_closes; });
    reactive::Graph graph;
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    auto body = std::make_shared<scene::NanControl>(foundation::NanSize(640.0F, 400.0F));
    body->add_child(dialog);
    body->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
    host->set_content(body);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(host);
    (void)tree.layout_root(foundation::NanSize(640.0F, 400.0F));
    dialog->open();
    (void)tree.layout_root(foundation::NanSize(640.0F, 400.0F));
    REQUIRE(dialog->is_open());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    for (int frame = 0; frame < 4; ++frame) {
        tree.advance_animations(0.5F);
        tree.process(0.5F);
    }
    REQUIRE_FALSE(dialog->is_open());
    // on_close 只在淡出真正结束时触发 —— 这条同时守住"动画必须被推进"。
    REQUIRE(plain_closes == 1);
}

TEST_CASE("alert dialog actions fire their callbacks and close", "[alert-dialog][interaction]") {
    AlertHarness harness;
    harness.open();

    int confirms = 0;
    int cancels = 0;
    int closes = 0;
    harness.alert->set_on_confirm([&confirms] { ++confirms; });
    harness.alert->set_on_cancel([&cancels] { ++cancels; });
    harness.alert->set_on_close([&closes] { ++closes; });

    REQUIRE(harness.panel() != nullptr);
    REQUIRE(harness.alert->is_open());

    // 点确认：走的是真实的按钮命中路径，不是直接调用回调。
    auto* confirm = AlertHarness::find_button(harness.panel(), "确定");
    REQUIRE(confirm != nullptr);
    harness.click(*confirm);
    harness.settle();
    REQUIRE(confirms == 1);
    REQUIRE(cancels == 0);
    REQUIRE_FALSE(harness.alert->is_open());
    REQUIRE(closes == 1);

    // 再点一次取消（重新打开）：两条路各自只触发自己的回调。
    harness.alert->open();
    harness.layout();
    auto* cancel = AlertHarness::find_button(harness.panel(), "取消");
    REQUIRE(cancel != nullptr);
    harness.click(*cancel);
    harness.settle();
    REQUIRE(cancels == 1);
    REQUIRE(confirms == 1);
    REQUIRE(closes == 2);
}

TEST_CASE("alert dialog applies the confirm tone", "[alert-dialog][interaction]") {
    AlertHarness harness;
    harness.alert->set_confirm_tone(theme::ButtonTone::danger);
    REQUIRE(harness.alert->confirm_tone() == theme::ButtonTone::danger);
    harness.open();
    REQUIRE(harness.alert->is_open());
}

TEST_CASE(
    "alert dialog mounts a portal while open and releases it on exit",
    "[alert-dialog][overlay]"
) {
    AlertHarness harness;
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 0);

    harness.alert->open();
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 1);

    harness.alert->close();
    harness.settle();
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 0);

    // 重新打开仍然可用；离开场景树必须收掉浮层。
    harness.alert->open();
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 1);
    harness.body->remove_and_delete(*harness.alert);
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 0);
    REQUIRE_FALSE(harness.alert->is_open());
}

TEST_CASE("alert dialog reuses the Dialog recipe and honors overrides", "[alert-dialog][theme]") {
    const auto design = theme::default_design_system();
    const auto dialog = theme::resolve_dialog(design, theme::ColorAppearance::light);
    // 说明文本是审查后补上的字段：AlertDialog 的必需项必须有主题落点，
    // 否则它只能靠组件里写死颜色，主题作者想调也调不了。
    REQUIRE(dialog.description.color.alpha() > 0.0F);
    REQUIRE(dialog.description.font_size > 0.0F);

    AlertHarness harness;
    harness.layout();
    const auto initial = harness.alert->resolved_style();

    // AlertDialog 没有自己的配方，实例覆盖直接落在 DialogRecipeRule 上。
    harness.alert->set_override(
        theme::DialogRecipeRule {
            .title_color = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    const auto overridden = harness.alert->resolved_style();
    REQUIRE_FALSE(overridden.title.color == initial.title.color);
    REQUIRE(overridden.panel.radius == Catch::Approx(initial.panel.radius));

    // 跟随系统切换后覆盖保留。
    harness.alert->on_theme_changed(harness.themes);
    REQUIRE_FALSE(harness.alert->resolved_style().title.color == initial.title.color);
}

TEST_CASE("alert dialog updates its title and description", "[alert-dialog][boundary]") {
    AlertHarness harness;
    harness.alert->set_title("新的标题");
    harness.alert->set_description("新的说明");
    REQUIRE(harness.alert->title() == "新的标题");
    REQUIRE(harness.alert->description() == "新的说明");
    harness.open();
    REQUIRE(harness.panel() != nullptr);
    REQUIRE(harness.panel()->semantics_properties().label == "新的标题");
}

TEST_CASE("alert dialog is reachable through BuildContext", "[alert-dialog][traits]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};

    auto alert = ui.make<widget::AlertDialog>("退出登录？", "未保存的修改会丢失。").build();
    REQUIRE(alert != nullptr);
    REQUIRE(alert->title() == "退出登录？");
    REQUIRE(alert->description() == "未保存的修改会丢失。");
    alert->open();
    REQUIRE(alert->is_open());
    alert->close();
}

TEST_CASE(
    "closed alert dialog forwards motion toggles and context removal to its action buttons",
    "[alert-dialog][reduced-motion]"
) {
    AlertHarness harness;
    // Trigger visual + motion update while AlertDialog is still closed: AlertDialog::on_theme_changed
    // forwards reduced_motion = true onto its detached cancel/confirm buttons.
    harness.themes.set_motion_preference(theme::MotionPreference::reduced);
    harness.themes.set_preference(theme::ThemePreference::dark);

    // Clearing the ThemeManager while still closed must reset reduced-motion suppression on the
    // detached action buttons before the dialog ever opens in an unmanaged tree.
    harness.tree.clear_theme_manager();
    harness.open();
    auto* cancel = static_cast<widget::Button*>(AlertHarness::find_button(harness.panel(), "取消"));
    auto* confirm =
        static_cast<widget::Button*>(AlertHarness::find_button(harness.panel(), "确定"));
    REQUIRE(cancel != nullptr);
    REQUIRE(confirm != nullptr);
    const auto center = confirm->global_bounds().get_center();
    harness.tree.dispatch_mouse_move(scene::MouseMoveEvent {center, foundation::NanPoint::zero()});
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            center
        }
    );
    CHECK(confirm->ripple_active());
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            center
        }
    );
    harness.settle();
    REQUIRE_FALSE(harness.alert->is_open());

    // Moving a closed AlertDialog from a reduced-motion managed tree into an unmanaged tree also
    // clears reduced-motion suppression on its detached buttons.
    harness.tree.set_theme_manager(harness.themes);
    scene::NanSceneTree unmanaged_tree;
    auto other_host = scene::OverlayHost::create();
    auto other_body = std::make_shared<scene::NanControl>(foundation::NanSize(640.0F, 400.0F));
    (void)harness.body->remove_child(*harness.alert);
    other_body->add_child(harness.alert);
    other_host->set_content(other_body);
    unmanaged_tree.set_root(other_host);
    (void)unmanaged_tree.layout_root(harness.viewport);
    harness.alert->open();
    (void)unmanaged_tree.layout_root(harness.viewport);

    auto* layer = other_host->layer_at(1);
    REQUIRE(layer != nullptr);
    auto* moved_cancel =
        static_cast<widget::Button*>(AlertHarness::find_button(layer->layout_root(), "取消"));
    REQUIRE(moved_cancel != nullptr);
    const auto cancel_center = moved_cancel->global_bounds().get_center();
    unmanaged_tree.dispatch_mouse_move(
        scene::MouseMoveEvent {cancel_center, foundation::NanPoint::zero()}
    );
    unmanaged_tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            cancel_center
        }
    );
    CHECK(moved_cancel->ripple_active());
    harness.alert->close();
}

TEST_CASE(
    "alert dialog description measures and paints configured lines and overflow",
    "[alert-dialog][layout][overflow][regression]"
) {
    AlertHarness harness("Confirm", "one\ntwo\nthree\nfour\nfive");
    harness.alert->apply_default_text_pipeline(text::TextPipeline {});
    harness.open();

    const auto initial = harness.alert->resolved_style();
    CHECK(initial.description_max_lines == 4);
    CHECK(initial.description_overflow == theme::DialogDescriptionOverflow::clip);
    CHECK(harness.alert->description_max_lines() == 4);
    CHECK(harness.alert->description_overflow() == text::TextOverflow::clip);

    auto* panel = harness.panel();
    REQUIRE(panel != nullptr);
    REQUIRE(panel->child_count() == 3);
    const auto* header = panel->get_child(0)->as_control();
    const auto* footer = panel->get_child(2)->as_control();
    REQUIRE(header != nullptr);
    REQUIRE(footer != nullptr);
    const float line_height = initial.description.font_size * initial.description.line_height;
    const float chrome_height = initial.metrics.padding_y * 2.0F + header->height()
        + footer->height() + initial.metrics.gap * 2.0F;

    const auto check_description = [&](const int expected_lines, const std::string_view last_line) {
        harness.layout();
        const float expected_height =
            std::max(initial.metrics.min_height, chrome_height + expected_lines * line_height);
        CHECK(panel->height() == Catch::Approx(expected_height));
        RecordingDevice device;
        harness.tree.draw(device);
        const auto drawn = description_draws(device, "Confirm");
        REQUIRE(static_cast<int>(drawn.size()) == expected_lines);
        CHECK(drawn.back().text == last_line);
    };

    // 默认 4 行 clip。
    check_description(4, "four");

    // DialogRecipeRule 覆盖 2 行 clip。
    harness.alert->set_override({.description_max_lines = 2});
    check_description(2, "two");

    // 2 行 ellipsis。
    harness.alert->set_override({
        .description_max_lines = 2,
        .description_overflow = theme::DialogDescriptionOverflow::ellipsis,
    });
    check_description(2, "two...");

    // 0 表示不限行数。
    harness.alert->set_override({.description_max_lines = 0});
    check_description(5, "five");

    // 负值在主题解析时规范化为 0（不限行数），避免抖动。
    harness.alert->set_override({.description_max_lines = -3});
    CHECK(harness.alert->resolved_style().description_max_lines == 0);
    check_description(5, "five");

    // DesignSystem 配方级配置（含负值净化）同样生效。
    auto design = theme::default_design_system();
    design.components.dialog.base.description_max_lines = -7;
    CHECK(theme::resolve_dialog(design, theme::ColorAppearance::light).description_max_lines == 0);
    design.components.dialog.base.description_max_lines = 3;
    design.components.dialog.base.description_overflow = theme::DialogDescriptionOverflow::ellipsis;
    harness.alert->set_override({});
    harness.themes.apply(std::make_shared<const theme::DesignSystem>(design));
    check_description(3, "three...");

    // 实例级 setter 优先于配方，clear_* 恢复配方值。
    harness.alert->set_description_max_lines(-2);
    CHECK(harness.alert->description_max_lines() == 0);
    harness.alert->set_description_overflow(text::TextOverflow::clip);
    check_description(5, "five");

    harness.alert->clear_description_max_lines();
    harness.alert->clear_description_overflow();
    check_description(3, "three...");
}

TEST_CASE(
    "alert dialog ellipsis computes visible lines from remaining panel height",
    "[alert-dialog][layout][overflow][regression]"
) {
    AlertHarness harness("Confirm", "one\ntwo\nthree\nfour\nfive");
    harness.alert->apply_default_text_pipeline(text::TextPipeline {});
    harness.alert->set_override({
        .description_max_lines = 0,
        .description_overflow = theme::DialogDescriptionOverflow::ellipsis,
    });
    harness.open();

    auto* panel = harness.panel();
    REQUIRE(panel != nullptr);
    REQUIRE(panel->child_count() == 3);
    const auto* header = panel->get_child(0)->as_control();
    const auto* footer = panel->get_child(2)->as_control();
    REQUIRE(header != nullptr);
    REQUIRE(footer != nullptr);

    const auto style = harness.alert->resolved_style();
    const float line_height = style.description.font_size * style.description.line_height;
    const float used_height = style.metrics.padding_y * 2.0F + header->height() + footer->height()
        + style.metrics.gap * 2.0F;
    const float two_line_panel = used_height + 2.0F * line_height;

    // 恰好容纳两行：绘制两行且第二行带省略号，按钮仍在面板内。
    harness.viewport = foundation::NanSize(640.0F, two_line_panel);
    harness.layout();
    CHECK(panel->height() == Catch::Approx(two_line_panel));
    CHECK(footer->position().get_y() + footer->height() <= panel->height() + 0.5F);
    {
        RecordingDevice device;
        harness.tree.draw(device);
        const auto drawn = description_draws(device, "Confirm");
        REQUIRE(drawn.size() == 2);
        CHECK(drawn.back().text == "two...");
    }

    // 多出不足一行的高（+4px）不应拉高面板，仍绘制两行并省略。
    harness.viewport = foundation::NanSize(640.0F, two_line_panel + 4.0F);
    harness.layout();
    CHECK(panel->height() == Catch::Approx(two_line_panel));
    {
        RecordingDevice device;
        harness.tree.draw(device);
        const auto drawn = description_draws(device, "Confirm");
        REQUIRE(drawn.size() == 2);
        CHECK(drawn.back().text == "two...");
    }

    // 剩余高度不足一行（8px）：保留首行省略并按剩余高度裁剪，不溢出按钮区。
    harness.viewport = foundation::NanSize(640.0F, used_height + 8.0F);
    harness.layout();
    CHECK(panel->height() == Catch::Approx(used_height + 8.0F));
    {
        RecordingDevice device;
        harness.tree.draw(device);
        const auto drawn = description_draws(device, "Confirm");
        REQUIRE(drawn.size() == 1);
        CHECK(drawn.front().text == "one...");
        CHECK(drawn.front().clip_height == Catch::Approx(8.0F));
    }

    // 剩余高度为 0：不绘制描述文本，仅保留标题与按钮。
    harness.viewport = foundation::NanSize(640.0F, used_height);
    harness.layout();
    {
        RecordingDevice device;
        harness.tree.draw(device);
        const auto drawn = description_draws(device, "Confirm");
        CHECK(drawn.empty());
    }

    // Growing again must reflow the full text, including edits made while the slot was hidden.
    harness.alert->set_description("first\nsecond\nthird");
    harness.viewport = foundation::NanSize(640.0F, 400.0F);
    harness.layout();
    RecordingDevice device;
    harness.tree.draw(device);
    const auto drawn = description_draws(device, "Confirm");
    REQUIRE(drawn.size() == 3);
    CHECK(drawn.back().text == "third");
    CHECK(
        panel->get_child(1)->as_control()->semantics_properties().label
        == harness.alert->description()
    );
}

TEST_CASE(
    "alert dialog panel width and max width overrides validate input and respect recipe defaults",
    "[alert-dialog][layout][width][regression]"
) {
    AlertHarness harness("Confirm", "Check width behavior.");
    harness.open();
    auto* panel = harness.panel();
    REQUIRE(panel != nullptr);

    // 默认沿用 DialogRecipe 的 360px 面板宽度。
    CHECK_FALSE(harness.alert->has_panel_width_override());
    CHECK_FALSE(harness.alert->panel_max_width().has_value());
    CHECK(harness.alert->panel_width() == Catch::Approx(360.0F));
    CHECK(panel->width() == Catch::Approx(360.0F));

    // 实例级 panel_width 覆盖生效，并在窄视口下仍受视口边距裁剪。
    harness.alert->set_panel_width(480.0F);
    CHECK(harness.alert->has_panel_width_override());
    CHECK(harness.alert->panel_width() == Catch::Approx(480.0F));
    harness.layout();
    CHECK(panel->width() == Catch::Approx(480.0F));

    harness.viewport = foundation::NanSize(400.0F, 400.0F);
    harness.layout();
    CHECK(panel->width() == Catch::Approx(368.0F));

    harness.viewport = foundation::NanSize(640.0F, 400.0F);
    // panel_max_width 对更大宽度封顶。
    harness.alert->set_panel_max_width(420.0F);
    REQUIRE(harness.alert->panel_max_width().has_value());
    CHECK(*harness.alert->panel_max_width() == Catch::Approx(420.0F));
    CHECK(harness.alert->panel_width() == Catch::Approx(420.0F));
    harness.layout();
    CHECK(panel->width() == Catch::Approx(420.0F));

    // 清除 panel_width 后回到默认 360px；panel_max_width(420) 只收紧不放大。
    harness.alert->clear_panel_width();
    CHECK_FALSE(harness.alert->has_panel_width_override());
    CHECK(harness.alert->panel_width() == Catch::Approx(360.0F));
    harness.layout();
    CHECK(panel->width() == Catch::Approx(360.0F));

    // 主题切换时 panel_max_width 动态封顶且不放大更窄主题。
    harness.alert->set_panel_max_width(300.0F);
    CHECK(harness.alert->panel_width() == Catch::Approx(300.0F));

    auto narrow_design = theme::default_design_system();
    narrow_design.components.dialog.base.metrics.panel_width = theme::ThemeScalar::literal(260.0F);
    harness.themes.apply(std::make_shared<const theme::DesignSystem>(narrow_design));
    CHECK(harness.alert->panel_width() == Catch::Approx(260.0F));

    auto wide_design = theme::default_design_system();
    wide_design.components.dialog.base.metrics.panel_width = theme::ThemeScalar::literal(500.0F);
    harness.themes.apply(std::make_shared<const theme::DesignSystem>(wide_design));
    CHECK(harness.alert->panel_width() == Catch::Approx(300.0F));

    harness.alert->clear_panel_max_width();
    CHECK_FALSE(harness.alert->panel_max_width().has_value());
    CHECK(harness.alert->panel_width() == Catch::Approx(500.0F));

    // 非法值（<= 0 / NaN / +Inf / -Inf）必须拒绝且保持原值不变。
    const float qnan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    for (const float invalid: {0.0F, -10.0F, qnan, inf, -inf}) {
        REQUIRE_THROWS_AS(harness.alert->set_panel_width(invalid), std::invalid_argument);
        REQUIRE_THROWS_AS(harness.alert->set_panel_max_width(invalid), std::invalid_argument);
    }
    CHECK_FALSE(harness.alert->has_panel_width_override());
    CHECK_FALSE(harness.alert->panel_max_width().has_value());
    CHECK(harness.alert->panel_width() == Catch::Approx(500.0F));

    // 配方规则里的非法 metrics_panel_width 被净化，不会毒化布局。
    for (const float invalid: {0.0F, -20.0F, qnan, inf, -inf}) {
        harness.alert->set_override({
            .metrics_panel_width = theme::ThemeScalar::literal(invalid),
        });
        CHECK(harness.alert->resolved_style().metrics.panel_width == Catch::Approx(500.0F));
    }
    auto broken_design = theme::default_design_system();
    broken_design.components.dialog.base.metrics.panel_width = theme::ThemeScalar::literal(qnan);
    CHECK(
        theme::resolve_dialog(broken_design, theme::ColorAppearance::light).metrics.panel_width
        == Catch::Approx(360.0F)
    );
}

TEST_CASE(
    "alert dialog builder forwards panel width and description overflow options",
    "[alert-dialog][authoring][regression]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};

    auto alert = ui.make<widget::AlertDialog>("Delete?", "This cannot be undone.")
                     .panel_width(460.0F)
                     .panel_max_width(420.0F)
                     .description_max_lines(2)
                     .description_overflow(text::TextOverflow::ellipsis)
                     .build();
    REQUIRE(alert != nullptr);
    CHECK(alert->has_panel_width_override());
    REQUIRE(alert->panel_max_width().has_value());
    CHECK(*alert->panel_max_width() == Catch::Approx(420.0F));
    CHECK(alert->panel_width() == Catch::Approx(420.0F));
    CHECK(alert->description_max_lines() == 2);
    CHECK(alert->description_overflow() == text::TextOverflow::ellipsis);
    const auto style = alert->resolved_style();
    CHECK(style.metrics.panel_width == Catch::Approx(420.0F));
    CHECK(style.description_max_lines == 2);
    CHECK(style.description_overflow == theme::DialogDescriptionOverflow::ellipsis);
}

TEST_CASE(
    "alert dialog confirm and cancel callbacks remain safe when releasing owner",
    "[alert-dialog][interaction][regression]"
) {
    for (const bool test_confirm: {true, false}) {
        AlertHarness harness;
        harness.open();
        int fired = 0;
        auto handler = [&] {
            ++fired;
            auto owned = harness.alert;
            harness.alert.reset();
            harness.body->remove_and_delete(*owned);
        };
        if (test_confirm) {
            harness.alert->set_on_confirm(handler);
        }
        else {
            harness.alert->set_on_cancel(handler);
        }
        auto* button = AlertHarness::find_button(harness.panel(), test_confirm ? "确定" : "取消");
        REQUIRE(button != nullptr);
        harness.click(*button);
        CHECK(fired == 1);
        CHECK(harness.alert == nullptr);
        CHECK(harness.host->overlay_count() == 0);
    }
}

TEST_CASE(
    "alert dialog accepts only one action during fade out",
    "[alert-dialog][interaction][regression]"
) {
    AlertHarness harness;
    int actions = 0;
    harness.alert->set_on_confirm([&] { ++actions; });
    harness.alert->set_on_cancel([&] { ++actions; });
    harness.open();
    auto* confirm = AlertHarness::find_button(harness.panel(), "确定");
    auto* cancel = AlertHarness::find_button(harness.panel(), "取消");
    REQUIRE(confirm != nullptr);
    REQUIRE(cancel != nullptr);
    harness.click(*confirm);
    REQUIRE_FALSE(harness.alert->is_open());
    harness.click(*cancel);
    CHECK(actions == 1);
}

TEST_CASE(
    "alert dialog survives release in a confirm callback",
    "[alert-dialog][callback][regression]"
) {
    AlertHarness harness;
    harness.open();
    std::weak_ptr weak = harness.alert;
    harness.alert->set_on_confirm([&] {
        auto observer = weak;
        (void)harness.body->remove_child(*harness.alert);
        harness.alert.reset();
        CHECK_FALSE(observer.expired());
    });
    auto* confirm = AlertHarness::find_button(harness.panel(), "确定");
    REQUIRE(confirm != nullptr);
    harness.click(*confirm);
    CHECK(weak.expired());
    CHECK(harness.host->overlay_count() == 0);
}
