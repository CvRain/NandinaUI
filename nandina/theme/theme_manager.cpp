/**
 * theme/theme_manager — stage catalog and selection changes, then publish one resolved snapshot.
 * Scheme content is the source of truth; DesignSystem adapts one palette for existing widgets.
 * Host appearance, motion and optional style overlays are committed before observers run.
 */

#include "theme_manager.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

namespace nandina::theme
{
    struct ThemeManager::ObserverState {
        struct Entry {
            ThemeObserver* observer;
        };
        ThemeManager* manager = nullptr;
        bool publishing = false;
        std::vector<std::shared_ptr<Entry>> entries;
    };

    namespace
    {
        /** 遗留 ButtonStyleRule → 配方规则（字段槽位映射）。 */
        [[nodiscard]] auto to_recipe_rule(const ButtonStyleRule& legacy) -> ButtonRecipeRule {
            ButtonRecipeRule rule;
            rule.selector = legacy.selector;
            rule.container_fill = legacy.background;
            rule.container_border = legacy.border_color;
            rule.container_border_width = legacy.border_width;
            rule.container_radius = legacy.radius;
            rule.label_color = legacy.foreground;
            rule.label_font_size = legacy.font_size;
            rule.focus_ring_color = legacy.focus_ring_color;
            rule.focus_ring_width = legacy.focus_ring_width;
            rule.metrics_height = legacy.height;
            rule.metrics_padding_x = legacy.padding_x;
            return rule;
        }

        /** 遗留 TextFieldStyleRule → 配方规则（字段槽位映射）。 */
        [[nodiscard]] auto to_recipe_rule(const TextFieldStyleRule& legacy) -> TextFieldRecipeRule {
            TextFieldRecipeRule rule;
            rule.state = legacy.state;
            rule.container_fill = legacy.background;
            rule.container_border = legacy.border_color;
            rule.container_border_width = legacy.border_width;
            rule.container_radius = legacy.radius;
            rule.value_color = legacy.foreground;
            rule.placeholder_color = legacy.placeholder;
            rule.selection_color = legacy.selection;
            rule.focus_ring_color = legacy.focus_ring_color;
            rule.focus_ring_width = legacy.focus_ring_width;
            rule.font_size = legacy.font_size;
            rule.metrics_height = legacy.height;
            rule.metrics_padding_x = legacy.padding_x;
            return rule;
        }

        /**
         * 把 styles.toml 遗留 `[[styles.*]]` 规则合并进 DesignSystem 拷贝，生成「有效快照」。
         */
        [[nodiscard]] auto merge_style(
            const std::shared_ptr<const DesignSystem>& system,
            const std::shared_ptr<const NanStyle>& style
        ) -> std::shared_ptr<const DesignSystem> {
            auto merged = std::make_shared<DesignSystem>(*system);
            for (const auto& legacy: style->button_rules()) {
                merged->components.button.rules.push_back(to_recipe_rule(legacy));
            }
            for (const auto& legacy: style->text_field_rules()) {
                merged->components.text_field.rules.push_back(to_recipe_rule(legacy));
            }
            return merged;
        }

        [[nodiscard]] auto sanitized_text_scale(const float value) noexcept -> float {
            return std::isfinite(value) && value > 0.0F ? value : 1.0F;
        }

        [[nodiscard]] auto sanitized_text_cap(const float value) noexcept -> float {
            return std::isfinite(value) && value > 0.0F ? value : 0.0F;
        }

        /// Copy a design system and apply the runtime text scaling override to its type scale.
        [[nodiscard]] auto
        scaled_system(const DesignSystem& base, const float text_scale, const float max_text_px)
            -> std::shared_ptr<const DesignSystem> {
            auto system = std::make_shared<DesignSystem>(base);
            system->tokens.typography.scale.text_scale = text_scale;
            system->tokens.typography.scale.max_text_px = max_text_px;
            return system;
        }

