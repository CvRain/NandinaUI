//
// Theme / Divider / Avatar / Chip tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/avatar.hpp>
#include <nandina/widget/chip.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/layout.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int rects = 0;
        int rounded_rects = 0;
        std::string last_text;
        int text_calls = 0;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {
            ++rects;
        }
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++rounded_rects;
        }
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
            last_text = text;
            ++text_calls;
        }
    };
} // namespace

TEST_CASE("divider resolves color and thickness", "[divider][theme]") {
    auto design = theme::default_design_system();
    design.tokens.border.thin = 2.0F;

    const auto style = theme::resolve_divider(design, theme::ColorAppearance::light);
    REQUIRE(style.color.oklch().light == Catch::Approx(design.light.border.oklch().light));
    REQUIRE(style.thickness == Catch::Approx(2.0F));
}

TEST_CASE("divider measures and exposes separator semantics", "[divider][layout][semantics]") {
    auto divider = widget::Divider::create();
    scene::NanSceneTree tree;
    tree.set_root(divider);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(divider->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::separator);
}

TEST_CASE("avatar words take two complete initials", "[avatar][initials][authoring]") {
    auto avatar = widget::authoring::make<widget::Avatar>("ada lovelace")
                      .initials_mode(widget::AvatarInitials::words)
                      .build();
    CHECK(avatar->initials_mode() == widget::AvatarInitials::words);
    CHECK(avatar->initials() == "AL");
    avatar->set_name(" \tgrace\r\n  brewster murray ");
    CHECK(avatar->initials() == "GB");
    avatar->set_name("plato");
    CHECK(avatar->initials() == "P");
    avatar->set_name("南天\u3000竹子");
    CHECK(avatar->initials() == "南竹");
    avatar->set_name("e\u0301mile\u00a0👩🏽‍💻 dev");
    CHECK(avatar->initials() == "E\u0301👩🏽‍💻");
    avatar->set_name("élise 张");
    CHECK(avatar->initials() == "é张");
    avatar->set_name(" \t\n");
    CHECK(avatar->initials().empty());
    avatar->set_name("");
    CHECK(avatar->initials().empty());
}

TEST_CASE(
    "avatar mode repaints initials and keeps the full name",
    "[avatar][initials][paint][semantics]"
) {
    auto avatar = widget::Avatar::create("e\u0301mile zola");
    CHECK(avatar->initials_mode() == widget::AvatarInitials::first);
    CHECK(avatar->initials() == "E");
    scene::NanSceneTree tree;
    tree.set_root(avatar);
    const foundation::NanSize viewport(80, 80);
    REQUIRE(tree.layout_root(viewport) >= 1);
    RecordingDevice device;
    tree.draw(device);
    CHECK(device.last_text == "E");
    avatar->set_initials_mode(widget::AvatarInitials::words);
    CHECK(avatar->is_dirty(scene::DirtyFlags::paint));
    tree.draw(device);
    CHECK(device.last_text == "E\u0301Z");
    avatar->set_name("alan turing");
    REQUIRE(tree.layout_root(viewport) >= 1);
    tree.draw(device);
    CHECK(device.last_text == "AT");
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(avatar->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.label == "alan turing");
    avatar->set_initials_mode(widget::AvatarInitials::first);
    tree.draw(device);
    CHECK(device.last_text == "A");
}

