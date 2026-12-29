//
// widget/primitives/editable_text — focused text editing primitive.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_PRIMITIVES_EDITABLE_TEXT_HPP
#define NANDINA_EXPERIMENT_WIDGET_PRIMITIVES_EDITABLE_TEXT_HPP

#include "../../scene/clipboard.hpp"
#include "../../scene/control.hpp"
#include "../../scene/text_input_service.hpp"
#include "text.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::widget
{
    /// 文本输入光标形状。
    enum class CaretShape : std::uint8_t {
        /// 1 逻辑像素竖线（默认；与引入形状设置前的行为一致）。
        bar,
        /// 空心方框：围绕插入点的一个字素单元的描边矩形。
        outline,
        /// 实心方框：覆盖插入点后一个字素单元的实心矩形（终端式光标）。
        block,
    };

    /// 文本输入光标外观：形状与闪烁节奏。
    ///
    /// 默认值保持历史行为：竖线且不闪烁。闪烁是逐相位推进的
    /// （`blink_interval` 为“显示”或“隐藏”单个相位的持续秒数），
    /// 由 `TextField` / `TextArea` 在 `on_process(dt)` 中驱动；
    /// 直接使用 `primitives::EditableText` 并挂进场景树时同样生效。
    struct CaretStyle {
        CaretShape shape = CaretShape::bar;
        bool blink = false;
        /// 单个相位（显示或隐藏）的持续秒数；非有限值或 `<= 0` 回退为 `0.53`，
        /// 过小正值（`< 0.02`）收敛到 `0.02` 以免相位计数溢出。
        float blink_interval = 0.53F;
    };
} // namespace nandina::widget

namespace nandina::widget::primitives
{
    /// Anchor and focus are UTF-8 byte offsets in the committed value, excluding preedit.
    struct TextSelection {
        std::size_t anchor = 0;
        text::TextAffinity anchor_affinity = text::TextAffinity::downstream;
        std::size_t focus = 0;
        text::TextAffinity focus_affinity = text::TextAffinity::downstream;
    };

    struct TextComposition {
        std::string text;
        /// Half-open UTF-8 byte range in text, matching the layout and visual offset maps.
        std::size_t selection_start = 0;
        std::size_t selection_end = 0;
    };

    /**
     * 插入符在布局坐标系中的几何位置（逻辑像素）。
     *
     * 外层控件（TextField / TextArea）用它把插入符滚入可视区，也让多行编辑的
     * 插入符绘制与命中测试共用同一份布局事实来源。
     */
    struct TextCaretGeometry {
        std::size_t line_index = 0; // 插入符所在布局行
        float x = 0.0F; // 行内 x（相对布局原点）
        float top = 0.0F; // 行顶 y（相对布局原点）
        float height = 0.0F; // 所在行高
        /// 插入点后一个字素单元的宽度；供 `CaretShape::outline` / `CaretShape::block`
        /// 画描边/实心方块使用（`bar` 只用 `x`）。
        float width = 1.0F;
    };

    class EditableText: public scene::NanControl, public scene::ITextInputTarget {
    public:
        explicit EditableText(std::string value = {});

        void set_value(std::string value);
        [[nodiscard]] auto value() const -> std::string_view;

        /// committed 值在密码 purpose 下的掩码文本（每个字素簇一个 U+2022 BULLET），
        /// 非密码 purpose 返回原值。不含未提交的组合文本；供无障碍语义等只读消费方使用。
        [[nodiscard]] auto masked_value() const -> std::string;

        void set_style(text::TextStyle style);
        [[nodiscard]] auto style() const -> const text::TextStyle&;

        void
        set_caret(std::size_t offset, text::TextAffinity affinity = text::TextAffinity::downstream);
        [[nodiscard]] auto caret() const -> std::size_t;
        [[nodiscard]] auto caret_affinity() const -> text::TextAffinity;

        /// 光标形状与闪烁配置（默认 `CaretShape::bar`、不闪烁）。
        void set_caret_style(CaretStyle style);
        [[nodiscard]] auto caret_style() const -> CaretStyle;
        /// 推进闪烁相位：`dt` 为秒，累计到一个 `blink_interval` 相位后翻转可见性。
        /// `TextField` / `TextArea` 在 `on_process(dt)` 中每帧调用；`EditableText`
        /// 自身作为场景树节点时由自身 `on_process(dt)` 转发（两条路径互斥）。
        /// 返回本次调用是否实际改变了闪烁可见性（供外壳把脏标记传到自身）。
        auto advance_caret_blink(float dt) -> bool;
        /// 距离下一次光标闪烁翻转的毫秒数；未聚焦/禁闪烁/减弱动效时返回 nullopt。
        [[nodiscard]] auto ms_until_next_caret_blink() const noexcept -> std::optional<int>;
        /// 当前闪烁相位是否处于可见状态（未开启闪烁或启用减少动效时恒为 `true`）。
        [[nodiscard]] auto caret_blink_visible() const noexcept -> bool;
        /// 同步宿主主题的 `reduced_motion` 偏好：开启时冻结闪烁并保持光标常亮；
        /// 返回此次切换是否改变了当前光标可见性。
        auto set_reduced_motion(bool reduced_motion) -> bool;