        template<typename Predicate>
        [[nodiscard]] auto join_contrast_diagnostics(
            const std::span<const ContrastDiagnostic> diagnostics,
            Predicate&& include
        ) -> std::string {
            std::string joined;
            for (const auto& diagnostic: diagnostics) {
                if (!include(diagnostic)) {
                    continue;
                }
                if (!joined.empty()) {
                    joined += "; ";
                }
                joined += describe(diagnostic);
            }
            return joined;
        }
    } // namespace

    ThemeManager::ThemeManager(): observers_(std::make_shared<ObserverState>()) {
        observers_->manager = this;
        const auto& system = *default_design_system_shared();
        const auto light = ThemeSchemeId::parse("nandina:default/light").value();
        const auto dark = ThemeSchemeId::parse("nandina:default/dark").value();
        const auto family = ThemeFamilyId::parse("nandina:default").value();
        (void)catalog_.register_family({family, "Nandina Default"});
        (void)catalog_.register_scheme(
            {light,
             "Nandina Light",
             ColorAppearance::light,
             family,
             std::make_shared<const ThemeSchemeContent>(
                 ThemeSchemeContent::from(system, ColorAppearance::light)
             )}
        );
        (void)catalog_.register_scheme(
            {dark,
             "Nandina Dark",
             ColorAppearance::dark,
             family,
             std::make_shared<const ThemeSchemeContent>(
                 ThemeSchemeContent::from(system, ColorAppearance::dark)
             )}
        );
        (void)catalog_.select(
            AppearanceThemeSelection {light, dark, ThemePreference::system},
            system_preferences_.appearance
        );
        active_id_ = light;
        active_content_ = catalog_.active()->content;
        system_ = scaled_system(active_content_->design_system(), text_scale_, max_text_px_);
        effective_ = merge_style(system_, style_);
        theme_view_ = NanTheme {system_->tokens, active_content_->palette};
    }

    ThemeManager::~ThemeManager() {
        const auto observers = observers_;
        observers->manager = nullptr;
        const auto snapshot = observers->entries;
        for (const auto& entry: snapshot) {
            if (auto* observer = std::exchange(entry->observer, nullptr)) {
                observer->on_theme_manager_destroyed(*this);
            }
        }
        observers->entries.clear();
    }

    void ThemeManager::require_idle() const {
        if (observers_->publishing || observers_->manager == nullptr) {
            throw std::logic_error("ThemeManager cannot be changed during theme notification");
        }
    }

    auto ThemeManager::evaluate_scheme_contrast(
        const ThemeSchemeContent& content,
        const ColorAppearance appearance,
        const std::optional<ThemeSchemeId> scheme
    ) const -> std::expected<std::vector<ContrastDiagnostic>, ThemeCatalogError> {
        if (contrast_policy_.mode == ThemeContrastMode::off) {
            return std::vector<ContrastDiagnostic> {};
        }
        auto all = evaluate_contrast(
            content,
            appearance,
            contrast_policy_.profile,
            scheme,
            contrast_policy_.config
        );
        if ((contrast_policy_.mode == ThemeContrastMode::enforce
             || contrast_policy_.mode == ThemeContrastMode::strict)
            && has_required_contrast_failure(all, contrast_policy_.exemptions))
        {
            return std::unexpected(
                ThemeCatalogError {
                    .kind = ThemeCatalogErrorKind::contrast_failed,
                    .scheme = scheme,
                    .detail =
                        join_contrast_diagnostics(all, [this](const ContrastDiagnostic& entry) {
                            return entry.required && entry.status == ContrastStatus::failed
                                && !is_contrast_diagnostic_exempt(
                                       entry,
                                       contrast_policy_.exemptions
                                );
                        }),
                }
            );
        }
        if (contrast_policy_.mode == ThemeContrastMode::strict
            && has_insufficient_contrast_context(all, contrast_policy_.exemptions))
        {
            return std::unexpected(
                ThemeCatalogError {
                    .kind = ThemeCatalogErrorKind::insufficient_contrast_context,
                    .scheme = scheme,
                    .detail =
                        join_contrast_diagnostics(all, [this](const ContrastDiagnostic& entry) {
                            return entry.status == ContrastStatus::insufficient_context
                                && !is_contrast_diagnostic_exempt(
                                       entry,
                                       contrast_policy_.exemptions
                                );
                        }),
                }
            );
        }
        std::vector<ContrastDiagnostic> non_passing;
        for (auto& diagnostic: all) {
            if (diagnostic.status != ContrastStatus::passed) {
                non_passing.push_back(std::move(diagnostic));
            }
        }
        return non_passing;
    }

