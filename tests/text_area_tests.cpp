#include "theme_test_support.hpp"
//
// TextArea multi-line input, wrapping, scrolling, theme, and authoring tests.
//

#include <nandina/reactive/scope.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/clipboard.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/text_area.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace nandina;

namespace
{
    /// 记录文本绘制位置、插入符线段与矩形，用于断言多行落位与滚动偏移。
    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct TextCall {
            std::string text;
            foundation::NanPoint position;
        };

        std::vector<TextCall> texts;
        std::vector<foundation::NanPoint> line_starts;
        std::vector<foundation::NanPoint> line_ends;
        std::vector<foundation::NanRect> rects;
        int line_count = 0;
        int outline_count = 0;
        int rounded_count = 0;

        std::vector<foundation::NanRect> clip_rects;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect& rect) override {
            clip_rects.push_back(rect);
        }
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect& rect, const foundation::NanColor&) override {
            rects.push_back(rect);
        }
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++outline_count;
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++rounded_count;
        }
        void draw_rounded_rect_outline(
            const foundation::NanRect&,
            float,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_line(
            const foundation::NanPoint& start,
            const foundation::NanPoint& end,
            float,
            const foundation::NanColor&
        ) override {
            ++line_count;
            line_starts.push_back(start);
            line_ends.push_back(end);
        }
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view text,
            const foundation::NanPoint& position,
            float,
            const foundation::NanColor&
        ) override {
            texts.push_back({.text = std::string(text), .position = position});
        }
    };

} // namespace

TEST_CASE("text area default measure follows the visible row count", "[text-area][measure]") {
    widget::TextArea area;
    REQUIRE(area.value().empty());
    REQUIRE(area.rows() == 3);
    REQUIRE_FALSE(area.read_only());
    REQUIRE_FALSE(area.disabled());

    const auto style = area.resolved_style();
    const auto three_rows = area.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(
        three_rows.get_height()
        == Catch::Approx(style.metrics.line_height * 3.0F + style.metrics.padding_y * 2.0F)
    );
    // 空内容下宽度只剩水平内边距（与 TextField 一样由约束收紧）。
    REQUIRE(three_rows.get_width() == Catch::Approx(style.metrics.padding_x * 2.0F));

    area.set_rows(5);
    REQUIRE(area.rows() == 5);
    const auto five_rows = area.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(
        five_rows.get_height()
        == Catch::Approx(style.metrics.line_height * 5.0F + style.metrics.padding_y * 2.0F)
    );
}

TEST_CASE("focused empty text area draws caret over its placeholder", "[text-area][caret]") {
    auto area = widget::TextArea::create();
    area->set_placeholder("Notes");
    scene::NanSceneTree tree;
    tree.set_root(area);
    tree.set_focus(area.get());

    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(area->value().empty());
    REQUIRE(dev.line_count == 1);
    bool placeholder_drawn = false;
    for (const auto& call: dev.texts) {
        placeholder_drawn = placeholder_drawn || call.text == "Notes";
    }
    REQUIRE(placeholder_drawn);

    area->set_caret_shape(widget::CaretShape::block);
    RecordingDevice block_dev;
    tree.draw(block_dev);
    REQUIRE(block_dev.rects.size() == 1);
    REQUIRE(block_dev.rects.front().get_width() > 0.0F);
}

TEST_CASE(
    "text area underlines only the preedit on each wrapped line",
    "[text-area][composition]"
) {
    const std::string glyph = "中";
    std::string value;
    for (int i = 0; i < 40; ++i) {
        value += glyph;
    }
    auto area = widget::TextArea::create(value);
    area->set_caret_shape(widget::CaretShape::block);
    scene::NanSceneTree tree;
    tree.set_root(area);
    tree.set_focus(area.get());
    const foundation::NanSize size(95.0F, 120.0F);
    (void)tree.layout_root(size);
    auto& edit = area->editable_text();
    const auto& lines = edit.text_node().layout_result().lines;
    REQUIRE(lines.size() >= 3);
    const auto first_end = lines[0].text_length;
    REQUIRE(first_end > glyph.size());
    edit.set_caret(glyph.size());

    // End exactly at a soft wrap, or one glyph into the third line.
    const auto rows = GENERATE(1U, 3U);
    const auto end = rows == 1 ? first_end : lines[2].text_offset + glyph.size();
    edit.set_composition({.text = value.substr(glyph.size(), end - glyph.size())});
    (void)tree.layout_root(size);
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.line_starts.size() == rows);
    const auto& wrapped = edit.text_node().layout_result().lines;
    const auto padding = area->resolved_style().metrics.padding_x;
    CHECK(dev.line_starts.front().get_x() > padding);
    CHECK(dev.line_ends.front().get_x() == Catch::Approx(padding + wrapped[0].size.get_width()));
    for (std::size_t row = 1; row < rows; ++row) {
        CHECK(dev.line_starts[row].get_x() == Catch::Approx(padding));
        CHECK(dev.line_starts[row].get_y() > dev.line_starts[row - 1].get_y());
        CHECK(dev.line_ends[row].get_x() > padding);
    }
    if (rows == 3) {
        CHECK(dev.line_ends[1].get_x() == Catch::Approx(padding + wrapped[1].size.get_width()));
        CHECK(dev.line_ends[2].get_x() < padding + wrapped[2].size.get_width());
    }
    edit.clear_composition();
    RecordingDevice cleared;
    tree.draw(cleared);
    CHECK(cleared.line_starts.empty());
    CHECK(area->value() == value);
}