TEST_CASE("avatar computes initials and exposes name semantics", "[avatar][semantics]") {
    auto avatar = widget::Avatar::create("nandina");
    REQUIRE(avatar->initials() == "N");
    REQUIRE(avatar->resolved_style().metrics.box_size == Catch::Approx(40.0F));

    scene::NanSceneTree tree;
    tree.set_root(avatar);
    REQUIRE(tree.layout_root(foundation::NanSize(100.0F, 100.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(avatar->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.label == "nandina");
}

TEST_CASE("chip resolves recipe and reports removable semantics", "[chip][theme][semantics]") {
    auto design = theme::default_design_system();
    const auto style = theme::resolve_chip(design, theme::ColorAppearance::light);
    REQUIRE(
        style.container.fill.oklch().light == Catch::Approx(design.light.secondary.oklch().light)
    );
    REQUIRE(style.metrics.height == Catch::Approx(28.0F));

    auto chip = widget::Chip::create("Tag", true);
    scene::NanSceneTree tree;
    tree.set_root(chip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(chip->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::button);
    REQUIRE(node->properties.label == "Tag");
}

TEST_CASE("chip remove button emits removed event", "[chip][interaction]") {
    auto chip = widget::Chip::create("Dismiss me", true);
    int removed = 0;
    auto subscription = chip->removed().subscribe([&] { ++removed; });
    scene::NanSceneTree tree;
    tree.set_root(chip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);

    // 点击右端移除标记区域（本地坐标，位于 width - padding_x 内侧）。
    const float x = chip->width() - 10.0F;
    const float y = chip->height() * 0.5F;
    scene::MouseButtonEvent press(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        foundation::NanPoint {x, y}
    );
    chip->on_input(press);
    REQUIRE(removed == 1);
}

TEST_CASE(
    "chip is focusable when removable and activates via keyboard",
    "[chip][focus][keyboard]"
) {
    auto chip = widget::Chip::create("Tag", true);
    auto plain = widget::Chip::create("Plain", false);
    REQUIRE(chip->is_focusable());
    REQUIRE_FALSE(plain->is_focusable());

    int removed = 0;
    auto subscription = chip->removed().subscribe([&] { ++removed; });

    // Enter / Space 激活移除；Backspace / Delete 删除移除。
    scene::KeyEvent enter(foundation::LogicalKey::enter, scene::KeyEvent::Action::press);
    REQUIRE(chip->on_input(enter));
    REQUIRE(removed == 1);

    scene::KeyEvent space(foundation::LogicalKey::space, scene::KeyEvent::Action::press);
    REQUIRE(chip->on_input(space));
    REQUIRE(removed == 2);

    scene::KeyEvent backspace(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press);
    REQUIRE(chip->on_input(backspace));
    REQUIRE(removed == 3);

    scene::KeyEvent del(foundation::LogicalKey::delete_key, scene::KeyEvent::Action::press);
    REQUIRE(chip->on_input(del));
    REQUIRE(removed == 4);

    // 不可移除 chip 忽略键盘。
    scene::KeyEvent press(foundation::LogicalKey::enter, scene::KeyEvent::Action::press);
    REQUIRE_FALSE(plain->on_input(press));
}

TEST_CASE("chip reports focused semantics for the focus ring", "[chip][focus][semantics]") {
    auto chip = widget::Chip::create("Tag", true);
    scene::NanSceneTree tree;
    tree.set_root(chip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    tree.set_focus(chip.get());
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(chip->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.state.focusable);
    REQUIRE(node->properties.state.focused);

    tree.set_focus(nullptr);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(chip->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE_FALSE(node->properties.state.focused);
}

TEST_CASE(
    "chip supports semantics activate, clears focus on set_removable(false), and survives owner "
    "release",
    "[chip][semantics][action]"
) {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 80.0F));
    auto chip = widget::Chip::create("Closable", true);
    root->add_child(chip);
    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 80.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(chip->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(semantics::supports(node->properties.actions, semantics::Action::focus));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::activate));

    // Focus via semantics, then set_removable(false) must clear scene focus and focused state.
    CHECK(tree.perform_semantics_action(chip->semantics_id(), {semantics::Action::focus}));
    CHECK(tree.focused_node() == chip.get());
    chip->set_removable(false);
    CHECK(tree.focused_node() == nullptr);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(chip->semantics_id());
    REQUIRE(node != nullptr);
    CHECK_FALSE(node->properties.state.focusable);
    CHECK_FALSE(node->properties.state.focused);
    CHECK(node->properties.actions == semantics::Action::none);
    CHECK_FALSE(tree.perform_semantics_action(chip->semantics_id(), {semantics::Action::activate}));

    // Re-enable removable and activate via semantics; callback detaches & releases chip safely.
    chip->set_removable(true);
    int callback_count = 0;
    int event_count = 0;
    auto sub = chip->removed().subscribe([&]() { ++event_count; });
    const auto chip_id = chip->semantics_id();
    chip->set_on_remove([&]() {
        ++callback_count;
        root->remove_child(*chip);
        chip.reset();
    });
    CHECK(tree.perform_semantics_action(chip_id, {semantics::Action::activate}));
    CHECK(callback_count == 1);
    CHECK(event_count == 1);
    CHECK(chip == nullptr);
}

TEST_CASE("avatar handles CJK initials without corrupting bytes", "[avatar]") {
    auto avatar = widget::Avatar::create("南天竹");
    REQUIRE(avatar->initials() == "南");

    auto ascii = widget::Avatar::create("nandina");
    REQUIRE(ascii->initials() == "N");
}

TEST_CASE("divider double patterns reserve 3x cross-axis extent", "[divider][layout]") {
    const auto measure = [](widget::Divider::Pattern pattern,
                            widget::Divider::Orientation orientation) {
        auto divider = widget::Divider::create();
        divider->set_override(
            theme::DividerRecipeRule {
                .thickness = theme::ThemeScalar::literal(2.0F),
            }
        );
        divider->set_pattern(pattern);
        divider->set_orientation(orientation);
        return divider->measure_layout(foundation::NanLayoutConstraints::loose());
    };

    const auto single =
        measure(widget::Divider::Pattern::solid, widget::Divider::Orientation::horizontal);
    REQUIRE(single.get_height() == Catch::Approx(2.0F));
    const auto double_line =
        measure(widget::Divider::Pattern::double_line, widget::Divider::Orientation::horizontal);
    REQUIRE(double_line.get_height() == Catch::Approx(6.0F));
    const auto double_dashed =
        measure(widget::Divider::Pattern::double_dashed, widget::Divider::Orientation::vertical);
    REQUIRE(double_dashed.get_width() == Catch::Approx(6.0F));

    // 已布局的场景树里切换 pattern 必须标脏 layout 并更新交叉轴尺寸。
    auto live = widget::Divider::create();
    live->set_override(theme::DividerRecipeRule {.thickness = theme::ThemeScalar::literal(2.0F)});
    auto host = std::make_shared<widget::Column>();
    host->add_child(live);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 100.0F)) >= 1);
    REQUIRE(live->height() == Catch::Approx(2.0F));

    live->set_pattern(widget::Divider::Pattern::double_line);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 100.0F)) >= 1);
    REQUIRE(live->height() == Catch::Approx(6.0F));
}