    void ThemeManager::commit_catalog(
        ThemeSchemeCatalog catalog,
        const bool motion_changed,
        const std::optional<SystemPreferences> host,
        std::shared_ptr<const NanStyle> style
    ) {
        const auto* current = catalog.active();
        auto next_id = current ? std::optional(current->id) : std::nullopt;
        const auto next_content = current
            ? current->content
            : std::get<UnregisteredThemeSource>(
                  std::get<FixedThemeSelection>(*catalog.selection()).source
              )
                  .content;
        const auto next_appearance = catalog.active_appearance();
        const bool selection_changed = catalog.selection() != catalog_.selection();
        const bool catalog_changed = catalog.version() != catalog_.version();
        if (!style) {
            style = style_;
        }
        const bool content_changed = active_content_ != next_content;
        const bool identity_changed = active_id_ != next_id;
        const bool appearance_changed = active_appearance_ != next_appearance;
        const bool style_changed = style_ != style;
        // All allocation and resolution finish before the live selection or content is changed.
        auto system = system_;
        auto effective = effective_;
        auto view = theme_view_;
        if (content_changed) {
            system = scaled_system(next_content->design_system(), text_scale_, max_text_px_);
            view = NanTheme {system->tokens, next_content->palette};
        }
        if (content_changed || style_changed) {
            effective = merge_style(system, style);
        }
        if (host) {
            system_preferences_ = *host;
        }
        catalog_ = std::move(catalog);
        active_content_ = next_content;
        active_id_ = std::move(next_id);
        active_appearance_ = next_appearance;
        system_ = std::move(system);
        effective_ = std::move(effective);
        style_ = std::move(style);
        theme_view_ = std::move(view);
        const ThemeInvalidation invalidation {
            .appearance = appearance_changed,
            .content = content_changed || style_changed,
            .motion = motion_changed,
        };
        if (identity_changed || invalidation.any()) {
            publish_revision(invalidation);
        }
        else if (selection_changed || catalog_changed) {
            // Settings UIs and dynamic catalogs observe selection/directory changes even when
            // the effective theme does not change; components are not invalidated.
            publish_staged();
        }
    }