        void set_selection(TextSelection selection);
        [[nodiscard]] auto selection() const -> TextSelection;
        [[nodiscard]] auto has_selection() const -> bool;
        void select_all();
        void clear_selection();
        [[nodiscard]] auto selected_text() const -> std::string;

        /// Word byte range `[begin, end)` containing `offset` (whole password when masked).
        [[nodiscard]] auto word_range_at(std::size_t offset) const
            -> std::pair<std::size_t, std::size_t>;
        /// Logical line byte range `[begin, end)` (delimited by `\n`) containing `offset`.
        [[nodiscard]] auto line_range_at(std::size_t offset) const
            -> std::pair<std::size_t, std::size_t>;
        void select_word_at(std::size_t offset);
        void select_line_at(std::size_t offset);
        void move_caret_word(int direction, bool extend);
        void erase_word_before_caret();
        void erase_word_after_caret();

        void set_read_only(bool value);
        [[nodiscard]] auto read_only() const -> bool;
        void set_selection_color(foundation::NanColor color);

        void set_composition(TextComposition composition);
        void clear_composition();
        [[nodiscard]] auto composition() const -> const std::optional<TextComposition>&;

        /// Resolve a layout-local point to a caret offset in the committed value.
        /// Composition text and password masking change the visual string, so callers must
        /// not feed layout source offsets directly into `set_caret`.
        [[nodiscard]] auto caret_at(foundation::NanPoint point) const -> text::TextCaretStop;

        /// 在插入符处插入文本（替换选区，记录撤销，发出 change）。
        /// text 可引用当前 value() 的子串。
        /// 多行输入（TextArea 的 Enter）与单行输入共用这一条写入路径。
        void insert_text(std::string_view text);

        [[nodiscard]] auto caret_geometry() const -> TextCaretGeometry;

        void set_on_change(std::function<void(std::string_view)> callback);
        /// 输入 purpose 变化回调。上层 facade（TextField/TextArea）用它刷新派生状态
        /// （例如密码掩码后的无障碍 `value`）；直接持有 `EditableText` 的调用方切换
        /// purpose 时同样会触发，因此不会留下未刷新的语义树。
        void set_on_input_purpose_changed(std::function<void()> callback);

        auto execute_edit_command(scene::EditCommand command, scene::IClipboard* clipboard) -> bool;
        [[nodiscard]] auto can_undo() const noexcept -> bool;
        [[nodiscard]] auto can_redo() const noexcept -> bool;

        [[nodiscard]] auto text_node() -> Text&;
        [[nodiscard]] auto text_node() const -> const Text&;

        void set_text_pipeline(text::TextPipeline pipeline);
        [[nodiscard]] auto text_pipeline() const -> text::TextPipeline;
        void apply_default_text_pipeline(const text::TextPipeline& pipeline) override;
        void apply_font_context(text::FontContext& context) override;
        void on_style_context_changed(const theme::ResolvedStyleContext& context) override;
        void on_theme_changed(const theme::ThemeManager& manager) override;
        void on_theme_motion_changed(const theme::ThemeManager& manager) override;
        void on_theme_context_removed() override;

        void draw_at(render::DrawContext& ctx, foundation::NanPoint position);
        /// 只绘制插入符（按当前形状/闪烁/聚焦状态），不绘制文本与选区。
        /// 供 TextField / TextArea 在 placeholder 之上补画空值插入符，避免重复走文本 renderer。
        void draw_caret_at(render::DrawContext& ctx, foundation::NanPoint position);

        [[nodiscard]] auto is_focusable() const -> bool override;

        // ---- text input session target (D1 phase 2) ----

        [[nodiscard]] auto text_input_target() -> scene::ITextInputTarget* override;
        [[nodiscard]] auto text_input_purpose() const -> scene::TextInputPurpose override;
        [[nodiscard]] auto text_input_multiline() const -> bool override;
        [[nodiscard]] auto text_input_read_only() const -> bool override;
        [[nodiscard]] auto text_input_caret_area() const -> foundation::NanRect override;
        void text_input_set_composition(
            std::string_view text,
            std::size_t selection_start,
            std::size_t selection_end
        ) override;
        void text_input_commit(std::string_view text) override;
        void text_input_cancel_composition() override;