TEST_CASE("divider dashed and double patterns draw multiple segments", "[divider][paint]") {
    auto dashed = widget::Divider::create();
    dashed->set_pattern(widget::Divider::Pattern::dashed);
    scene::NanSceneTree tree;
    tree.set_root(dashed);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.rects > 1); // 多个虚线小段

    auto doubled = widget::Divider::create();
    doubled->set_pattern(widget::Divider::Pattern::double_line);
    scene::NanSceneTree tree2;
    tree2.set_root(doubled);
    REQUIRE(tree2.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    RecordingDevice dev2;
    tree2.draw(dev2);
    REQUIRE(dev2.rects == 2); // 双实线
}

TEST_CASE("divider and avatar paint expected primitives", "[divider][avatar][paint]") {
    auto divider = widget::Divider::create();
    scene::NanSceneTree tree;
    tree.set_root(divider);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.rects == 1); // 分隔线

    auto avatar = widget::Avatar::create("A");
    scene::NanSceneTree tree2;
    tree2.set_root(avatar);
    REQUIRE(tree2.layout_root(foundation::NanSize(48.0F, 48.0F)) >= 1);
    RecordingDevice dev2;
    tree2.draw(dev2);
    REQUIRE(dev2.rounded_rects == 1); // 圆形容器
    REQUIRE(dev2.text_calls == 1);
}