TEST_CASE("text area forwards caret style configuration", "[text-area][caret]") {
    auto area = widget::TextArea::create();
    area->set_caret_shape(widget::CaretShape::outline);
    area->set_caret_blink(true);
    area->set_caret_blink_interval(0.25F);
    REQUIRE(area->caret_shape() == widget::CaretShape::outline);
    REQUIRE(area->caret_blink());
    REQUIRE(area->caret_blink_interval() == Catch::Approx(0.25F));
    REQUIRE(area->editable_text().caret_style().shape == widget::CaretShape::outline);
}

TEST_CASE(
    "text area blink marks shell paint dirty and freezes under reduced motion",
    "[text-area][caret][blink][motion]"
) {
    theme_test::Manager manager;
    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);

    auto area = widget::TextArea::create("line1\nline2");
    area->set_caret_blink(true);
    area->set_caret_blink_interval(0.5F);
    tree.set_root(area);
    tree.set_focus(area.get());

    const auto draw_lines = [&tree] {
        RecordingDevice dev;
        tree.draw(dev);
        return dev.line_count;
    };
    REQUIRE(draw_lines() == 1);
    area->clear_dirty(scene::DirtyFlags::paint);

    tree.process(0.51F);
    CHECK(area->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 0);
    area->clear_dirty(scene::DirtyFlags::paint);

    manager.set_motion_preference(theme::MotionPreference::reduced);
    CHECK(area->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 1);
    area->clear_dirty(scene::DirtyFlags::paint);

    tree.process(0.6F);
    CHECK_FALSE(area->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 1);
}

TEST_CASE(
    "text area content clip leaves room for wide caret at wrapped line end",
    "[text-area][caret][clip]"
) {
    std::string text;
    for (int i = 0; i < 40; ++i) {
        text += "中"; // 无空格长串：换行会把首行填到接近内容宽度
    }
    auto area = widget::TextArea::create(text);
    area->set_caret_shape(widget::CaretShape::block);

    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(95.0F, 120.0F)) >= 1);

    const auto& lines = area->editable_text().text_node().layout_result().lines;
    REQUIRE(lines.size() >= 2);
    const auto first_line_length = lines.front().text_length;
    const auto line_count = lines.size();
    area->editable_text().set_caret(first_line_length, text::TextAffinity::upstream);
    tree.set_focus(area.get());

    RecordingDevice dev;
    tree.draw(dev);

    const auto style = area->resolved_style();
    const auto geometry = area->editable_text().caret_geometry();
    const float content_width = area->width() - style.metrics.padding_x * 2.0F;
    const float caret_right = style.metrics.padding_x + geometry.x + geometry.width;
    REQUIRE_FALSE(dev.clip_rects.empty());
    const auto& clip = dev.clip_rects.back();
    INFO(
        "area_w=" << area->width() << " content_width=" << content_width
                  << " caret_x=" << geometry.x << " caret_w=" << geometry.width
                  << " caret_right=" << caret_right << " first_line_len=" << first_line_length
                  << " lines=" << line_count << " value_bytes=" << area->value().size()
                  << " caret=" << area->editable_text().caret() << " clip=" << clip.get_left()
                  << "," << clip.get_right()
    );
    // 前提：行尾宽光标确实越过内容右缘（否则用例无意义）。
    REQUIRE(geometry.x + geometry.width > content_width);
    CHECK(clip.get_right() >= caret_right - 0.01F);
}

TEST_CASE("text area typing inserts and notifies change and value_changed", "[text-area][input]") {
    auto area = widget::TextArea::create();
    std::vector<std::string> changes;
    area->set_on_change([&](std::string_view value) { changes.emplace_back(value); });
    int events = 0;
    auto subscription = area->value_changed().subscribe([&](std::string_view) { ++events; });

    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 120.0F)) >= 1);
    tree.set_focus(area.get());

    tree.dispatch_text_input(scene::TextInputEvent("hello"));
    REQUIRE(area->value() == "hello");
    REQUIRE(area->editable_text().caret() == 5);
    REQUIRE(changes == std::vector<std::string> {"hello"});
    REQUIRE(events == 1);

    // 程序化 set_value 不冒充用户输入，不发出 change。
    area->set_value("reset");
    REQUIRE(area->value() == "reset");
    REQUIRE(changes.size() == 1);
    REQUIRE(events == 1);
}

TEST_CASE("text area Enter inserts a newline instead of submitting", "[text-area][input][enter]") {
    auto area = widget::TextArea::create();
    std::vector<std::string> changes;
    area->set_on_change([&](std::string_view value) { changes.emplace_back(value); });

    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 160.0F)) >= 1);
    tree.set_focus(area.get());

    tree.dispatch_text_input(scene::TextInputEvent("a"));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    tree.dispatch_key(
        scene::KeyEvent(
            foundation::LogicalKey::enter,
            scene::KeyEvent::Action::press,
            {},
            foundation::PhysicalKey::keypad_enter
        )
    );
    tree.dispatch_text_input(scene::TextInputEvent("b"));

    // 两次 Enter 都插入换行；不存在 TextField 那种 on_submit 提交路径。
    REQUIRE(area->value() == "a\n\nb");
    REQUIRE(area->editable_text().caret() == 4);
    REQUIRE(changes.size() == 4);
    REQUIRE(area->editable_text().text_node().layout_result().lines.size() == 3);

    // Enter 的按下-抬起不产生额外字符。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::release)
    );
    REQUIRE(area->value() == "a\n\nb");
}