        /// Purpose/multiline flow to the text session begin request; `TextInputPurpose::password`
        /// also enables visual and semantic bullet masking while keeping committed-text routing.
        void set_text_input_purpose(scene::TextInputPurpose purpose);
        void set_text_input_multiline(bool multiline);

        /// Editable targets keep a visible hint even for pointer focus (D1 phase 1).
        [[nodiscard]] auto focus_hint_requirement() const -> scene::FocusHintRequirement override;
        auto handle_input(scene::InputEvent& event, scene::IClipboard* clipboard) -> bool;
        auto on_input(scene::InputEvent& event) -> bool override;
        auto on_draw(render::DrawContext& ctx) -> void override;
        void on_process(float dt) override;

    protected:
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;

    private:
        struct EditSnapshot {
            std::string value;
            std::size_t caret = 0;
            text::TextAffinity caret_affinity = text::TextAffinity::downstream;
            TextSelection selection;
        };

        /// 一个 source 偏移落到布局的哪一行、落在该行的哪个视觉停靠点。
        struct LineStop {
            std::size_t line_index = 0;
            text::TextCaretStop stop;
        };

        [[nodiscard]] auto snapshot() const -> EditSnapshot;
        [[nodiscard]] auto line_stop_for(std::size_t offset, text::TextAffinity affinity) const
            -> LineStop;
        [[nodiscard]] auto
        line_stop_for_visual(std::size_t visual_offset, text::TextAffinity affinity) const
            -> LineStop;
        [[nodiscard]] auto masked() const noexcept -> bool;
        [[nodiscard]] auto visual_offset(std::size_t value_offset) const -> std::size_t;
        [[nodiscard]] auto value_offset(std::size_t visual_offset) const -> std::size_t;
        [[nodiscard]] auto visual_caret() const -> std::size_t;
        [[nodiscard]] auto visual_selection() const -> TextSelection;
        [[nodiscard]] auto rebuild_visual() -> std::string;
        void record_undo();
        void restore(EditSnapshot snapshot);
        void undo();
        void redo();
        void finish_edit(std::size_t offset);
        void erase_before_caret();
        void erase_after_caret();
        void erase_selection();
        void move_caret_visual(int direction, bool extend);
        void move_caret_vertical(int direction, bool extend);
        void move_caret_to_visual_edge(bool end, bool extend);
        void move_caret_to_document_edge(bool end, bool extend);
        void update_selection_focus(text::TextCaretStop stop, bool extend);
        void move_caret_to(std::size_t offset, text::TextAffinity affinity, bool extend);
        void apply_selection(TextSelection selection);
        void sync_text();
        void emit_change();
        /// 交互（移动/编辑/聚焦）后把闪烁相位重置为“立即可见”，避免点击后光标先隐藏。
        void reset_caret_blink_phase();
        /// 把公开的 `CaretStyle` 收敛为可用值（非法 interval 回退默认）。
        [[nodiscard]] static auto normalized_caret_style(CaretStyle style) noexcept -> CaretStyle;
        /// 按当前 `CaretStyle` 绘制插入符；`position` 是布局原点（屏幕坐标）。
        void draw_caret(render::DrawContext& ctx, foundation::NanPoint position);

        std::string value_;
        std::size_t caret_ = 0;
        text::TextAffinity caret_affinity_ = text::TextAffinity::downstream;
        TextSelection selection_ {};
        bool read_only_ = false;
        bool focused_ = false;
        scene::TextInputPurpose text_input_purpose_ = scene::TextInputPurpose::text;
        bool text_input_multiline_ = false;
        foundation::NanColor selection_color_ = foundation::NanColor::from(
            foundation::NanHexRgb {.red = 80, .green = 130, .blue = 220, .alpha = 96}
        );
        std::optional<TextComposition> composition_;
        CaretStyle caret_style_ {};
        bool caret_blink_visible_ = true;
        float caret_blink_elapsed_ = 0.0F;
        bool reduced_motion_ = false;
        /// End byte in value_ of each password grapheme. Plain text needs no offset table.
        std::vector<std::size_t> masked_ends_;
        std::size_t composition_visual_begin_ = 0;
        std::size_t composition_visual_end_ = 0;
        std::size_t composition_visual_caret_ = 0;
        bool composing_ = false;
        Text text_;
        std::function<void(std::string_view)> on_change_;
        std::function<void()> on_input_purpose_changed_;
        std::vector<EditSnapshot> undo_stack_;
        std::vector<EditSnapshot> redo_stack_;
    };

} // namespace nandina::widget::primitives

#endif // NANDINA_EXPERIMENT_WIDGET_PRIMITIVES_EDITABLE_TEXT_HPP
