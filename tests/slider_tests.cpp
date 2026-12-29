#include "theme_test_support.hpp"
//
// Slider range, input, semantics, theme, and authoring tests.
//

#include <nandina/reactive/scope.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/scroll_view.hpp>
#include <nandina/widget/slider.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    /// 记录每个图元的包围盒 / 颜色 / 类型。Slider 曾把 radius_full(9999) 当作
    /// 拇指圆半径直接传给 draw_circle，画出一个覆盖整窗的圆盘；本设备让这种越界
    /// 以及「拇指环是否绘制」都可被断言。
    class BoundsRecordingDevice final: public render::IRenderDevice {
    public:
        struct Primitive {
            foundation::NanRect rect;
            foundation::NanColor color;
            bool outline = false; // 描边类图元：draw_rect_outline / draw_rounded_rect_outline
            bool circle = false; // draw_circle 填充
        };

        std::vector<Primitive> primitives;
        std::vector<foundation::NanRect> rects; // 兼容既有的边界断言

        void begin_frame() override {}
        void end_frame() override {}
        std::optional<foundation::NanRect> active_clip;
        std::optional<foundation::NanRect> text_clip;
        void set_clip(const foundation::NanRect& rect) override {
            active_clip = rect;
        }
        void clear_clip() override {
            active_clip.reset();
        }
        void draw_rect(const foundation::NanRect& r, const foundation::NanColor& c) override {
            record(r, c, false, false);
        }
        void draw_rect_outline(
            const foundation::NanRect& r,
            float,
            const foundation::NanColor& c
        ) override {
            record(r, c, true, false);
        }
        void draw_rounded_rect(
            const foundation::NanRect& r,
            float,
            const foundation::NanColor& c
        ) override {
            record(r, c, false, false);
        }
        void draw_rounded_rect_outline(
            const foundation::NanRect& r,
            float,
            float,
            const foundation::NanColor& c
        ) override {
            record(r, c, true, false);
        }
        void draw_line(
            const foundation::NanPoint& a,
            const foundation::NanPoint& b,
            float,
            const foundation::NanColor& c
        ) override {
            record(foundation::NanRect::from_points(a, b), c, false, false);
        }
        void draw_circle(
            const foundation::NanPoint& center,
            float radius,
            const foundation::NanColor& c
        ) override {
            record(
                foundation::NanRect::from_xywh(
                    center.get_x() - radius,
                    center.get_y() - radius,
                    radius * 2.0F,
                    radius * 2.0F
                ),
                c,
                false,
                true
            );
        }
        std::string drawn_text;
        void draw_text(
            std::string_view text,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            text_clip = active_clip;
            drawn_text += text;
        }

    private:
        void record(
            const foundation::NanRect& r,
            const foundation::NanColor& c,
            const bool outline,
            const bool circle
        ) {
            primitives.push_back(
                Primitive {.rect = r, .color = c, .outline = outline, .circle = circle}
            );
            rects.push_back(r);
        }
    };
} // namespace

TEST_CASE("slider normalizes values to its range and step", "[slider][value]") {
    widget::Slider slider("Zoom", 1.03F, 0.5F, 2.0F, 0.1F);
    REQUIRE(slider.value() == Catch::Approx(1.0F));

    slider.set_value(4.0F);
    REQUIRE(slider.value() == Catch::Approx(2.0F));
    slider.set_value(0.76F);
    REQUIRE(slider.value() == Catch::Approx(0.8F));
    REQUIRE_THROWS_AS(slider.set_range(2.0F, 1.0F), std::invalid_argument);
    REQUIRE_THROWS_AS(slider.set_step(0.0F), std::invalid_argument);
}

TEST_CASE("slider keyboard and semantic actions emit user changes", "[slider][semantics]") {
    auto slider = std::make_shared<widget::Slider>("Interface scale", 1.0F, 0.5F, 1.5F, 0.1F);
    int changes = 0;
    auto subscription = slider->value_changed().subscribe([&](const float) { ++changes; });
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(300.0F, 40.0F)) >= 1);
    tree.set_focus(slider.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(slider->value() == Catch::Approx(1.1F));

    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(slider->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::slider);
    REQUIRE(node->properties.value == "1.1");
    REQUIRE(semantics::supports(node->properties.actions, semantics::Action::set_value));
    REQUIRE(tree.perform_semantics_action(
        slider->semantics_id(),
        {.action = semantics::Action::set_value, .value = "1.34"}
    ));
    REQUIRE(slider->value() == Catch::Approx(1.3F));
    REQUIRE(tree.perform_semantics_action(
        slider->semantics_id(),
        {.action = semantics::Action::decrement}
    ));
    REQUIRE(slider->value() == Catch::Approx(1.2F));
    REQUIRE(changes == 3);
}