    auto ThemeManager::register_scheme(ThemeScheme scheme)
        -> std::expected<void, ThemeCatalogError> {
        require_idle();
        const auto scheme_id = scheme.id;
        const auto appearance = scheme.appearance;
        const auto content = scheme.content;
        auto staged = catalog_;
        auto result = staged.register_scheme(std::move(scheme));
        if (!result) {
            return result;
        }
        auto check = evaluate_scheme_contrast(*content, appearance, scheme_id);
        if (!check) {
            return std::unexpected(std::move(check.error()));
        }
        shadow_contrast_diagnostics_ = std::move(*check);
        commit_catalog(std::move(staged));
        return result;
    }
    auto ThemeManager::replace_scheme(ThemeScheme scheme)
        -> std::expected<void, ThemeCatalogError> {
        require_idle();
        const auto scheme_id = scheme.id;
        const auto appearance = scheme.appearance;
        const auto content = scheme.content;
        auto staged = catalog_;
        auto result = staged.replace_scheme(std::move(scheme));
        if (!result) {
            return result;
        }
        auto check = evaluate_scheme_contrast(*content, appearance, scheme_id);
        if (!check) {
            return std::unexpected(std::move(check.error()));
        }
        shadow_contrast_diagnostics_ = std::move(*check);
        commit_catalog(std::move(staged));
        return result;
    }
    auto ThemeManager::remove_scheme(const ThemeSchemeId& id)
        -> std::expected<void, ThemeCatalogError> {
        require_idle();
        auto staged = catalog_;
        auto result = staged.remove_scheme(id);
        if (result) {
            commit_catalog(std::move(staged));
        }
        return result;
    }
    auto ThemeManager::register_family(ThemeSchemeFamily family)
        -> std::expected<void, ThemeCatalogError> {
        require_idle();
        auto staged = catalog_;
        auto result = staged.register_family(std::move(family));
        if (result) {
            commit_catalog(std::move(staged));
        }
        return result;
    }
    auto ThemeManager::register_family_pair(
        ThemeFamilyId id,
        std::string display_name,
        ThemeSchemeContent light,
        ThemeSchemeContent dark
    ) -> std::expected<void, ThemeCatalogError> {
        require_idle();
        if (!id.valid()) {
            return std::unexpected(
                ThemeCatalogError {
                    .kind = ThemeCatalogErrorKind::invalid_family_id,
                    .family = id,
                }
            );
        }
        const auto light_id = ThemeSchemeId::parse(std::string(id.text()) + "/light");
        const auto dark_id = ThemeSchemeId::parse(std::string(id.text()) + "/dark");
        if (!light_id || !dark_id) {
            return std::unexpected(
                ThemeCatalogError {
                    .kind = ThemeCatalogErrorKind::invalid_scheme_id,
                    .family = id,
                }
            );
        }
        auto staged = catalog_;
        if (auto res = staged.register_family({id, display_name}); !res) {
            return res;
        }
        auto light_content = std::make_shared<const ThemeSchemeContent>(std::move(light));
        auto dark_content = std::make_shared<const ThemeSchemeContent>(std::move(dark));
        const auto light_label =
            display_name.empty() ? std::string(light_id->text()) : display_name + " Light";
        const auto dark_label =
            display_name.empty() ? std::string(dark_id->text()) : display_name + " Dark";
        if (auto res = staged.register_scheme(
                {*light_id, light_label, ColorAppearance::light, id, light_content}
            );
            !res)
        {
            return res;
        }
        if (auto res = staged.register_scheme(
                {*dark_id, dark_label, ColorAppearance::dark, id, dark_content}
            );
            !res)
        {
            return res;
        }
        auto light_check =
            evaluate_scheme_contrast(*light_content, ColorAppearance::light, *light_id);
        if (!light_check) {
            return std::unexpected(std::move(light_check.error()));
        }
        auto dark_check = evaluate_scheme_contrast(*dark_content, ColorAppearance::dark, *dark_id);
        if (!dark_check) {
            return std::unexpected(std::move(dark_check.error()));
        }
        shadow_contrast_diagnostics_ = std::move(*light_check);
        shadow_contrast_diagnostics_.insert(
            shadow_contrast_diagnostics_.end(),
            std::make_move_iterator(dark_check->begin()),
            std::make_move_iterator(dark_check->end())
        );
        commit_catalog(std::move(staged));
        return {};
    }
    auto ThemeManager::remove_family(const ThemeFamilyId& id)
        -> std::expected<void, ThemeCatalogError> {
        require_idle();
        auto staged = catalog_;
        auto result = staged.remove_family(id);
        if (result) {
            commit_catalog(std::move(staged));
        }
        return result;
    }
    auto ThemeManager::catalog() const noexcept -> const ThemeSchemeCatalog& {
        return catalog_;
    }
    auto ThemeManager::selection() const noexcept -> const ThemeSelection& {
        return *catalog_.selection();
    }
    auto ThemeManager::active_scheme_id() const noexcept -> const ThemeSchemeId* {
        return active_id_ ? &*active_id_ : nullptr;
    }
    auto ThemeManager::active_family_id() const noexcept -> std::optional<ThemeFamilyId> {
        if (!active_id_) {
            return std::nullopt;
        }
        if (const auto* active = catalog_.find(*active_id_); active != nullptr) {
            return active->family;
        }
        return std::nullopt;
    }
    auto ThemeManager::appearance_preference() const noexcept -> std::optional<ThemePreference> {
        if (const auto* pair = std::get_if<AppearanceThemeSelection>(&selection())) {
            return pair->preference;
        }
        return std::nullopt;
    }
    auto ThemeManager::is_dark() const noexcept -> bool {
        return active_appearance_ == ColorAppearance::dark;
    }
    auto ThemeManager::set_appearance_preference(const ThemePreference preference)
        -> std::expected<void, ThemeSelectionError> {
        require_idle();
        if (const auto* pair = std::get_if<AppearanceThemeSelection>(&selection())) {
            auto next = *pair;
            next.preference = preference;
            return select(std::move(next));
        }
        if (const auto family = active_family_id()) {
            if (const auto pair = catalog_.family_pair(*family)) {
                return select(
                    AppearanceThemeSelection {
                        .light = pair->light,
                        .dark = pair->dark,
                        .preference = preference,
                    }
                );
            }
        }
        return std::unexpected(
            ThemeSelectionError {
                .kind = ThemeSelectionErrorKind::not_appearance_paired,
                .id = active_id_.value_or(ThemeSchemeId {}),
            }
        );
    }
    auto ThemeManager::toggle_appearance() -> std::expected<void, ThemeSelectionError> {
        return set_appearance_preference(
            is_dark() ? ThemePreference::light : ThemePreference::dark
        );
    }
    auto ThemeManager::select_family(
        const ThemeFamilyId& family,
        const std::optional<ThemePreference> preference
    ) -> std::expected<void, ThemeSelectionError> {
        require_idle();
        if (!family.valid()) {
            return std::unexpected(
                ThemeSelectionError {
                    .kind = ThemeSelectionErrorKind::invalid_id,
                    .detail = "empty family id",
                    .family = family,
                }
            );
        }
        if (!catalog_.contains_family(family)) {
            return std::unexpected(
                ThemeSelectionError {
                    .kind = ThemeSelectionErrorKind::unknown_family,
                    .family = family,
                }
            );
        }
        const auto pair = catalog_.family_pair(family);
        if (!pair) {
            return std::unexpected(
                ThemeSelectionError {
                    .kind = ThemeSelectionErrorKind::incomplete_family,
                    .family = family,
                }
            );
        }
        const auto resolved_pref =
            preference.value_or(appearance_preference().value_or(ThemePreference::system));
        return select(
            AppearanceThemeSelection {
                .light = pair->light,
                .dark = pair->dark,
                .preference = resolved_pref,
            }
        );
    }
    auto ThemeManager::select_family(
        const BuiltInFamily family,
        const std::optional<ThemePreference> preference
    ) -> std::expected<void, ThemeSelectionError> {
        return select_family(builtin_family_id(family), preference);
    }
    auto ThemeManager::select_family(
        const std::string_view family_id,
        const std::optional<ThemePreference> preference
    ) -> std::expected<void, ThemeSelectionError> {
        require_idle();
        const auto parsed = ThemeFamilyId::parse(family_id);
        if (!parsed) {
            return std::unexpected(
                ThemeSelectionError {
                    .kind = ThemeSelectionErrorKind::invalid_id,
                    .detail = describe(parsed.error()),
                }
            );
        }
        return select_family(*parsed, preference);
    }
    auto ThemeManager::select_scheme(const ThemeSchemeId& id)
        -> std::expected<void, ThemeSelectionError> {
        return select(FixedThemeSelection {id});
    }
    auto ThemeManager::select_scheme(const std::string_view scheme_id)
        -> std::expected<void, ThemeSelectionError> {
        require_idle();
        const auto parsed = ThemeSchemeId::parse(scheme_id);
        if (!parsed) {
            return std::unexpected(
                ThemeSelectionError {
                    .kind = ThemeSelectionErrorKind::invalid_id,
                    .detail = describe(parsed.error()),
                }
            );
        }
        return select(FixedThemeSelection {*parsed});
    }
    auto ThemeManager::select(ThemeSelection selection)
        -> std::expected<void, ThemeSelectionError> {
        require_idle();
        std::optional<UnregisteredThemeSource> anonymous_source;
        if (const auto* fixed = std::get_if<FixedThemeSelection>(&selection)) {
            if (const auto* unregistered = std::get_if<UnregisteredThemeSource>(&fixed->source)) {
                anonymous_source = *unregistered;
            }
        }
        auto staged = catalog_;
        auto result = staged.select(std::move(selection), system_preferences_.appearance);
        if (!result) {
            return result;
        }
        if (anonymous_source) {
            auto check = evaluate_scheme_contrast(
                *anonymous_source->content,
                anonymous_source->appearance,
                std::nullopt
            );
            if (!check) {
                const auto kind =
                    check.error().kind == ThemeCatalogErrorKind::insufficient_contrast_context
                    ? ThemeSelectionErrorKind::insufficient_contrast_context
                    : ThemeSelectionErrorKind::contrast_failed;
                return std::unexpected(
                    ThemeSelectionError {
                        .kind = kind,
                        .id = {},
                        .detail = std::move(check.error().detail),
                    }
                );
            }
            shadow_contrast_diagnostics_ = std::move(*check);
        }
        commit_catalog(std::move(staged));
        return result;
    }
    auto ThemeManager::design_system() const -> const DesignSystem& {
        return *effective_;
    }
    auto ThemeManager::design_system_shared() const noexcept
        -> std::shared_ptr<const DesignSystem> {
        return effective_;
    }
    auto ThemeManager::theme() const -> const NanTheme& {
        return theme_view_;
    }
    auto ThemeManager::appearance() const noexcept -> ColorAppearance {
        return active_appearance_;
    }