TEST_CASE("text area renders newline-separated values on multiple lines", "[text-area][layout]") {
    auto area = std::make_shared<widget::TextArea>("line1\nline2\nline3");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(220.0F, 200.0F)) >= 1);

    const auto& layout = area->editable_text().text_node().layout_result();
    REQUIRE(layout.lines.size() == 3);
    REQUIRE(layout.lines[0].visible_text == "line1");
    REQUIRE(layout.lines[1].visible_text == "line2");
    REQUIRE(layout.lines[2].visible_text == "line3");

    RecordingDevice device;
    tree.draw(device);
    REQUIRE(device.texts.size() == 3);
    REQUIRE(device.texts[0].text == "line1");
    REQUIRE(device.texts[1].text == "line2");
    REQUIRE(device.texts[2].text == "line3");
    // 行依次向下排布，不重叠。
    REQUIRE(device.texts[1].position.get_y() > device.texts[0].position.get_y());
    REQUIRE(device.texts[2].position.get_y() > device.texts[1].position.get_y());
}

TEST_CASE("text area wraps long lines to the available width", "[text-area][layout][wrap]") {
    auto area = std::make_shared<widget::TextArea>("");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 200.0F)) >= 1);

    area->set_value(std::string(60, 'a'));
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 200.0F)) >= 1);

    const auto& layout = area->editable_text().text_node().layout_result();
    REQUIRE(layout.lines.size() > 1);
    // 软换行不引入换行符，也不丢字符。
    std::string reassembled;
    for (const auto& line: layout.lines) {
        reassembled += line.visible_text;
    }
    REQUIRE(reassembled == std::string(60, 'a'));
}

TEST_CASE(
    "text area pointer click places the caret on the clicked line",
    "[text-area][input][pointer]"
) {
    auto area = std::make_shared<widget::TextArea>("first\nsecond\nthird");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(220.0F, 220.0F)) >= 1);

    const auto& layout = area->editable_text().text_node().layout_result();
    REQUIRE(layout.lines.size() == 3);
    const auto style = area->resolved_style();

    // 用布局算出第二行中间某个停靠点的局部坐标，而不是猜一个像素偏移。
    float line_top = 0.0F;
    for (std::size_t index = 0; index < 1; ++index) {
        line_top += layout.lines[index].size.get_height();
    }
    // 取**副本**：layout 是对 TextArea 内部 TextLayoutResult 的引用，下面的
    // dispatch_mouse_button 会触发重新布局并 move-assign 掉 lines，持有元素引用
    // 会在点击后悬垂（ASan: heap-use-after-free）。
    const auto line = layout.lines[1];
    REQUIRE(line.caret_stops.size() >= 4);
    const auto stop = line.caret_stops[3];
    const foundation::NanPoint click(
        style.metrics.padding_x + stop.x,
        style.metrics.padding_y + line_top + line.size.get_height() * 0.5F
    );

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            click
        )
    );
    REQUIRE(area->editable_text().caret() == stop.source_offset);
    REQUIRE(stop.source_offset == line.text_offset + 3);

    // 第三行点击落在更大的 source 偏移上。
    float third_top = line_top + line.size.get_height();
    const auto third = layout.lines[2];
    const auto third_stop = third.caret_stops[2];
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(
                style.metrics.padding_x + third_stop.x,
                style.metrics.padding_y + third_top + third.size.get_height() * 0.5F
            )
        )
    );
    REQUIRE(area->editable_text().caret() == third.text_offset + 2);

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            click
        )
    );
    REQUIRE(tree.pointer_capture() == nullptr);
}

TEST_CASE("text area arrow keys move the caret across visual lines", "[text-area][input][caret]") {
    auto area = std::make_shared<widget::TextArea>("abc\ndef");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(220.0F, 200.0F)) >= 1);
    tree.set_focus(area.get());

    // "abc" 占 [0, 3)，'\n' 在 3，"def" 占 [4, 7)。
    area->editable_text().set_caret(3);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->editable_text().caret() == 4);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->editable_text().caret() == 3);

    // 第二行内左右移动；Home / End 只作用于当前视觉行。
    area->editable_text().set_caret(5);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->editable_text().caret() == 4);
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press));
    REQUIRE(area->editable_text().caret() == 7);

    // 上下移动保留视觉列，并夹到目标行长度内。
    area->editable_text().set_caret(5);
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    REQUIRE(area->editable_text().caret() == 1);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->editable_text().caret() == 5);

    // 第一行再向上、最后一行再向下都是空操作。
    area->editable_text().set_caret(1);
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    REQUIRE(area->editable_text().caret() == 1);
    area->editable_text().set_caret(5);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->editable_text().caret() == 5);
}

