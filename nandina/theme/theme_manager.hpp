/**
 * theme/theme_manager — 命名主题、外观感知主题族、revision 通知与原子 DesignSystem 应用。
 *
 * 目录和 ThemeSelection 是唯一可写主题状态；DesignSystem 是当前方案的组件解析适配快照。
 */

#ifndef NANDINA_EXPERIMENT_THEME_THEME_MANAGER_HPP
#define NANDINA_EXPERIMENT_THEME_THEME_MANAGER_HPP

#include "appearance.hpp"
#include "contrast_diagnostics.hpp"
#include "design_system.hpp"
#include "motion.hpp"
#include "nan_style.hpp"
#include "theme_scheme.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nandina::theme
{
    namespace detail
    {
        struct StyleImport;
    }

    /** Latest platform preference snapshot supplied by the application host. */
    struct SystemPreferences {
        ColorAppearance appearance = ColorAppearance::light;
        bool reduced_motion = false;

        auto operator==(const SystemPreferences&) const -> bool = default;
    };

    /// Dimensions invalidated by a published theme revision (D2 §5.4 / §21).
    /// Identity-only revisions (shared content, same appearance and motion) deliver all flags
    /// false to `on_theme_invalidated`; staged-only catalog/selection updates do not dispatch.
    struct ThemeInvalidation {
        bool appearance = false;
        bool content = false;
        bool motion = false;

        [[nodiscard]] constexpr auto any() const noexcept -> bool {
            return appearance || content || motion;
        }
        [[nodiscard]] constexpr auto visual() const noexcept -> bool {
            return appearance || content;
        }
        friend constexpr auto
        operator==(const ThemeInvalidation&, const ThemeInvalidation&) noexcept -> bool = default;
    };

    class ThemeManager;

    /// Internal publication staging: release deferred effects before notifying subscribers.
    /// Callbacks own their temporary state and remain safe if the observer is disconnected.
    struct ThemeObserverUpdate {
        std::function<void()> commit;
        std::function<void()> notify;
    };

    /** 主题 revision 观察者（SceneTree 实现，按变化维度向挂载节点或动效消费者下发）。 */
    class ThemeObserver {
    public:
        virtual ~ThemeObserver() = default;
        virtual void on_theme_revision_changed(const ThemeManager& manager) = 0;
        /// 按维度收窄的内部通知：默认只把视觉维度（外观或内容/样式/缩放）转发到
        /// on_theme_revision_changed，纯动效变化由动效感知观察者（如 NanSceneTree）覆写处理。
        virtual void
        on_theme_invalidated(const ThemeManager& manager, const ThemeInvalidation invalidation) {
            if (invalidation.visual()) {
                on_theme_revision_changed(manager);
            }
        }
        virtual void on_theme_manager_destroyed(const ThemeManager& manager) noexcept = 0;
        /// Called after all internal observers; all projections stage before any commit/notify.
        /// Projections decide what changed for their own channel (presence, selection,
        /// catalog, change events); equivalent states return an empty update.
        [[nodiscard]] virtual auto prepare_theme_publication(const ThemeManager&)
            -> ThemeObserverUpdate {
            return {};
        }
    };

    /// Synchronous publication rejects reentrant writes before mutation. Delivery continues
    /// after callback failures, then rethrows the first exception without reverting the commit.
    class ThemeManager {
    public:
        ThemeManager();
        ~ThemeManager();

        ThemeManager(const ThemeManager&) = delete;
        auto operator=(const ThemeManager&) -> ThemeManager& = delete;
        ThemeManager(ThemeManager&&) = delete;
        auto operator=(ThemeManager&&) -> ThemeManager& = delete;

        /**
         * @return 当前生效的设计系统快照（已合并 styles.toml 的遗留规则）
         */
        [[nodiscard]] auto design_system() const -> const DesignSystem&;

        /**
         * @return 当前生效快照的共享指针（widget 低价持有，避免整份拷贝）
         */
        [[nodiscard]] auto design_system_shared() const noexcept
            -> std::shared_ptr<const DesignSystem>;

        [[nodiscard]] auto register_scheme(ThemeScheme scheme)
            -> std::expected<void, ThemeCatalogError>;
        [[nodiscard]] auto replace_scheme(ThemeScheme scheme)
            -> std::expected<void, ThemeCatalogError>;
        [[nodiscard]] auto remove_scheme(const ThemeSchemeId& id)
            -> std::expected<void, ThemeCatalogError>;
        [[nodiscard]] auto register_family(ThemeSchemeFamily family)
            -> std::expected<void, ThemeCatalogError>;
        /// 原子注册一个包含亮/暗双方案的主题族（`<id>/light` 与 `<id>/dark`）；
        /// 任一校验或对比度门槛失败时回滚，不留半成品。
        [[nodiscard]] auto register_family_pair(
            ThemeFamilyId id,
            std::string display_name,
            ThemeSchemeContent light,
            ThemeSchemeContent dark
        ) -> std::expected<void, ThemeCatalogError>;
        [[nodiscard]] auto remove_family(const ThemeFamilyId& id)
            -> std::expected<void, ThemeCatalogError>;
        /// Borrowed directory view; entry pointers/references expire on any successful write.
        /// Copy a ThemeScheme or its shared content when retaining it across a write.
        [[nodiscard]] auto catalog() const noexcept -> const ThemeSchemeCatalog&;
        [[nodiscard]] auto select(ThemeSelection selection)
            -> std::expected<void, ThemeSelectionError>;

        /// 切换全局亮暗偏好（`system` / `light` / `dark`），与 `set_motion_preference()` 对称。
        /// 当前若为单方案固定模式，且该方案所属主题族同时具备亮/暗方案，会自动平滑升级为配对模式。
        [[nodiscard]] auto set_appearance_preference(ThemePreference preference)
            -> std::expected<void, ThemeSelectionError>;
        /// 当前选中的亮暗偏好；固定单方案模式返回 `std::nullopt`。
        [[nodiscard]] auto appearance_preference() const noexcept -> std::optional<ThemePreference>;
        /// 在当前有效外观的亮/暗之间一键翻转（内部委托 `set_appearance_preference()`）。
        [[nodiscard]] auto toggle_appearance() -> std::expected<void, ThemeSelectionError>;

        /// 切换主题族（默认保留当前亮/暗/跟随系统偏好，也可显式指定新偏好）。
        [[nodiscard]] auto select_family(
            const ThemeFamilyId& family,
            std::optional<ThemePreference> preference = std::nullopt
        ) -> std::expected<void, ThemeSelectionError>;
        [[nodiscard]] auto select_family(
            BuiltInFamily family,
            std::optional<ThemePreference> preference = std::nullopt
        ) -> std::expected<void, ThemeSelectionError>;
        /// 按完整 `namespace:name` 字符串切换主题族（如 `"nandina:butter"` 或 `"myapp:brand"`）。
        [[nodiscard]] auto select_family(
            std::string_view family_id,
            std::optional<ThemePreference> preference = std::nullopt
        ) -> std::expected<void, ThemeSelectionError>;

        /// 按方案 ID 直接选中单个固定方案（`FixedThemeSelection`）。
        [[nodiscard]] auto select_scheme(const ThemeSchemeId& id)
            -> std::expected<void, ThemeSelectionError>;
        [[nodiscard]] auto select_scheme(std::string_view scheme_id)
            -> std::expected<void, ThemeSelectionError>;

        /// Borrowed committed value, invalidated by a successful write.
        [[nodiscard]] auto selection() const noexcept -> const ThemeSelection&;
        /// Null for explicitly unregistered content; copy the ID to keep it across a write.
        [[nodiscard]] auto active_scheme_id() const noexcept -> const ThemeSchemeId*;
        /// 当前生效方案所属的主题族 ID（匿名方案或未归属家族的独立方案返回 `std::nullopt`）。
        [[nodiscard]] auto active_family_id() const noexcept -> std::optional<ThemeFamilyId>;

        /**
         * Atomically replace the host-supplied platform snapshot.
         * Publishes at most one revision, and only when an effective preference changes.
         */
        void set_system_preferences(SystemPreferences preferences);
        [[nodiscard]] auto system_preferences() const noexcept -> SystemPreferences;
        /// Convenience update for hosts that receive appearance separately.
        void set_system_appearance(ColorAppearance appearance);

        [[nodiscard]] auto theme() const -> const NanTheme&;
        [[nodiscard]] auto appearance() const noexcept -> ColorAppearance;
        [[nodiscard]] auto is_dark() const noexcept -> bool;

        /**
         * Step 3 host entry: apply a user/accessibility text scale on top of the selected scheme.
         *
         * Rebuilds the effective DesignSystem snapshot with the scaled `NanTypeScale` and
         * publishes one theme revision, so mounted widgets re-resolve token/role sizes. The
         * override survives scheme/appearance changes. `max_text_px <= 0` disables the cap;
         * non-finite/non-positive factors reset to 1.0. Explicit `.font_size(px)` stays fixed.
         */
        void set_text_scaling(float text_scale, float max_text_px = 0.0F);
        [[nodiscard]] auto text_scale() const noexcept -> float;
        [[nodiscard]] auto max_text_px() const noexcept -> float;

        void set_motion_preference(MotionPreference preference);
        /// Convenience update for hosts that receive motion separately.
        void set_system_reduced_motion(bool reduced);
        [[nodiscard]] auto motion_preference() const noexcept -> MotionPreference;
        [[nodiscard]] auto reduced_motion() const noexcept -> bool;
        [[nodiscard]] auto revision() const noexcept -> std::uint64_t;

        /// 配置注册/替换/文件导入与未注册快照入口的对比度策略（默认 shadow 报告，不静默豁免）。
        void set_contrast_policy(ThemeContrastPolicy policy);
        [[nodiscard]] auto contrast_policy() const noexcept -> const ThemeContrastPolicy&;
        /// 最近一次已提交的对比度检查入口（register/replace/匿名快照/文件主题导入）中未通过的诊断；
        /// 被门槛拒绝的写入不会修改此列表。
        [[nodiscard]] auto shadow_contrast_diagnostics() const noexcept
            -> std::span<const ContrastDiagnostic>;

        void add_observer(ThemeObserver& observer);
        void remove_observer(ThemeObserver& observer) noexcept;

    protected:
        /// 通知/销毁期间拒绝修改；测试兼容层（theme_test::Manager）的写入口复用此守卫。
        void require_idle() const;

    private:
        friend struct detail::StyleImport;
        struct ObserverState;
        [[nodiscard]] auto evaluate_scheme_contrast(
            const ThemeSchemeContent& content,
            ColorAppearance appearance,
            std::optional<ThemeSchemeId> scheme
        ) const -> std::expected<std::vector<ContrastDiagnostic>, ThemeCatalogError>;
        void publish_revision(ThemeInvalidation invalidation);
        /// Staged-only publication: selection or catalog changed while the effective theme
        /// did not. No revision bump and no internal invalidation broadcast.
        void publish_staged();
        void publish_publication(std::optional<ThemeInvalidation> invalidation);
        void commit_catalog(
            ThemeSchemeCatalog catalog,
            bool motion_changed = false,
            std::optional<SystemPreferences> host = std::nullopt,
            std::shared_ptr<const NanStyle> style = {}
        );

        ThemeSchemeCatalog catalog_;
        std::shared_ptr<const ThemeSchemeContent> active_content_;
        std::optional<ThemeSchemeId> active_id_;
        ColorAppearance active_appearance_ = ColorAppearance::light;
        MotionPreference motion_preference_ = MotionPreference::system;
        SystemPreferences system_preferences_;
        std::shared_ptr<const NanStyle> style_ = default_style();
        std::shared_ptr<const DesignSystem> system_;
        std::shared_ptr<const DesignSystem> effective_;
        NanTheme theme_view_;
        float text_scale_ = 1.0F;
        float max_text_px_ = 0.0F;
        ThemeContrastPolicy contrast_policy_ {};
        std::vector<ContrastDiagnostic> shadow_contrast_diagnostics_;
        std::shared_ptr<ObserverState> observers_;
        std::uint64_t revision_ = 1;
    };

} // namespace nandina::theme

#endif // NANDINA_EXPERIMENT_THEME_THEME_MANAGER_HPP