TEST_CASE("chip disabled state blocks focus and removal", "[chip][disabled][semantics]") {
    auto chip = widget::Chip::create("Tag", true);
    scene::NanSceneTree tree;
    tree.set_root(chip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    tree.set_focus(chip.get());
    REQUIRE(tree.focused_node() == chip.get());

    int removed = 0;
    auto subscription = chip->removed().subscribe([&removed] { ++removed; });
    chip->set_disabled(true);
    REQUIRE(chip->disabled());
    REQUIRE(tree.focused_node() == nullptr);
    REQUIRE_FALSE(chip->is_focusable());
    scene::KeyEvent disabled_enter(foundation::LogicalKey::enter, scene::KeyEvent::Action::press);
    REQUIRE_FALSE(chip->on_input(disabled_enter));
    scene::MouseButtonEvent disabled_click(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        foundation::NanPoint(chip->width() - 10.0F, chip->height() * 0.5F)
    );
    REQUIRE_FALSE(chip->on_input(disabled_click));
    REQUIRE(removed == 0);

    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(chip->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.state.disabled);
    REQUIRE_FALSE(node->properties.state.focusable);
    REQUIRE(node->properties.actions == semantics::Action::none);
    REQUIRE_FALSE(
        tree.perform_semantics_action(chip->semantics_id(), {.action = semantics::Action::activate})
    );
    REQUIRE(removed == 0);

    chip->set_disabled(false);
    REQUIRE(chip->is_focusable());
    scene::KeyEvent enabled_enter(foundation::LogicalKey::enter, scene::KeyEvent::Action::press);
    REQUIRE(chip->on_input(enabled_enter));
    REQUIRE(removed == 1);
}

TEST_CASE("chip exposes hover and pressed visual states only when interactive", "[chip][state]") {
    auto chip = widget::Chip::create("Tag", true);
    auto plain = widget::Chip::create("Plain", false);
    scene::NanSceneTree tree;
    tree.set_root(chip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);

    REQUIRE_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::hovered));
    scene::MouseEnterEvent enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)chip->on_input(enter);
    REQUIRE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::hovered));

    const auto press_point = foundation::NanPoint(4.0F, 4.0F);
    scene::MouseButtonEvent press(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        press_point
    );
    REQUIRE(chip->on_input(press));
    REQUIRE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    scene::MouseButtonEvent release(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::release,
        press_point
    );
    (void)chip->on_input(release);
    REQUIRE_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));

    scene::MouseLeaveEvent leave {foundation::NanPoint(4.0F, 4.0F)};
    (void)chip->on_input(leave);
    REQUIRE_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::hovered));
    const auto plain_state = plain->visual_state();
    REQUIRE(plain_state == theme::ChipVisualState::normal);
    scene::MouseEnterEvent plain_enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)plain->on_input(plain_enter);
    REQUIRE(plain->visual_state() == theme::ChipVisualState::normal);

    chip->set_disabled(true);
    REQUIRE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::disabled));
    REQUIRE_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::hovered));
}

TEST_CASE("chip recipe resolves hovered and pressed surfaces", "[chip][theme][state]") {
    const auto design = theme::default_design_system();
    const auto normal = theme::resolve_chip(design, theme::ColorAppearance::light);
    const auto hovered =
        theme::resolve_chip(design, theme::ColorAppearance::light, theme::ChipVisualState::hovered);
    const auto pressed =
        theme::resolve_chip(design, theme::ColorAppearance::light, theme::ChipVisualState::pressed);
    const auto disabled = theme::resolve_chip(
        design,
        theme::ColorAppearance::light,
        theme::ChipVisualState::disabled
    );

    REQUIRE(hovered.container.fill == design.light.accent);
    REQUIRE(hovered.container.border == design.light.ring);
    REQUIRE(hovered.container.border_width > 0.0F);
    REQUIRE(hovered.label.color == design.light.accent_foreground);
    REQUIRE(pressed.container.fill != normal.container.fill);
    REQUIRE(pressed.container.fill != hovered.container.fill);
    REQUIRE(disabled.container.fill.alpha() < normal.container.fill.alpha());
    for (const auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
        const auto hov = theme::resolve_chip(design, appearance, theme::ChipVisualState::hovered);
        const auto prs = theme::resolve_chip(design, appearance, theme::ChipVisualState::pressed);
        CHECK(
            foundation::nan_contrast_ratio(hov.container.fill, hov.label.color)
            >= foundation::nan_contrast_aa_text
        );
        CHECK(
            foundation::nan_contrast_ratio(prs.container.fill, prs.label.color)
            >= foundation::nan_contrast_aa_text
        );
    }
}