TEST_CASE("slider pointer dragging uses capture outside its bounds", "[slider][input]") {
    auto slider = std::make_shared<widget::Slider>("Volume", 0.0F, 0.0F, 100.0F, 1.0F);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 32.0F)) >= 1);

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint(10.0F, 16.0F), foundation::NanPoint::zero())
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(10.0F, 16.0F)
        )
    );
    REQUIRE(tree.pointer_capture() == slider.get());
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            foundation::NanPoint(260.0F, 16.0F),
            foundation::NanPoint(250.0F, 0.0F)
        )
    );
    REQUIRE(slider->value() == Catch::Approx(100.0F));
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            foundation::NanPoint(260.0F, 16.0F)
        )
    );
    REQUIRE(tree.pointer_capture() == nullptr);
}

TEST_CASE("BuildContext slider synchronizes a float signal", "[slider][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& scale = ui.signal<float>(1.0F);
    auto slider = ui.make<widget::Slider>(scale, "Scale", 0.5F, 2.0F, 0.1F).build();
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    REQUIRE(tree.perform_semantics_action(
        slider->semantics_id(),
        {.action = semantics::Action::increment}
    ));
    REQUIRE(scale.peek() == Catch::Approx(1.1F));
    scale.set(1.5F);
    REQUIRE(slider->value() == Catch::Approx(1.5F));
}

TEST_CASE("slider style resolves semantic theme colors", "[slider][theme]") {
    auto design = theme::default_design_system();
    design.light.primary = theme::nan_color(0.72F, 0.12F, 190.0F);
    const auto style = theme::resolve_slider(
        design,
        theme::ColorAppearance::light,
        theme::SliderVisualState::dragging
    );
    REQUIRE(style.active_track.box.fill.oklch().light == Catch::Approx(0.72F));
    REQUIRE(style.thumb.radius == Catch::Approx(11.0F));
}

TEST_CASE(
    "slider value label opt-in increases measured height and tracks value",
    "[slider][label]"
) {
    auto slider = std::make_shared<widget::Slider>("Zoom", 0.5F, 0.0F, 1.0F, 0.1F);
    REQUIRE_FALSE(slider->show_value_label());
    REQUIRE(slider->value_label_text() == "0.5");

    const auto base = slider->measure_layout(foundation::NanLayoutConstraints::loose());
    slider->set_show_value_label(true);
    REQUIRE(slider->show_value_label());
    const auto with_label = slider->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(with_label.get_height() > base.get_height());

    // 开启后不额外占高（重复调用幂等），值标签随 value 更新。
    const auto again = slider->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(again.get_height() == Catch::Approx(with_label.get_height()));
    slider->set_value(0.9F);
    REQUIRE(slider->value_label_text() == "0.9");
}

TEST_CASE("slider thumb paints inside the slider bounds", "[slider][paint][theme]") {
    // 回归：默认主题曾把圆角 token radius_full(9999) 当像素半径传给 draw_circle，
    // 画出一个 19998x19998 的不透明圆盘。圆盘在内容区最后绘制，会盖掉先绘制的
    // 外壳（playground 里 inputs / loading 两页外壳整块消失）。这里断言拇指
    // （填充圆 + 描边环）不会越出控件。
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.01F);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);

    BoundsRecordingDevice device;
    render::DrawContext context {device};
    tree.render(context);

    REQUIRE_FALSE(device.rects.empty());
    const auto bounds = slider->global_bounds().expanded(1.0F);
    for (const auto& rect: device.rects) {
        INFO(
            "primitive rect = (" << rect.get_left() << ", " << rect.get_top() << " "
                                 << rect.get_width() << "x" << rect.get_height() << ")"
        );
        REQUIRE(bounds.contains_rect(rect));
    }
}