TEST_CASE("text area scrolls vertically to keep the caret visible", "[text-area][scroll]") {
    auto area = std::make_shared<widget::TextArea>("");
    area->set_rows(2);
    const auto measured = area->measure_layout(foundation::NanLayoutConstraints::loose());

    scene::NanSceneTree tree;
    area->set_scroll_behavior(scene::ScrollBehavior::stepped);
    tree.set_root(area);
    const auto viewport = foundation::NanSize(160.0F, measured.get_height());
    REQUIRE(tree.layout_root(viewport) >= 1);
    tree.set_focus(area.get());

    area->set_value("l1\nl2\nl3\nl4\nl5\nl6");
    REQUIRE(tree.layout_root(viewport) >= 1);
    REQUIRE(area->scroll_offset().get_y() == Catch::Approx(0.0F));

    area->editable_text().set_caret(area->value().size());
    RecordingDevice device;
    tree.draw(device);

    const float scrolled = area->scroll_offset().get_y();
    REQUIRE(scrolled > 0.0F);
    // 插入符完全落在视口内。
    const auto geometry = area->editable_text().caret_geometry();
    const auto style = area->resolved_style();
    const float caret_top = geometry.top - scrolled;
    REQUIRE(caret_top >= 0.0F);
    REQUIRE(
        caret_top + geometry.height
        <= Catch::Approx(area->height() - style.metrics.padding_y * 2.0F)
    );
    // 内容整体上移，首行被滚出内容框顶部。
    REQUIRE_FALSE(device.texts.empty());
    REQUIRE(device.texts.front().position.get_y() < style.metrics.padding_y);

    // 插入符回到开头时滚回顶部。
    area->editable_text().set_caret(0);
    tree.draw(device);
    REQUIRE(area->scroll_offset().get_y() == Catch::Approx(0.0F));
}

TEST_CASE("text area wheel scrolls within the overflow range", "[text-area][scroll][wheel]") {
    auto area = std::make_shared<widget::TextArea>("");
    area->set_rows(2);
    const auto measured = area->measure_layout(foundation::NanLayoutConstraints::loose());

    scene::NanSceneTree tree;
    area->set_scroll_behavior(scene::ScrollBehavior::stepped);
    tree.set_root(area);
    const auto viewport = foundation::NanSize(160.0F, measured.get_height());
    REQUIRE(tree.layout_root(viewport) >= 1);

    area->set_value("l1\nl2\nl3\nl4\nl5\nl6");
    REQUIRE(tree.layout_root(viewport) >= 1);
    const float maximum = area->editable_text().text_node().layout_result().size.get_height()
        - (area->height() - area->resolved_style().metrics.padding_y * 2.0F);
    REQUIRE(maximum > 0.0F);

    const foundation::NanPoint inside(20.0F, 10.0F);
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -1.0F)));
    REQUIRE(area->scroll_offset().get_y() > 0.0F);

    // Painting must preserve the wheel offset even without focus.
    const auto wheel_offset = area->scroll_offset().get_y();
    RecordingDevice device;
    tree.draw(device);
    CHECK(area->scroll_offset().get_y() == Catch::Approx(wheel_offset));

    // 多滚几格夹到内容末端。
    for (int index = 0; index < 8; ++index) {
        tree.dispatch_mouse_wheel(
            scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -1.0F))
        );
    }
    REQUIRE(area->scroll_offset().get_y() == Catch::Approx(maximum));

    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, 1.0F)));
    REQUIRE(area->scroll_offset().get_y() < maximum);
}

TEST_CASE(
    "text area follows the caret again after manual scrolling",
    "[text-area][scroll][wheel]"
) {
    auto area = widget::TextArea::create("one\ntwo\nthree\nfour\nfive\nsix");
    area->set_scroll_behavior(scene::ScrollBehavior::stepped);
    scene::NanSceneTree tree;
    tree.set_root(area);
    tree.set_focus(area.get());
    const foundation::NanSize viewport(160, 65);
    (void)tree.layout_root(viewport);
    const auto end = area->scroll_offset().get_y();
    REQUIRE(end > 0);
    tree.dispatch_mouse_wheel(
        scene::MouseWheelEvent(foundation::NanPoint(20, 10), foundation::NanPoint(0, 1))
    );
    const auto manual = area->scroll_offset().get_y();
    REQUIRE(manual < end);

    (void)area->text_input_caret_rect();
    RecordingDevice device;
    tree.draw(device);
    CHECK(area->scroll_offset().get_y() == Catch::Approx(manual));

    SECTION("an edit brings the end back into view") {
        tree.dispatch_text_input(scene::TextInputEvent("!"));
        tree.draw(device);
        CHECK(area->scroll_offset().get_y() == Catch::Approx(end));
    }
    SECTION("moving the caret to the start restores the first line") {
        area->editable_text().set_caret(0);
        (void)area->text_input_caret_rect();
        CHECK(area->scroll_offset().get_y() == 0);
    }
    SECTION("a larger viewport clamps the manual offset") {
        (void)tree.layout_root(foundation::NanSize(160, 400));
        CHECK(area->scroll_offset().get_y() == 0);
    }
}

