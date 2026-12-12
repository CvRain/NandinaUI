//
// widget/tooltip - hover-triggered floating hint over a trigger control.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_TOOLTIP_HPP
#define NANDINA_EXPERIMENT_WIDGET_TOOLTIP_HPP

#include "../scene/control.hpp"
#include "../theme/design_system.hpp"
#include "primitives/text.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace nandina::scene
{
    class OverlayHandle;
    class OverlayHost;
} // namespace nandina::scene

namespace nandina::widget
{
    namespace internal
    {
        struct AnchoredPositionOptions;
    } // namespace internal

    template<typename Component>
    struct ComponentTraits;

    class Tooltip: public scene::NanControl {
    public:
        enum class Placement {
            top,
            bottom,
            left,
            right,
        };

        explicit Tooltip(
            std::string text,
            std::shared_ptr<scene::NanControl> trigger = nullptr,
            theme::NanTheme theme = theme::default_theme()
        );
        ~Tooltip();

        [[nodiscard]] static auto create(
            std::string text,
            std::shared_ptr<scene::NanControl> trigger = nullptr,
            theme::NanTheme theme = theme::default_theme()
        ) -> std::shared_ptr<Tooltip>;

        void set_text(std::string text);
        [[nodiscard]] auto text() const -> std::string_view;
        /// 替换触发控件（单子；空指针仅允许作为内部状态，公开接口拒绝）。
        auto set_trigger(std::shared_ptr<scene::NanControl> trigger) -> Tooltip&;
        void set_placement(Placement placement);
        [[nodiscard]] auto placement() const -> Placement;
        /// 气泡外宽上限（含水平内边距），0 为不限宽并保持单行。
        auto set_bubble_max_width(float width) -> Tooltip&;
        [[nodiscard]] auto bubble_max_width() const -> float;
        /// 限宽时的行数上限，默认 1，0 为不限行数。
        void set_max_lines(int lines);
        [[nodiscard]] auto max_lines() const -> int;
        /// 悬停多久后显示（秒，≥0）。
        void set_delay(float seconds);
        [[nodiscard]] auto delay() const -> float;

        [[nodiscard]] auto visible() const -> bool;
        void show();
        void hide();

        /// 高级接口：以完整 NanTheme 覆盖控件主题（不再跟随系统切换）。
        void set_theme(theme::NanTheme theme);
        [[nodiscard]] auto theme_ref() const -> const theme::NanTheme&;
        void set_override(theme::TooltipRecipeRule rule);
        [[nodiscard]] auto resolved_style() const -> theme::ResolvedTooltipStyle;

        void set_text_pipeline(text::TextPipeline pipeline);
        void apply_default_text_pipeline(const text::TextPipeline& pipeline) override;
        void apply_font_context(text::FontContext& context) override;
        void on_style_context_changed(const theme::ResolvedStyleContext& context) override;
        void on_theme_changed(const theme::ThemeManager& manager) override;

        auto on_input_capture(scene::InputEvent& event) -> bool override;
        auto on_input(scene::InputEvent& event) -> bool override;
        void on_process(float dt) override;
        auto on_draw(render::DrawContext& context) -> void override;
        void on_exit_tree() override;

    protected:
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;
        auto on_layout() -> void override;
        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override;

    private:
        friend struct ComponentTraits<Tooltip>;

        /// Internal: bind the owning window's overlay portal. Called by
        /// `ComponentTraits<Tooltip>` so page authors never create an OverlayHost.
        void set_overlay_service(scene::OverlayHost* host) noexcept;

        /// Nearest usable overlay portal: the injected window service, otherwise the
        /// closest ancestor OverlayHost (covers `Tooltip::create()` built tooltips).
        [[nodiscard]] auto resolve_overlay_host() -> std::shared_ptr<scene::OverlayHost>;

        /// Create, reposition or drop the portal bubble to match `visible_`.
        void sync_portal();
        /// Rebuild the bubble after text/theme changes while it is on screen.
        void refresh_portal();
        void close_portal();
        [[nodiscard]] auto placement_options() const -> internal::AnchoredPositionOptions;

        /// Resolve the label style from the theme and style context, apply it to the
        /// detached text and return it so the portal bubble can render identically.
        auto apply_text_style() -> text::TextStyle;

        primitives::Text text_;
        std::weak_ptr<scene::NanControl> trigger_;
        Placement placement_ = Placement::top;
        float bubble_max_width_ = 0.0F;
        int max_lines_ = 1;
        float delay_ = 0.4F;
        float hover_time_ = 0.0F;
        bool hovered_ = false;
        /// 焦点落在触发控件（或其后代）上（用于 Escape 守卫）。
        bool focus_within_ = false;
        /// 当前焦点来自键盘/程序化导航（非指针点击）；与 `hovered_` 组合成可见条件。
        bool keyboard_focus_ = false;
        /// Escape 显式关闭后置位：焦点/悬停未重新进入前不再自动弹出。
        bool suppressed_ = false;
        bool visible_ = false;
        /// 解析用的设计系统快照（树内 = ThemeManager 的有效快照；detached = 回退）。
        std::shared_ptr<const theme::DesignSystem> system_;
        theme::ColorAppearance appearance_ = theme::ColorAppearance::light;
        theme::NanTheme theme_view_;
        std::optional<theme::TooltipRecipeRule> override_;
        bool system_explicit_ = false;
        /// Window-owned portal injected by `ComponentTraits<Tooltip>`. A weak
        /// reference also makes detached/manual contexts safe when their host dies.
        std::weak_ptr<scene::OverlayHost> overlay_service_;
        std::unique_ptr<scene::OverlayHandle> portal_handle_;
        std::weak_ptr<scene::NanControl> portal_bubble_;
        /// Last anchor / viewport / placement the bubble was positioned against.
        /// Repositioning is skipped while all three are unchanged, so a visible
        /// tooltip neither re-shapes its text nor re-runs the positioner every frame.
        /// The placement must be part of the key: `set_placement()` only changes it.
        foundation::NanRect portal_anchor_ {};
        foundation::NanSize portal_viewport_ {};
        Placement portal_placement_ = Placement::top;
    };
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_TOOLTIP_HPP