TEST_CASE("slider normal thumb radius is a concrete pixel radius", "[slider][theme]") {
    // radius_full 是"胶囊"圆角 token（9999），不能当像素半径用；正常态应当与
    // dragging 11 / hovered 10 同一量级。像素半径住在专用的 thumb.radius 里，
    // 与圆角语义的 thumb.box.radius 分离。
    const auto design = theme::default_design_system();
    const auto style = theme::resolve_slider(
        design,
        theme::ColorAppearance::light,
        theme::SliderVisualState::normal
    );
    REQUIRE(style.thumb.radius == Catch::Approx(9.0F));
    REQUIRE(style.thumb.radius > 0.0F);
    REQUIRE(style.thumb.radius < 32.0F);
    // 圆角字段不再承载像素半径。
    REQUIRE(style.thumb.box.radius == Catch::Approx(0.0F));
}

TEST_CASE("slider thumb ring paints in the normal state", "[slider][paint][theme]") {
    // shadcn 风格拇指 = 背景填充圆 + primary 描边环。回归前只画了填充，
    // thumb.box.border 被配方设置却从未上屏。
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.01F);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);

    BoundsRecordingDevice device;
    render::DrawContext context {device};
    tree.render(context);

    const auto style = slider->resolved_style();
    REQUIRE(style.thumb.radius == Catch::Approx(9.0F));
    REQUIRE(style.thumb.box.border.alpha() > 0.0F);
    REQUIRE(style.thumb.box.border_width > 0.0F);

    // 正常态下唯一的描边图元就是拇指环（轨道只有填充，焦点环未开启）。
    const auto outline_count = std::count_if(
        device.primitives.begin(),
        device.primitives.end(),
        [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.outline; }
    );
    REQUIRE(outline_count == 1);
    const auto ring = std::find_if(
        device.primitives.begin(),
        device.primitives.end(),
        [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.outline; }
    );
    REQUIRE(ring->color.approx_equals(style.thumb.box.border));
    // 环是「半边长 == 半径」的正方形，因此尺寸正好是拇指直径。
    REQUIRE(ring->rect.get_width() == Catch::Approx(style.thumb.radius * 2.0F));
    REQUIRE(ring->rect.get_height() == Catch::Approx(style.thumb.radius * 2.0F));

    // 填充圆与环同心、同色为背景填充色。
    const auto fill = std::find_if(
        device.primitives.begin(),
        device.primitives.end(),
        [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.circle; }
    );
    REQUIRE(fill != device.primitives.end());
    REQUIRE(fill->color.approx_equals(style.thumb.box.fill));
    REQUIRE(fill->rect.get_center().get_x() == Catch::Approx(ring->rect.get_center().get_x()));
    REQUIRE(fill->rect.get_center().get_y() == Catch::Approx(ring->rect.get_center().get_y()));
}

TEST_CASE("slider thumb ring is skipped when the border width is zero", "[slider][paint][theme]") {
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.01F);
    slider->set_override(
        theme::SliderRecipeRule {
            .thumb_border_width = theme::ThemeScalar::literal(0.0F),
        }
    );
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);
    REQUIRE(slider->resolved_style().thumb.box.border_width == Catch::Approx(0.0F));

    BoundsRecordingDevice device;
    render::DrawContext context {device};
    tree.render(context);

    REQUIRE(
        std::none_of(
            device.primitives.begin(),
            device.primitives.end(),
            [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.outline; }
        )
    );
}

TEST_CASE("slider thumb ring is skipped when the border is transparent", "[slider][paint][theme]") {
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.01F);
    slider->set_override(
        theme::SliderRecipeRule {
            .thumb_border = theme::ThemeColor::transparent(theme::ColorToken::primary),
        }
    );
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);
    REQUIRE(slider->resolved_style().thumb.box.border.alpha() == Catch::Approx(0.0F));

    BoundsRecordingDevice device;
    render::DrawContext context {device};
    tree.render(context);

    REQUIRE(
        std::none_of(
            device.primitives.begin(),
            device.primitives.end(),
            [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.outline; }
        )
    );
}

