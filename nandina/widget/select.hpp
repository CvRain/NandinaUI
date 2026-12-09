//
// widget/select - single-choice dropdown with a popup option list.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_SELECT_HPP
#define NANDINA_EXPERIMENT_WIDGET_SELECT_HPP

#include "../reactive/event.hpp"
#include "../scene/control.hpp"
#include "../theme/design_system.hpp"
#include "primitives/text.hpp"
#include "roving_focus.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nandina::scene
{
    class OverlayHandle;
    class OverlayHost;
} // namespace nandina::scene

namespace nandina::widget
{
    namespace internal
    {
        class PopupScrollState;
    }

    template<typename Component>
    struct ComponentTraits;

    class Select: public scene::NanControl {
    public:
        explicit Select(
            std::vector<std::string> options = {},
            theme::NanTheme theme = theme::default_theme()
        );
        ~Select();

        [[nodiscard]] static auto create(
            std::vector<std::string> options = {},
            theme::NanTheme theme = theme::default_theme()
        ) -> std::shared_ptr<Select>;

        void set_options(std::vector<std::string> options);
        [[nodiscard]] auto option_count() const -> std::size_t;
        [[nodiscard]] auto option(std::size_t index) const -> std::string_view;

        /// 无选中时的占位文本；无选中时触发字段显示它。
        void set_placeholder(std::string placeholder);
        [[nodiscard]] auto placeholder() const -> std::string_view;

        /// 静默设置选中索引（越界钳制；-1 表示清空选中），不触发事件。
        void set_selected_index(int index);
        [[nodiscard]] auto selected_index() const -> int;
        /// 无选中返回空串；显示用文本见 placeholder()。
        [[nodiscard]] auto selected_label() const -> std::string_view;
        [[nodiscard]] auto has_selection() const noexcept -> bool;
        /// 清空选中并显示 placeholder（静默，不触发 selection_changed）。
        void clear_selection();
        /// 用户激活：选中并触发事件、关闭弹窗。
        void select(int index);

        /// 弹出列表视口最大高度（默认 320；0 表示只受可用空间限制）。
        void set_max_list_height(float height);
        [[nodiscard]] auto max_list_height() const noexcept -> float;

        void open();
        void close();
        [[nodiscard]] auto is_open() const -> bool;

        void set_disabled(bool disabled);
        [[nodiscard]] auto disabled() const -> bool;

        void set_on_change(std::function<void(int)> callback);
        [[nodiscard]] auto selection_changed() const -> const reactive::Event<int>&;

        /// 高级接口：以完整 NanTheme 覆盖控件主题（不再跟随系统切换）。
        void set_theme(theme::NanTheme theme);
        [[nodiscard]] auto theme_ref() const -> const theme::NanTheme&;
        void set_override(theme::SelectRecipeRule rule);
        [[nodiscard]] auto visual_state() const -> theme::SelectVisualState;
        [[nodiscard]] auto resolved_style() const -> theme::ResolvedSelectStyle;

        void set_text_pipeline(text::TextPipeline pipeline);
        void apply_default_text_pipeline(const text::TextPipeline& pipeline) override;
        void apply_font_context(text::FontContext& context) override;
        void on_style_context_changed(const theme::ResolvedStyleContext& context) override;
        void on_theme_changed(const theme::ThemeManager& manager) override;

        /// 打开时提升 z 序，使弹出列表浮在后续兄弟之上。
        [[nodiscard]] auto z_index_hint() const -> int override;
        /// 打开时把弹出列表纳入包围盒（供命中测试与浮层排序）。
        [[nodiscard]] auto global_bounds() const -> foundation::NanRect override;
        [[nodiscard]] auto contains_point(foundation::NanPoint local_point) const -> bool override;
        [[nodiscard]] auto is_focusable() const -> bool override;
        auto on_input(scene::InputEvent& event) -> bool override;
        auto on_draw(render::DrawContext& context) -> void override;
        void on_process(float dt) override;
        /// 把选项列表同步给漫游设施（成员顺序 = 选项顺序 = typeahead 文本）。
        void sync_roving();
        void on_exit_tree() override;

    protected:
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;
        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override;
        auto on_semantics_action(const semantics::ActionRequest& request) -> bool override;

    private:
        friend struct ComponentTraits<Select>;

        void set_overlay_service(scene::OverlayHost* host) noexcept;
        [[nodiscard]] auto resolve_overlay_host() -> std::shared_ptr<scene::OverlayHost>;
        void sync_portal();
        void refresh_portal();
        void close_portal();
        /// 关闭浮层；revert=false 用于“提交后关闭”路径，避免把刚提交的值回退。
        void close_with_revert(bool revert);
        void preview_selected_index(int index);
        /// 树内回退路径的弹出列表最大高度（不含 portal 托管路径）。
        [[nodiscard]] auto tree_popup_height() const -> float;
        [[nodiscard]] auto popup_content_height() const -> float;
        void reveal_popup_selected();

        void rebuild_texts();
        void apply_text_styles();
        [[nodiscard]] auto hit_option(float local_y) const -> int;

        std::vector<std::string> options_;
        // 弹出列表的键盘漫游（selection_only：焦点留在触发字段上）。
        RovingFocus focus_;
        primitives::Text value_text_;
        std::vector<std::shared_ptr<primitives::Text>> option_texts_;
        /// -1 表示无选中（placeholder 态）；构造时若有选项默认选首项以保持兼容。
        int selected_index_ = 0;
        std::string placeholder_;
        /// 打开弹窗前已提交的索引；nullopt 表示打开时无选中（取消后恢复无选中）。
        std::optional<int> open_committed_index_;
        std::unique_ptr<internal::PopupScrollState> popup_scroll_;
        int popup_hovered_index_ = -1;
        float popup_viewport_height_ = 0.0F;
        float max_list_height_ = 320.0F;
        bool open_ = false;
        bool disabled_ = false;
        bool focused_ = false;
        bool hovered_ = false;
        bool pressed_ = false;
        std::function<void(int)> on_change_;
        reactive::Event<int> selection_changed_;
        /// 解析用的设计系统快照（树内 = ThemeManager 的有效快照；detached = 回退）。
        std::shared_ptr<const theme::DesignSystem> system_;
        theme::ColorAppearance appearance_ = theme::ColorAppearance::light;
        theme::NanTheme theme_view_;
        std::optional<theme::SelectRecipeRule> override_;
        bool system_explicit_ = false;
        std::weak_ptr<scene::OverlayHost> overlay_service_;
        std::unique_ptr<scene::OverlayHandle> portal_handle_;
        std::weak_ptr<scene::NanControl> portal_popup_;
        /// Moves the popup highlight in place; empty while no portal is mounted. Kept
        /// as a callback because the popup type is private to the implementation.
        std::function<void(int)> portal_set_selected_;
        foundation::NanRect portal_anchor_ {};
        foundation::NanSize portal_viewport_ {};
        /// 供后续 set_options() / portal 重建离树选项文本时继承管线与字体上下文。
        std::optional<text::TextPipeline> explicit_text_pipeline_;
        std::optional<text::TextPipeline> default_text_pipeline_;
        text::FontContext* font_context_ = nullptr;
    };
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_SELECT_HPP