    void ThemeManager::set_system_preferences(const SystemPreferences preferences) {
        require_idle();
        if (system_preferences_ == preferences) {
            return;
        }
        auto staged = catalog_;
        const auto selected = staged.select(selection(), preferences.appearance);
        if (!selected) {
            throw std::logic_error("Invalid committed theme selection");
        }
        const bool motion_changed = reduced_motion()
            != resolve_reduced_motion(motion_preference_, preferences.reduced_motion);
        commit_catalog(std::move(staged), motion_changed, preferences);
    }
    auto ThemeManager::system_preferences() const noexcept -> SystemPreferences {
        return system_preferences_;
    }
    void ThemeManager::set_system_appearance(const ColorAppearance appearance) {
        require_idle();
        auto preferences = system_preferences_;
        preferences.appearance = appearance;
        set_system_preferences(preferences);
    }
    void ThemeManager::set_text_scaling(const float text_scale, const float max_text_px) {
        require_idle();
        const float next_scale = sanitized_text_scale(text_scale);
        const float next_cap = sanitized_text_cap(max_text_px);
        if (next_scale == text_scale_ && next_cap == max_text_px_) {
            return;
        }
        text_scale_ = next_scale;
        max_text_px_ = next_cap;
        system_ = scaled_system(active_content_->design_system(), text_scale_, max_text_px_);
        effective_ = merge_style(system_, style_);
        theme_view_ = NanTheme {system_->tokens, active_content_->palette};
        publish_revision(ThemeInvalidation {.content = true});
    }
    auto ThemeManager::text_scale() const noexcept -> float {
        return text_scale_;
    }
    auto ThemeManager::max_text_px() const noexcept -> float {
        return max_text_px_;
    }
    void ThemeManager::set_motion_preference(const MotionPreference preference) {
        require_idle();
        const bool previous = reduced_motion();
        motion_preference_ = preference;
        if (reduced_motion() != previous) {
            publish_revision(ThemeInvalidation {.motion = true});
        }
    }
    void ThemeManager::set_system_reduced_motion(const bool reduced) {
        require_idle();
        auto preferences = system_preferences_;
        preferences.reduced_motion = reduced;
        set_system_preferences(preferences);
    }
    auto ThemeManager::motion_preference() const noexcept -> MotionPreference {
        return motion_preference_;
    }
    auto ThemeManager::reduced_motion() const noexcept -> bool {
        return resolve_reduced_motion(motion_preference_, system_preferences_.reduced_motion);
    }
    auto ThemeManager::revision() const noexcept -> std::uint64_t {
        return revision_;
    }
    void ThemeManager::set_contrast_policy(ThemeContrastPolicy policy) {
        require_idle();
        contrast_policy_ = std::move(policy);
    }