TEST_CASE(
    "slider thumb_radius override patches the dedicated pixel radius",
    "[slider][theme][override]"
) {
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.05F);
    REQUIRE(slider->resolved_style().thumb.radius == Catch::Approx(9.0F));

    slider->set_override(
        theme::SliderRecipeRule {
            .thumb_radius = theme::ThemeScalar::literal(21.0F),
        }
    );
    const auto style = slider->resolved_style();
    REQUIRE(style.thumb.radius == Catch::Approx(21.0F));
    // 像素半径只写进专用字段，绝不落回圆角语义的 BoxStyle.radius。
    REQUIRE(style.thumb.box.radius == Catch::Approx(0.0F));

    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 64.0F)) >= 1);
    BoundsRecordingDevice device;
    render::DrawContext context {device};
    tree.render(context);
    const auto fill = std::find_if(
        device.primitives.begin(),
        device.primitives.end(),
        [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.circle; }
    );
    REQUIRE(fill != device.primitives.end());
    REQUIRE(fill->rect.get_width() == Catch::Approx(42.0F));
}

TEST_CASE(
    "slider thumb_radius tolerates a corner token without overpainting",
    "[slider][paint][theme]"
) {
    // 语义兜底：主题作者按圆角习惯把 thumb_radius 填成 radius_full(9999) 时，
    // 控件仍应把半径夹到半高/半宽，而不是画出覆盖整窗的圆盘。
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.01F);
    slider->set_override(
        theme::SliderRecipeRule {
            .thumb_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_full),
        }
    );
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);
    REQUIRE(slider->resolved_style().thumb.radius > 1000.0F);

    BoundsRecordingDevice device;
    render::DrawContext context {device};
    tree.render(context);
    REQUIRE_FALSE(device.rects.empty());
    const auto bounds = slider->global_bounds().expanded(1.0F);
    for (const auto& rect: device.rects) {
        REQUIRE(bounds.contains_rect(rect));
    }
    // 夹紧后拇指直径等于控件高度（32），而不是 2×9999。
    const auto fill = std::find_if(
        device.primitives.begin(),
        device.primitives.end(),
        [](const BoundsRecordingDevice::Primitive& primitive) { return primitive.circle; }
    );
    REQUIRE(fill != device.primitives.end());
    REQUIRE(fill->rect.get_height() == Catch::Approx(32.0F));
}

TEST_CASE(
    "slider keeps its focus ring while pointer-hovered or focused",
    "[slider][paint][focus]"
) {
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.01F);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 32.0F)) >= 1);
    tree.set_focus_hint_always_visible(true);
    tree.set_focus(slider.get());
    REQUIRE(tree.focused_node() == slider.get());

    const auto outline_count = [](const BoundsRecordingDevice& device) {
        int count = 0;
        for (const auto& primitive: device.primitives) {
            count += primitive.outline ? 1 : 0;
        }
        return count;
    };

    BoundsRecordingDevice focused_only;
    tree.draw(focused_only);
    // Thumb ring + focus ring.
    REQUIRE(outline_count(focused_only) == 2);

    scene::MouseEnterEvent enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)slider->on_input(enter);

    BoundsRecordingDevice hovered_focused;
    tree.draw(hovered_focused);
    // Hover may enlarge the thumb, but it must not drop the focus ring.
    REQUIRE(outline_count(hovered_focused) == 2);
}

TEST_CASE("slider shares one formatted value across paint and semantics", "[slider][format]") {
    auto slider = widget::Slider::create("Gain", 1.25F, 0.0F, 10.0F, 0.25F);
    slider->set_show_value_label(true);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    const auto id = slider->semantics_id();
    REQUIRE(tree.update_semantics());
    slider->set_value_suffix(" dB");
    int calls = 0;
    slider->set_value_formatter([&](float value) {
        ++calls;
        return std::format("{:.1f}", value);
    });
    REQUIRE(tree.update_semantics());
    REQUIRE(tree.semantics_tree().find(id)->properties.value == "1.2 dB");
    CHECK_FALSE(tree.perform_semantics_action(
        id,
        {.action = semantics::Action::set_value, .value = "2.5 dB"}
    ));
    REQUIRE(
        tree.perform_semantics_action(id, {.action = semantics::Action::set_value, .value = "2.5"})
    );
    CHECK(slider->value() == 2.5F);
    CHECK(slider->value_label_text() == "2.5 dB");
    REQUIRE(tree.layout_root(foundation::NanSize(240, 60)) >= 1);
    BoundsRecordingDevice device;
    tree.draw(device);
    CHECK(device.drawn_text == "2.5 dB");
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(id);
    REQUIRE(node);
    CHECK(node->properties.value == device.drawn_text);
    CHECK(node->properties.hint == "0 to 10");
    CHECK(calls == 2);
}