TEST_CASE(
    "chip clears pressed/hovered on outside move, focus leave, exit tree, and stack remove",
    "[chip][state][regression]"
) {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 80.0F));
    auto chip = widget::Chip::create("Tag", true);
    root->add_child(chip);
    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 80.0F)) >= 1);

    // Press inside body without prior hover, then move outside: pressed must clear.
    scene::MouseButtonEvent press_inside(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        foundation::NanPoint(4.0F, 4.0F)
    );
    REQUIRE(chip->on_input(press_inside));
    CHECK(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    CHECK(tree.pointer_capture() == chip.get());

    scene::MouseMoveEvent move_outside(
        foundation::NanPoint(250.0F, 120.0F),
        foundation::NanPoint(246.0F, 116.0F)
    );
    (void)chip->on_input(move_outside);
    CHECK_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    CHECK_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::hovered));
    CHECK(tree.pointer_capture() == nullptr);

    // Press inside body, then lose focus: pressed and capture must clear.
    tree.set_focus(chip.get());
    REQUIRE(chip->on_input(press_inside));
    CHECK(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    tree.set_focus(nullptr);
    CHECK_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    CHECK(tree.pointer_capture() == nullptr);

    // Press inside body, then release outside via captured dispatch: pressed clears.
    REQUIRE(chip->on_input(press_inside));
    CHECK(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            foundation::NanPoint(195.0F, 75.0F)
        )
    );
    CHECK_FALSE(theme::has_chip_state(chip->visual_state(), theme::ChipVisualState::pressed));
    CHECK(tree.pointer_capture() == nullptr);

    // Exiting tree clears hover/pressed/focus and pointer capture.
    REQUIRE(chip->on_input(press_inside));
    (void)root->remove_child(*chip);
    CHECK(chip->visual_state() == theme::ChipVisualState::normal);
    CHECK(tree.pointer_capture() == nullptr);

    // Stack-allocated Chip clicking remove rect must not stick in pressed state.
    widget::Chip stack_chip("Stack", true);
    int stack_removed = 0;
    stack_chip.set_on_remove([&] { ++stack_removed; });
    const auto measured = stack_chip.measure_layout(foundation::NanLayoutConstraints::loose());
    stack_chip.layout_to(
        foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
    );
    scene::MouseButtonEvent remove_press(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        foundation::NanPoint(measured.get_width() - 10.0F, measured.get_height() * 0.5F)
    );
    REQUIRE(stack_chip.on_input(remove_press));
    CHECK(stack_removed == 1);
    CHECK_FALSE(theme::has_chip_state(stack_chip.visual_state(), theme::ChipVisualState::pressed));
}

TEST_CASE("chip authoring helpers forward removable/remove/disabled", "[chip][authoring]") {
    auto chip = widget::authoring::make<widget::Chip>("Tag", true)
                    .removable(true)
                    .disabled(false)
                    .on_remove([] {})
                    .build();
    REQUIRE(chip->removable());
    REQUIRE_FALSE(chip->disabled());
    chip->set_removable(false);
    REQUIRE_FALSE(chip->removable());
    REQUIRE_FALSE(chip->is_focusable());
}