    auto ThemeManager::contrast_policy() const noexcept -> const ThemeContrastPolicy& {
        return contrast_policy_;
    }

    auto ThemeManager::shadow_contrast_diagnostics() const noexcept
        -> std::span<const ContrastDiagnostic> {
        return shadow_contrast_diagnostics_;
    }

    void ThemeManager::add_observer(ThemeObserver& observer) {
        if (observers_->manager == nullptr) {
            throw std::logic_error("Cannot observe a destroyed ThemeManager");
        }
        const auto found =
            std::ranges::find_if(observers_->entries, [&observer](const auto& entry) {
                return entry->observer == &observer;
            });
        if (found == observers_->entries.end()) {
            observers_->entries.push_back(std::make_shared<ObserverState::Entry>(&observer));
        }
    }

    void ThemeManager::remove_observer(ThemeObserver& observer) noexcept {
        for (const auto& entry: observers_->entries) {
            if (entry->observer == &observer) {
                entry->observer = nullptr;
            }
        }
        std::erase_if(observers_->entries, [](const auto& entry) {
            return entry->observer == nullptr;
        });
    }

    void ThemeManager::publish_revision(const ThemeInvalidation invalidation) {
        ++revision_;
        publish_publication(invalidation);
    }

    void ThemeManager::publish_staged() {
        publish_publication(std::nullopt);
    }