TEST_CASE("slider preserves default digits and refreshes normalized values", "[slider][format]") {
    widget::Slider slider("Scale", 1.234567F, 0, 4, 0.000001F);
    CHECK(slider.value_label_text() == "1.23457");
    slider.set_value_formatter([](float) { return "custom"; });
    CHECK(slider.value_label_text() == "custom");
    slider.set_value_formatter({});
    CHECK(slider.value_label_text() == "1.23457");
    slider.set_value_suffix("x");
    slider.set_step(0.5F);
    CHECK(slider.value_label_text() == "1x");
    slider.set_range(2, 4);
    CHECK(slider.value_label_text() == "2x");
    slider.set_value_suffix({});
    CHECK(slider.value_label_text() == "2");
}

TEST_CASE("slider formatter failures fall back per value", "[slider][format][fallback]") {
    auto slider = widget::Slider::create("Gain", 2, 0, 10, 1);
    slider->set_value_suffix(" dB");
    slider->set_show_value_label(true);
    slider->set_value_formatter([](float value) {
        if (value < 4) {
            throw std::runtime_error("unavailable");
        }
        return std::string("high");
    });
    CHECK(slider->value_label_text() == "2 dB");
    slider->set_value(3);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(240, 60)) >= 1);
    BoundsRecordingDevice device;
    tree.draw(device);
    CHECK(device.drawn_text == "3 dB");
    REQUIRE(tree.update_semantics());
    CHECK(tree.semantics_tree().find(slider->semantics_id())->properties.value == "3 dB");
    slider->set_value(4);
    CHECK(slider->value_label_text() == "high dB");
}

TEST_CASE("slider relayout follows visible label metrics", "[slider][format][layout]") {
    auto slider = widget::Slider::create("Volume", 8, 0, 100, 1);
    scene::NanSceneTree tree;
    tree.set_root(slider);
    const foundation::NanSize viewport(240, 60);
    REQUIRE(tree.layout_root(viewport) >= 1);
    slider->set_value_suffix("%");
    CHECK_FALSE(slider->layout_dirty());
    slider->set_show_value_label(true);
    REQUIRE(tree.layout_root(viewport) >= 1);
    slider->set_value(9);
    CHECK_FALSE(slider->layout_dirty());
    CHECK(tree.layout_root(viewport) == 0);
    slider->set_value(10);
    CHECK(slider->layout_dirty());
    REQUIRE(tree.layout_root(viewport) >= 1);
    const auto loose = foundation::NanLayoutConstraints::loose();
    const auto base = slider->measure_layout(loose);
    slider->set_value_formatter([](float) { return std::string(80, 'W'); });
    CHECK(slider->layout_dirty());
    CHECK(slider->measure_layout(loose).get_width() > base.get_width());
    slider->set_value_suffix({});
    REQUIRE(tree.layout_root(viewport) >= 1);
    slider->set_value_formatter([](float) { return ""; });
    CHECK(slider->layout_dirty());
    CHECK(slider->measure_layout(loose).get_height() < base.get_height());
}

TEST_CASE(
    "slider builder forwards label and wheel options within scope",
    "[slider][authoring][format]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    int calls = 0;
    auto slider = ui.make<widget::Slider>("Zoom")
                      .show_value_label(true)
                      .value_formatter([&](float) {
                          ++calls;
                          return "zoom";
                      })
                      .value_suffix("x")
                      .wheel_enabled(true)
                      .build();
    CHECK(slider->show_value_label());
    CHECK(slider->wheel_enabled());
    CHECK(slider->value_label_text() == "zoomx");
    const int before = calls;
    scope.clear();
    slider->set_value(0.5F);
    CHECK(calls == before);
    CHECK(slider->value_label_text() == "0.5x");
}