TEST_CASE("text area disabled drops focus and ignores input", "[text-area][state][disabled]") {
    auto area = std::make_shared<widget::TextArea>("value");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 120.0F)) >= 1);
    tree.set_focus(area.get());
    REQUIRE(tree.focused_node() == area.get());

    area->set_disabled(true);
    REQUIRE(area->disabled());
    REQUIRE_FALSE(area->is_focusable());
    REQUIRE(tree.focused_node() == nullptr);
    REQUIRE(theme::has_text_area_state(area->visual_state(), theme::TextAreaVisualState::disabled));

    tree.dispatch_text_input(scene::TextInputEvent("x"));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->value() == "value");

    area->set_disabled(false);
    REQUIRE(area->is_focusable());
}

TEST_CASE(
    "text area read-only keeps the value but still edits nothing",
    "[text-area][state][read-only]"
) {
    auto area = std::make_shared<widget::TextArea>("locked");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 120.0F)) >= 1);
    tree.set_focus(area.get());

    const auto editable_fill = area->resolved_style().container.fill;
    area->set_read_only(true);
    REQUIRE(area->read_only());
    // read_only 选择器把容器底切到 muted。
    REQUIRE_FALSE(area->resolved_style().container.fill.approx_equals(editable_fill));

    tree.dispatch_text_input(scene::TextInputEvent("x"));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    REQUIRE(area->value() == "locked");

    area->set_read_only(false);
    tree.dispatch_text_input(scene::TextInputEvent("!"));
    REQUIRE(area->value() == "locked!");
}

TEST_CASE("text area shows the placeholder only while empty", "[text-area][placeholder]") {
    auto area = std::make_shared<widget::TextArea>("");
    area->set_placeholder("Notes");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 120.0F)) >= 1);

    RecordingDevice empty_device;
    tree.draw(empty_device);
    REQUIRE(empty_device.texts.size() == 1);
    REQUIRE(empty_device.texts.front().text == "Notes");

    area->set_value("typed");
    RecordingDevice filled_device;
    tree.draw(filled_device);
    REQUIRE(filled_device.texts.size() == 1);
    REQUIRE(filled_device.texts.front().text == "typed");
}

TEST_CASE("text area recipe override survives a theme switch", "[text-area][theme][override]") {
    theme_test::Manager themes;
    auto area = widget::TextArea::create();
    area->set_override(
        theme::TextAreaRecipeRule {
            .container_radius = theme::ThemeScalar::literal(24.0F),
            .metrics_rows = theme::ThemeScalar::literal(6.0F),
            .metrics_padding_y = theme::ThemeScalar::literal(14.0F),
        }
    );

    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 200.0F)) >= 1);

    REQUIRE(area->resolved_style().container.radius == Catch::Approx(24.0F));
    REQUIRE(area->resolved_style().metrics.padding_y == Catch::Approx(14.0F));
    // 未显式 set_rows 时配方行数生效。
    REQUIRE(area->rows() == 6);

    const float light_fill = area->resolved_style().container.fill.oklch().light;
    themes.set_system_appearance(theme::ColorAppearance::dark);
    REQUIRE(themes.appearance() == theme::ColorAppearance::dark);

    // override 不冻结：跟随新快照重解析，同时保留被覆盖的字段。
    REQUIRE(area->resolved_style().container.radius == Catch::Approx(24.0F));
    REQUIRE(area->resolved_style().metrics.padding_y == Catch::Approx(14.0F));
    REQUIRE(area->resolved_style().container.fill.oklch().light != Catch::Approx(light_fill));
    REQUIRE(
        area->resolved_style().container.fill.oklch().light
        == Catch::Approx(themes.design_system().dark.background.oklch().light)
    );

    // 显式 set_rows 后不再被配方默认值覆盖。
    area->set_rows(4);
    themes.set_system_appearance(theme::ColorAppearance::light);
    REQUIRE(area->rows() == 4);
}

TEST_CASE("text area read_only rule only matches read-only instances", "[text-area][theme]") {
    const auto design = theme::default_design_system();
    const auto editable = theme::resolve_text_area(
        design,
        theme::ColorAppearance::light,
        theme::TextAreaVisualState::normal,
        false
    );
    const auto read_only = theme::resolve_text_area(
        design,
        theme::ColorAppearance::light,
        theme::TextAreaVisualState::normal,
        true
    );
    REQUIRE(read_only.container.fill.approx_equals(design.light.muted));
    REQUIRE(editable.container.fill.approx_equals(design.light.background));
    // read-only 仍可获得焦点，焦点环由 focused 规则单独开启。
    const auto focused = theme::resolve_text_area(
        design,
        theme::ColorAppearance::light,
        theme::TextAreaVisualState::focused,
        true
    );
    REQUIRE(focused.focus.width > 0.0F);
}