    void ThemeManager::publish_publication(const std::optional<ThemeInvalidation> invalidation) {
        const auto observers = observers_;
        struct PublishingGuard {
            std::shared_ptr<ObserverState> state;
            ~PublishingGuard() {
                state->publishing = false;
            }
        } guard {observers};
        observers->publishing = true;
        const auto snapshot = observers->entries;
        std::exception_ptr failure;
        const auto deliver = [&failure](const auto& callback) {
            try {
                callback();
            }
            catch (...) {
                if (!failure) {
                    failure = std::current_exception();
                }
            }
        };
        if (invalidation.has_value()) {
            for (const auto& entry: snapshot) {
                if (entry->observer && observers->manager) {
                    deliver([&] {
                        entry->observer->on_theme_invalidated(*observers->manager, *invalidation);
                    });
                }
            }
        }
        std::vector<ThemeObserverUpdate> updates;
        for (const auto& entry: snapshot) {
            if (entry->observer && observers->manager) {
                deliver([&] {
                    updates.push_back(
                        entry->observer->prepare_theme_publication(*observers->manager)
                    );
                });
            }
        }
        // All projections are staged before effects or application subscriptions run.
        // Owned callbacks keep their staging state alive even if a scope is removed.
        for (const auto& update: updates) {
            if (update.commit) {
                deliver(update.commit);
            }
        }
        for (const auto& update: updates) {
            if (update.notify) {
                deliver(update.notify);
            }
        }
        if (failure) {
            std::rethrow_exception(failure);
        }
    }

} // namespace nandina::theme