namespace
{
    auto wheel(widget::Slider& slider, float y, float x = 0) -> bool {
        scene::MouseWheelEvent event {foundation::NanPoint(8, 8), foundation::NanPoint(x, y)};
        const bool handled = slider.on_input(event);
        CHECK(event.is_accepted() == handled);
        return handled;
    }
} // namespace

TEST_CASE("slider wheel is opt in and bubbles at limits", "[slider][wheel]") {
    widget::Slider slider("Volume", 4, 0, 10, 2);
    std::vector<float> changes;
    std::vector<float> events;
    slider.set_on_change([&](float value) { changes.push_back(value); });
    auto subscription =
        slider.value_changed().subscribe([&](float value) { events.push_back(value); });
    CHECK_FALSE(slider.wheel_enabled());
    CHECK_FALSE(wheel(slider, 1));
    slider.set_wheel_enabled(true);
    slider.set_disabled(true);
    CHECK_FALSE(wheel(slider, -1));
    slider.set_disabled(false);
    CHECK_FALSE(wheel(slider, 0));
    REQUIRE(wheel(slider, 1));
    REQUIRE(wheel(slider, -0.25F, 1));
    REQUIRE(wheel(slider, -1));
    REQUIRE(wheel(slider, 0, -1));
    REQUIRE(wheel(slider, 5));
    CHECK_FALSE(wheel(slider, 1));
    CHECK_FALSE(wheel(slider, 0.5F));
    REQUIRE(wheel(slider, -5));
    CHECK_FALSE(wheel(slider, 0, -1));
    CHECK(changes == std::vector<float> {6, 8, 6, 4, 10, 0});
    CHECK(events == changes);
}

TEST_CASE(
    "slider accumulates precise wheel ticks and clears stale fractions",
    "[slider][wheel][precision]"
) {
    widget::Slider slider("Volume", 4, 0, 10, 2);
    slider.set_wheel_enabled(true);
    int changes = 0;
    slider.set_on_change([&](float) { ++changes; });
    CHECK(wheel(slider, 0.75F));
    CHECK(slider.value() == 4);
    CHECK(changes == 0);
    CHECK(wheel(slider, 0.5F));
    CHECK(slider.value() == 6);
    CHECK(wheel(slider, 0.75F));
    CHECK(slider.value() == 8);
    CHECK(wheel(slider, 0, -0.5F));
    CHECK(wheel(slider, 0, -0.5F));
    CHECK(slider.value() == 6);
    CHECK(changes == 3);
    CHECK(wheel(slider, -0.75F));
    CHECK(wheel(slider, 0.5F));
    CHECK(wheel(slider, 0.5F));
    CHECK(slider.value() == 8);
    CHECK(wheel(slider, 0.5F));
    slider.set_wheel_enabled(false);
    slider.set_wheel_enabled(true);
    CHECK(wheel(slider, 0.5F));
    slider.set_disabled(true);
    slider.set_disabled(false);
    CHECK(wheel(slider, 0.5F));
    CHECK(slider.value() == 8);
}

TEST_CASE("slider wheel hands scrolling back to its ScrollView", "[slider][wheel][scroll]") {
    auto slider = widget::Slider::create("Volume", 1, 0, 2, 1);
    auto scroll = widget::ScrollView::create();
    scroll->set_child(slider).set_wheel_step(4).set_scroll_behavior(scene::ScrollBehavior::stepped);
    scene::NanSceneTree tree;
    tree.set_root(scroll);
    REQUIRE(tree.layout_root(foundation::NanSize(240, 16)) >= 1);
    const scene::MouseWheelEvent down {foundation::NanPoint(8, 8), foundation::NanPoint(0, -1)};
    tree.dispatch_mouse_wheel(down);
    CHECK(scroll->scroll_offset().get_y() == 4);
    slider->set_wheel_enabled(true);
    const scene::MouseWheelEvent half_down {
        foundation::NanPoint(8, 8),
        foundation::NanPoint(0, -0.5F)
    };
    tree.dispatch_mouse_wheel(half_down);
    CHECK(slider->value() == 1);
    CHECK(scroll->scroll_offset().get_y() == 4);
    tree.dispatch_mouse_wheel(half_down);
    CHECK(slider->value() == 0);
    CHECK(scroll->scroll_offset().get_y() == 4);
    tree.dispatch_mouse_wheel(down);
    CHECK(scroll->scroll_offset().get_y() == 8);
    slider->set_value(1);
    slider->set_disabled(true);
    tree.dispatch_mouse_wheel(down);
    CHECK(scroll->scroll_offset().get_y() == 12);
    CHECK(slider->value() == 1);
}