TEST_CASE(
    "text area purpose refreshes mounted text and semantics",
    "[text-area][purpose][password]"
) {
    auto area = widget::TextArea::create("e\u0301中");
    CHECK(area->input_purpose() == scene::TextInputPurpose::text);
    scene::NanSceneTree tree;
    tree.set_root(area);
    const foundation::NanSize viewport(200, 120);
    REQUIRE(tree.layout_root(viewport) >= 1);
    REQUIRE(tree.update_semantics());

    const auto check_display = [&](std::string_view expected) {
        // Layout itself invalidates semantics. Check the purpose notification first.
        CHECK(tree.update_semantics());
        const auto* node = tree.semantics_tree().find(area->semantics_id());
        REQUIRE(node != nullptr);
        CHECK(node->properties.value == expected);
        CHECK(area->is_dirty(scene::DirtyFlags::paint));
        CHECK(tree.layout_root(viewport) >= 1);
        RecordingDevice device;
        tree.draw(device);
        REQUIRE(device.texts.size() == 1);
        CHECK(device.texts.front().text == expected);
    };
    area->clear_dirty(scene::DirtyFlags::paint);
    area->set_input_purpose(scene::TextInputPurpose::password);
    CHECK(area->input_purpose() == scene::TextInputPurpose::password);
    CHECK(area->value() == "e\u0301中");
    check_display("••");
    (void)tree.update_semantics(); // Consume the layout pass before checking a repeated write.

    area->set_input_purpose(scene::TextInputPurpose::password);
    CHECK(tree.layout_root(viewport) == 0);
    CHECK_FALSE(tree.update_semantics());
    area->set_input_purpose(scene::TextInputPurpose::text);
    check_display("e\u0301中");
}

TEST_CASE("input purpose builder forwards to both editors", "[text-area][purpose][authoring]") {
    const auto area = widget::authoring::make<widget::TextArea>()
                          .input_purpose(scene::TextInputPurpose::email)
                          .build();
    CHECK(area->input_purpose() == scene::TextInputPurpose::email);
    const auto field = widget::authoring::make<widget::TextField>("", "")
                           .input_purpose(scene::TextInputPurpose::number)
                           .build();
    CHECK(field->editable_text().text_input_purpose() == scene::TextInputPurpose::number);
}