TEST_CASE("slider wheel survives owner release during change", "[slider][wheel][lifetime]") {
    auto slider = widget::Slider::create("Volume", 1, 0, 10, 1);
    slider->set_wheel_enabled(true);
    std::weak_ptr<widget::Slider> weak = slider;
    float emitted = 0;
    auto subscription = slider->value_changed().subscribe([&](float value) { emitted = value; });
    slider->set_on_change([&](float) {
        slider->set_on_change({});
        slider->set_value(5);
        slider.reset();
        REQUIRE_FALSE(weak.expired());
    });
    CHECK(wheel(*slider, 1));
    CHECK(weak.expired());
    CHECK(emitted == 5);
}

TEST_CASE("slider keeps the latest text after formatter reentry", "[slider][format][reentry]") {
    auto slider = widget::Slider::create("Gain", 1, 0, 10, 1);
    slider->set_show_value_label(true);
    slider->set_wheel_enabled(true);
    slider->set_value_formatter([&](float value) {
        if (value == 2) {
            slider->set_value(7);
        }
        return std::format("v{}", value);
    });
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(wheel(*slider, 1));
    CHECK(slider->value() == 7);
    CHECK(slider->value_label_text() == "v7");
    REQUIRE(tree.layout_root(foundation::NanSize(240, 60)) >= 1);
    BoundsRecordingDevice device;
    tree.draw(device);
    CHECK(device.drawn_text == "v7");
    REQUIRE(tree.update_semantics());
    CHECK(tree.semantics_tree().find(slider->semantics_id())->properties.value == "v7");

    slider->set_value_formatter([&](float) {
        slider->set_value_formatter({});
        return "old";
    });
    CHECK(slider->value_label_text() == "7");
    slider->set_value_formatter([&](float) -> std::string {
        slider->set_value_formatter([](float) { return "new"; });
        throw std::runtime_error("superseded");
    });
    CHECK(slider->value_label_text() == "new");
}

TEST_CASE("slider callbacks retain mutable captures", "[slider][format][wheel][lifetime]") {
    widget::Slider slider("Gain", 1, 0, 10, 1);
    slider.set_wheel_enabled(true);
    slider.set_value_formatter([first = true](float value) mutable {
        if (first) {
            first = false;
            throw std::runtime_error("first call");
        }
        return std::format("v{}", value);
    });
    CHECK(slider.value_label_text() == "1");
    std::vector<int> calls;
    slider.set_on_change([&calls, count = 0](float) mutable { calls.push_back(++count); });
    REQUIRE(wheel(slider, 1));
    CHECK(slider.value_label_text() == "v2");
    REQUIRE(wheel(slider, 1));
    CHECK(slider.value_label_text() == "v3");
    CHECK(calls == std::vector<int> {1, 2});
}

TEST_CASE("slider wheel counts a clipped last step once", "[slider][wheel][step]") {
    widget::Slider slider("Scale", 1, 0, 1, 0.4F);
    slider.set_wheel_enabled(true);
    std::vector<float> changes;
    slider.set_on_change([&](float value) { changes.push_back(value); });
    REQUIRE(slider.value() == 1);
    REQUIRE(wheel(slider, -2));
    const float batched = slider.value();
    CHECK(changes == std::vector<float> {0.4F});
    slider.set_value(1);
    REQUIRE(wheel(slider, -1));
    CHECK(slider.value() == 0.8F);
    REQUIRE(wheel(slider, -1));
    CHECK(slider.value() == 0.4F);
    CHECK(slider.value() == batched);
    REQUIRE(wheel(slider, 2));
    CHECK(slider.value() == 1);
    CHECK_FALSE(wheel(slider, 1));
}

TEST_CASE("slider honors small representable steps", "[slider][wheel][step]") {
    constexpr float step = 0.000001F;
    widget::Slider slider("Scale", 0, 0, 1, step);
    slider.set_wheel_enabled(true);
    std::vector<float> changes;
    std::vector<float> events;
    slider.set_on_change([&](float value) { changes.push_back(value); });
    auto subscription =
        slider.value_changed().subscribe([&](float value) { events.push_back(value); });
    CHECK(wheel(slider, 1));
    CHECK(slider.value() == step);
    CHECK(wheel(slider, 10));
    CHECK(slider.value() == 11 * step);
    slider.set_value(0);
    slider.set_value(step);
    CHECK(slider.value() == step);
    CHECK(changes == std::vector<float> {step, 11 * step});
    CHECK(events == changes);
}

TEST_CASE("slider sums fractional wheel ticks in both directions", "[slider][wheel][precision]") {
    for (const int parts: {12, 60, 100, 120}) {
        CAPTURE(parts);
        widget::Slider slider("Scale", 0, 0, 2, 1);
        slider.set_wheel_enabled(true);
        const float delta = 1.0F / parts;
        for (int i = 1; i < parts; ++i) {
            REQUIRE(wheel(slider, delta));
        }
        CHECK(slider.value() == 0);
        REQUIRE(wheel(slider, delta));
        CHECK(slider.value() == 1);
        slider.set_value(1);
        for (int i = 1; i < parts; ++i) {
            REQUIRE(wheel(slider, -delta));
        }
        CHECK(slider.value() == 1);
        REQUIRE(wheel(slider, -delta));
        CHECK(slider.value() == 0);
    }
}

TEST_CASE("slider clamps large wheel moves before float conversion", "[slider][wheel][range]") {
    constexpr float maximum = 3e38F;
    widget::Slider slider("Scale", maximum, 0, maximum, 1e38F);
    slider.set_wheel_enabled(true);
    CHECK_FALSE(wheel(slider, 1));
    CHECK(slider.value() == maximum);
    slider.set_value(0);
    CHECK(wheel(slider, 4));
    CHECK(slider.value() == maximum);
    CHECK(wheel(slider, -4));
    CHECK(slider.value() == 0);

    widget::Slider wide("Scale", 0, -maximum, maximum, maximum);
    wide.set_wheel_enabled(true);
    CHECK(wheel(wide, 1));
    CHECK(wide.value() == maximum);
    CHECK(wheel(wide, -1));
    CHECK(wide.value() == 0);
}

TEST_CASE("slider clips long labels to its own bounds", "[slider][format][paint]") {
    auto slider = widget::Slider::create("Scale");
    slider->set_show_value_label(true);
    slider->set_value_formatter([](float) { return std::string(80, 'W'); });
    scene::NanSceneTree tree;
    tree.set_root(slider);
    REQUIRE(tree.layout_root(foundation::NanSize(54, 60)) >= 1);
    BoundsRecordingDevice device;
    tree.draw(device);
    REQUIRE_FALSE(device.drawn_text.empty());
    REQUIRE(device.text_clip.has_value());
    CHECK(device.text_clip->get_left() == slider->global_bounds().get_left());
    CHECK(device.text_clip->get_right() == slider->global_bounds().get_right());
    CHECK_FALSE(device.active_clip.has_value());
}

TEST_CASE("slider wheel ignores non-finite deltas without poisoning remainder", "[slider][wheel]") {
    widget::Slider slider("Volume", 5, 0, 10, 1);
    slider.set_wheel_enabled(true);
    int changes = 0;
    slider.set_on_change([&](float) { ++changes; });

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    auto send_wheel = [&](float dx, float dy) {
        scene::MouseWheelEvent event(foundation::NanPoint::zero(), foundation::NanPoint(dx, dy));
        return slider.on_input(event);
    };
    CHECK_FALSE(send_wheel(0.0F, nan));
    CHECK_FALSE(send_wheel(nan, 1.0F));
    CHECK_FALSE(send_wheel(0.0F, inf));
    CHECK_FALSE(send_wheel(0.0F, -inf));
    CHECK(slider.value() == 5);
    CHECK(changes == 0);

    // Subsequent valid wheel events still work normally.
    CHECK(wheel(slider, 1));
    CHECK(slider.value() == 6);
    CHECK(changes == 1);
}