TEST_CASE(
    "text area masks a password purpose set through its EditableText",
    "[text-area][password][semantics]"
) {
    const std::string bullet = "\xE2\x80\xA2";
    auto area = std::make_shared<widget::TextArea>("secret");
    // Direct edits through EditableText must also update the facade.
    area->editable_text().set_text_input_purpose(scene::TextInputPurpose::password);

    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 160.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(area->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == bullet + bullet + bullet + bullet + bullet + bullet);
    CHECK(node->properties.value.find("secret") == std::string::npos);

    // The mounted facade must repaint/relayout when the masking state changes: `edit_` is a
    // detached member, so its own layout dirty flag cannot bubble into the scene tree.
    CHECK(area->input_purpose() == scene::TextInputPurpose::password);
    area->editable_text().set_text_input_purpose(scene::TextInputPurpose::text);
    CHECK(tree.layout_root(foundation::NanSize(200.0F, 160.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(area->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == "secret");

    area->editable_text().set_text_input_purpose(scene::TextInputPurpose::password);
    CHECK(tree.layout_root(foundation::NanSize(200.0F, 160.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(area->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == bullet + bullet + bullet + bullet + bullet + bullet);
}

TEST_CASE("text area exposes text field semantics and set_value action", "[text-area][semantics]") {
    auto area = std::make_shared<widget::TextArea>("hello\nworld");
    area->set_placeholder("Notes");
    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 160.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(area->semantics_id());
    REQUIRE(node != nullptr);
    // Role 枚举没有多行文本成员；多行输入沿用 text_field 的可编辑文本语义。
    REQUIRE(node->properties.role == semantics::Role::text_field);
    REQUIRE(node->properties.label == "Notes");
    REQUIRE(node->properties.value == "hello\nworld");
    REQUIRE(node->properties.state.focusable);
    REQUIRE_FALSE(node->properties.state.read_only);
    REQUIRE(semantics::supports(node->properties.actions, semantics::Action::focus));
    REQUIRE(semantics::supports(node->properties.actions, semantics::Action::set_value));

    REQUIRE(tree.perform_semantics_action(
        area->semantics_id(),
        {.action = semantics::Action::set_value, .value = "replaced"}
    ));
    REQUIRE(area->value() == "replaced");

    area->set_read_only(true);
    REQUIRE(tree.update_semantics());
    const auto* read_only_node = tree.semantics_tree().find(area->semantics_id());
    REQUIRE(read_only_node != nullptr);
    REQUIRE(read_only_node->properties.state.read_only);
    REQUIRE_FALSE(
        semantics::supports(read_only_node->properties.actions, semantics::Action::set_value)
    );
    REQUIRE_FALSE(tree.perform_semantics_action(
        area->semantics_id(),
        {.action = semantics::Action::set_value, .value = "nope"}
    ));
    REQUIRE(area->value() == "replaced");
}

TEST_CASE(
    "text area builds through BuildContext and binds a string signal",
    "[text-area][authoring]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    reactive::Signal<std::string> draft {graph, "Task"};
    auto area = ui.make<widget::TextArea>(draft, "Add a task").build();
    REQUIRE(area->value() == "Task");
    REQUIRE(area->placeholder() == "Add a task");

    scene::NanSceneTree tree;
    tree.set_root(area);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 140.0F)) >= 1);

    draft.set("Updated");
    REQUIRE(area->value() == "Updated");

    tree.set_focus(area.get());
    area->editable_text().set_caret(area->value().size());
    tree.dispatch_text_input(scene::TextInputEvent("!"));
    REQUIRE(draft.peek() == "Updated!");

    auto plain = ui.make<widget::TextArea>("literal", "Hint").build();
    REQUIRE(plain->value() == "literal");
    REQUIRE(plain->placeholder() == "Hint");
}

namespace
{
    class TestMemoryClipboard final: public scene::IClipboard {
    public:
        [[nodiscard]] auto read_text() const -> std::optional<std::string> override {
            return content;
        }

        auto write_text(const std::string_view text) -> bool override {
            content = std::string(text);
            return true;
        }

        std::optional<std::string> content;
    };
} // namespace

TEST_CASE(
    "EditableText supports word navigation, word deletion, document edges, and password copy guard",
    "[widget][editable-text][word][password]"
) {
    SECTION("Ctrl+Left/Right and Ctrl+Shift+Left/Right jump across English, CJK, and punctuation") {
        auto edit = std::make_shared<widget::primitives::EditableText>("hello 世界 foo_bar!");
        scene::NanSceneTree tree;
        tree.set_root(edit);
        tree.set_focus(edit.get());
        edit->set_caret(0);

        const scene::KeyModifiers ctrl {.ctrl = true};
        const scene::KeyModifiers ctrl_shift {.shift = true, .ctrl = true};

        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press, ctrl)
        );
        REQUIRE(edit->caret() == std::string_view("hello").size());

        tree.dispatch_key(
            scene::KeyEvent(
                foundation::LogicalKey::right,
                scene::KeyEvent::Action::press,
                ctrl_shift
            )
        );
        REQUIRE(edit->selected_text() == " 世界");

        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press, ctrl)
        );
        REQUIRE(edit->caret() == std::string_view("hello 世界 foo_bar").size());

        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press, ctrl)
        );
        REQUIRE(edit->caret() == std::string_view("hello 世界 ").size());

        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press, ctrl)
        );
        REQUIRE(edit->caret() == edit->value().size());

        tree.dispatch_key(
            scene::KeyEvent(
                foundation::LogicalKey::home,
                scene::KeyEvent::Action::press,
                ctrl_shift
            )
        );
        REQUIRE(edit->selected_text() == edit->value());
    }

    SECTION("Ctrl+Backspace and Ctrl+Delete erase whole words with undo support") {
        auto edit = std::make_shared<widget::primitives::EditableText>("alpha beta gamma");
        scene::NanSceneTree tree;
        tree.set_root(edit);
        tree.set_focus(edit.get());
        edit->set_caret(edit->value().size());

        const scene::KeyModifiers ctrl {.ctrl = true};
        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press, ctrl)
        );
        REQUIRE(edit->value() == "alpha beta ");

        edit->set_caret(0);
        tree.dispatch_key(
            scene::KeyEvent(
                foundation::LogicalKey::delete_key,
                scene::KeyEvent::Action::press,
                ctrl
            )
        );
        REQUIRE(edit->value() == " beta ");

        REQUIRE(edit->execute_edit_command(scene::EditCommand::undo, nullptr));
        REQUIRE(edit->value() == "alpha beta ");
        REQUIRE(edit->execute_edit_command(scene::EditCommand::undo, nullptr));
        REQUIRE(edit->value() == "alpha beta gamma");
    }

    SECTION("password fields block copy/cut and hide word boundaries") {
        TestMemoryClipboard clipboard;
        clipboard.content = "preexisting";
        auto edit = std::make_shared<widget::primitives::EditableText>("secret pass");
        edit->set_text_input_purpose(scene::TextInputPurpose::password);
        edit->select_all();

        REQUIRE(edit->execute_edit_command(scene::EditCommand::copy, &clipboard));
        REQUIRE(clipboard.content == "preexisting");
        REQUIRE(edit->execute_edit_command(scene::EditCommand::cut, &clipboard));
        REQUIRE(clipboard.content == "preexisting");
        REQUIRE(edit->value() == "secret pass");

        const auto [begin, end] = edit->word_range_at(2);
        REQUIRE(begin == 0);
        REQUIRE(end == edit->value().size());
    }
}

TEST_CASE(
    "Password shortcuts use committed offsets and visual arrows move by one grapheme",
    "[widget][text-field][editable-text][password]"
) {
    const std::string value = GENERATE("abcdef", "A中e\xCC\x81!");
    auto field = std::make_shared<widget::TextField>(value);
    field->set_input_purpose(scene::TextInputPurpose::password);
    scene::NanSceneTree tree;
    tree.set_root(field);
    tree.set_focus(field.get());
    auto& edit = field->editable_text();
    const auto press = [&](foundation::LogicalKey key, scene::KeyModifiers modifiers) {
        tree.dispatch_key(scene::KeyEvent(key, scene::KeyEvent::Action::press, modifiers));
    };

    edit.set_caret(1);
    press(foundation::LogicalKey::end, {.shift = true, .ctrl = true});
    CHECK(edit.selection().anchor == 1);
    CHECK(edit.selected_text() == value.substr(1));
    press(foundation::LogicalKey::home, {.ctrl = true});
    CHECK(edit.caret() == 0);
    press(foundation::LogicalKey::right, {.ctrl = true});
    CHECK(edit.caret() == value.size());
    CHECK_FALSE(edit.has_selection());
    press(foundation::LogicalKey::left, {});
    CHECK(edit.caret() == value.size() - 1);
    press(foundation::LogicalKey::left, {.shift = true, .ctrl = true});
    CHECK(edit.selected_text() == value.substr(0, value.size() - 1));
}

TEST_CASE(
    "TextArea navigation repositions preedit without committing it",
    "[widget][text-area][editable-text][composition]"
) {
    auto area = std::make_shared<widget::TextArea>("ab cd");
    scene::NanSceneTree tree;
    tree.set_root(area);
    tree.set_focus(area.get());
    auto& edit = area->editable_text();
    edit.set_caret(1);
    edit.text_input_set_composition("中文", 1, 1);
    REQUIRE(edit.text_node().text() == "a中文b cd");

    const auto key = GENERATE(foundation::LogicalKey::end, foundation::LogicalKey::right);
    tree.dispatch_key(scene::KeyEvent(key, scene::KeyEvent::Action::press, {.ctrl = true}));
    const bool to_end = key == foundation::LogicalKey::end;
    CHECK(edit.caret() == (to_end ? 5 : 2));
    CHECK(edit.value() == "ab cd");
    CHECK(edit.text_node().text() == (to_end ? "ab cd中文" : "ab中文 cd"));
    CHECK_FALSE(edit.can_undo());
    edit.text_input_commit("字");
    CHECK(edit.value() == (to_end ? "ab cd字" : "ab字 cd"));
    CHECK_FALSE(edit.composition());
}

TEST_CASE(
    "TextField and TextArea support double/triple click selection, drag auto-scroll, and context menu",
    "[widget][text-field][text-area][desktop]"
) {
    SECTION(
        "TextField double-click selects word, triple-click selects line, right-click opens menu"
    ) {
        auto host = scene::OverlayHost::create();
        auto field = widget::TextField::create("hello world");
        host->set_content(field);
        scene::NanSceneTree tree;
        TestMemoryClipboard clipboard;
        tree.set_clipboard(clipboard);
        tree.set_root(host);
        REQUIRE(tree.layout_root(foundation::NanSize(320.0F, 120.0F)) >= 1);

        const auto bounds = field->global_bounds();
        const foundation::NanPoint click_pos(bounds.get_left() + 18.0F, bounds.get_top() + 14.0F);
        const auto click = [&](const scene::MouseButtonEvent::Button button) {
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent {
                    button,
                    scene::MouseButtonEvent::Action::press,
                    click_pos,
                    {}
                }
            );
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent {
                    button,
                    scene::MouseButtonEvent::Action::release,
                    click_pos,
                    {},
                }
            );
        };

        click(scene::MouseButtonEvent::Button::left);
        click(scene::MouseButtonEvent::Button::left);
        REQUIRE(field->editable_text().selected_text() == "hello");

        click(scene::MouseButtonEvent::Button::left);
        REQUIRE(field->editable_text().selected_text() == "hello world");

        tree.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::right,
                scene::MouseButtonEvent::Action::press,
                click_pos,
                {},
            }
        );
        REQUIRE(field->is_context_menu_open());

        field->set_context_menu_enabled(false);
        REQUIRE_FALSE(field->is_context_menu_open());
    }

    SECTION("TextArea triple-click selects single logical line and drag auto-scrolls vertically") {
        auto host = scene::OverlayHost::create();
        auto area = widget::TextArea::create(
            "first line words\nsecond line here\nthird line\nfourth line\nfifth line\nsixth line"
        );
        area->set_rows(2);
        area->editable_text().set_caret(0);
        host->set_content(area);
        scene::NanSceneTree tree;
        TestMemoryClipboard clipboard;
        tree.set_clipboard(clipboard);
        tree.set_root(host);
        REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 80.0F)) >= 1);

        const auto bounds = area->global_bounds();
        const foundation::NanPoint top_point(bounds.get_left() + 16.0F, bounds.get_top() + 14.0F);
        for (int i = 0; i < 3; ++i) {
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent {
                    scene::MouseButtonEvent::Button::left,
                    scene::MouseButtonEvent::Action::press,
                    top_point,
                    {},
                }
            );
            tree.dispatch_mouse_button(
                scene::MouseButtonEvent {
                    scene::MouseButtonEvent::Button::left,
                    scene::MouseButtonEvent::Action::release,
                    top_point,
                    {},
                }
            );
        }
        REQUIRE(area->editable_text().selected_text() == "first line words");

        // Drag past the bottom edge and process frames: viewport must auto-scroll down.
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::press,
                top_point,
                {},
            }
        );
        const foundation::NanPoint below_bottom(
            bounds.get_left() + 16.0F,
            bounds.get_bottom() + 40.0F
        );
        tree.dispatch_mouse_move(scene::MouseMoveEvent {below_bottom, foundation::NanPoint(0, 60)});
        const float before_scroll = area->scroll_offset().get_y();
        tree.process(0.1F);
        REQUIRE(area->scroll_offset().get_y() > before_scroll);
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::release,
                below_bottom,
                {},
            }
        );

        tree.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::right,
                scene::MouseButtonEvent::Action::press,
                top_point,
                {},
            }
        );
        REQUIRE(area->is_context_menu_open());
    }
}
