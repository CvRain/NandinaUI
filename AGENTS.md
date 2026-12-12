# Repository Guidelines

> Fast orientation for AI assistants. Authoritative engineering contracts live in `docs/engineering/`
> (start at `README.md`, `development_roadmap.md`, `development_loop.md`, `coding_conventions.md`);
> `docs/references/` is reserved for hand-written, human-friendly developer reference docs.
> Source and gate output override stale prose.

## Project Overview

NandinaUI is a C++26 native desktop GUI framework built with Meson. It provides a retained-mode
scene tree, a signal-based reactive layer, a declarative builder DSL, themes/design tokens, text
shaping (FreeType + HarfBuzz + FriBidi), resource packaging (`nanres`), and a Router/Page
application shell. Version `0.1.0-alpha.1`.

- Formally supported: **Linux desktop source integration** (X11/Wayland, SDL3 backend).
- Experimental: Windows (MSYS2 UCRT64). Unsupported: macOS.
- Not a Node/Bun project; there is no JavaScript runtime or package manager.

### Current milestone state (2026-12-07)

- **Phase state**: P1/P2 closed; P3 body delivered (P3.3b2b platform IME / standalone Xorg /
  Windows candidate-window acceptance still open); P4 core delivered; **active mainline is now
  the v1.0 convergence roadmap** (`docs/engineering/development_roadmap.md`: Stage 0 slimming &
  docs reorg done → Stage 1 three pre-1.0 freeze batches → Stage 2 showcase rewrite & golden
  recapture → Stage 3 human docs & `NandinaExample`/`NandinaExtension` → Stage 4 platform
  acceptance & `1.0.0`). Authoritative per-batch status, contracts and evidence live in
  `docs/engineering/` — start at `development_roadmap.md`, `project_status.md`,
  `component_roadmap.md`; `stories/` keeps root-cause narratives.
- **Data-view contract (§9 v3.1, `data_components_and_virtualization.md`)**: non-template
  `DataTable` / `ListView` / `TreeView` over `IRowModel` + `DataTableColumn` +
  `IItemDelegate` + explicit selection; `ForEach` stays as the declarative full-list region.
  Batches 1A–6 committed (`VirtualListView` retired; `TreeView` v1 with `ITreeModel`, view-owned
  expansion, uniform-row virtualization, `SelectionModel<RowId>`, framework-drawn expander; §10).
  Author-ergonomics sub-batch 1 committed (9 headers promoted from `widget/internal/` to
  `widget/`, themed `TextItemDelegate` selection/current-cell painting, owner-release-safe
  `DataTable` `selection_changed`/`sort_changed`, `ComponentTraits` + catalog entries; §11).
- **Disclosure, DSL, overlay & layout batches committed**:
  - **Batch 7 (Accordion)**: composes `Collapsible` sections (`disclosure_components.md` §7),
    single/multiple open state, Up/Down/Home/End roaming, transactional `set_sections`.
  - **Layout DSL shorthand sub-batch 2**: `ui.wrap()` / `authoring::wrap()`, multi- and
    single-child factory shorthands, `child()` accessors on `Padding`/`Surface`/`Center`/
    `Expanded`/`FlexItem`, `fill` vs `Expanded` notes (`authoring_dsl_and_content_measurement.md`
    §§7, 19).
  - **Batch 8 (Sheet v1)**: edge-docked modal drawer (`SheetSide`, `OverlayHost`/`DismissLayer`/
    `FocusScope`/`DialogRecipe`, header/content/footer slots, `set_extent`, owner-release-safe
    `closed`; `dialog_migration.md`).
  - **Batch 9 (AspectRatio v1 + Resizable v1)**: `AspectRatio` (`width/height` inscription,
    `LayoutAlignment`, `content_rect()`) and `Resizable` (ratio-driven two-pane split, min-extent
    clamping/fallback, drag without jump, double-click reset, keyboard handle with `Role::slider`,
    owner-release-safe `ratio_changed`), both with DSL shorthands + catalog
    (`authoring_dsl_and_content_measurement.md` §20; `aspect-ratio` 4/53, `resizable` 8/135).
- **Drag-resize & text-shaping optimization (committed, `text_shaping_cost.md` §13)**: (1) `NanWindow::poll_and_dispatch_input()` coalesces adjacent same-frame
  `MouseMoveEvent`s while preserving ordering across other events; (2) `Resizable::set_ratio()`
  defers pane layout during `FramePhase::input` and `Resizable`/`Expanded` short-circuit tight
  two-axis `on_measure()`; (3) `Text` caches width-invariant unwrapped results, ignores
  `min_width`/`min_height`/`max_height` in shaping keys, skips redundant same-slot copies, and
  clears cache on backend switches; (4) `FreeTypeFontFace` caches `active_pixel_height` and
  `HarfBuzzTextLayoutBackend` reuses `scratch_buffer`, tracks per-slot `hb_ft_font_changed`,
  fast-paths single-codepoint fallback (`single_cp_font_cache_` + `glyph_index`), uses
  `next_grapheme_boundary()` + flat cluster vectors, and skips FriBidi for pure-LTR text.
  `playground --resize-bench` (Debug `-O0`) pure drag overhead: +12.28 → +3.82 ms (1 move/frame,
  3.2×), +95.64 → +3.55 ms (10 moves/frame, 26.9×); 7/7 Linux CPU page goldens PASS.
- **Page-switch stall & live window-resize smoothness (committed,
  `text_shaping_cost.md` §14, `data_components_and_virtualization.md` §9.9.2)**: (1)
  `ListView`/`DataTable`/`TreeView` with `fill`/`percent` height return `min_height` under
  unbounded (`loose()`) **pre-layout** measurement (`get_tree() == nullptr` or
  `!layout_pass_active()`, covering detached wrappers and in-tree `on_ready()` relayouts),
  preventing full-model materialization; a real layout pass keeps the existing
  content-height semantics for unbounded parents (`ScrollView`/`Stack`), so viewports do not
  collapse to 0 rows; (2) `ResolvedStyleContext::operator==` lets
  `_resolve_style_context()` prune unchanged subtrees (this is what removes the
  $O(\text{depth} \times N)$ repeat work), `_propagate_enter_tree()` now resolves only the
  current node and relies on the top-down child walk, and `remove_and_delete()` skips detached
  style resolution (`remove_child()` still resets); (3) `default_design_system()` caches its
  baseline once and `design_system_shared_from_theme()` reuses immutable 8-slot snapshots across
  33 widget files / 67 construction/theme sites; (4) `NanWindow::tick()` re-samples
  `screen_size()`/`drawable_size()` after input polling and before `layout_root()` (removing the
  stale-size tick ordering; mocked by `[app][resize][timing]`, real-window smoothness still
  needs manual acceptance), treats zero-sized (minimized/zero-height) windows as a skipped
  layout/render frame instead of throwing, `SdlPlatformWindow` also handles
  `SDL_EVENT_WINDOW_RESIZED` (defensive; fixed SDL 3.4.18 already emits
  `PIXEL_SIZE_CHANGED` on resize), and `SdlRenderDevice::SdfPath` defers evicted
  `SDL_GPURenderState` destruction to `begin_frame()`/`~SdfPath()` (reduces in-frame
  state-destruction flushes; local manual observation only, no automated GPU gate, `cached`
  still counts cache entries ≤256). `playground --self-test` (local Debug `-O0`,
  `SDL_VIDEODRIVER=dummy`, temporary untracked instrumentation — not CI evidence): `page=data`
  entry 704.9 → 61.3 ms cold (11.5×) / 656.1 → 33.1 ms warm (19.8×); leaving `page=data`
  173.5 → 30.7 ms (5.7×). Verification matrix (2026-11-23, final tree): main suite 146 OK /
  0 FAIL; ASan 121 OK +1 skip; no-RTTI 123 OK; no-SQLite 118 OK +1 skip; pure tools 8/8;
  `release_check --ci` 8/8; Linux CPU 7-page golden 7/7 PASS (`deterministic=true`).
- **Linux desktop settings & cross-platform OS preferences bridge (committed 2026-11-24; `typography_scale.md` §8)**: (1) `SystemPreferencesSnapshot` adds `appearance` (`ColorAppearance`) and `reduced_motion` (`bool`) plus pure validators `text_scale_from_factor()` (`[0.5, 3.0]`) and `text_scale_from_dpi()`; (2) `NanApplication` forwards all three OS signals into `ThemeManager::set_system_preferences()` (batched in one call) and `set_text_scaling()` with rollback on `require_idle()` throw and exception-safe `noexcept` `detach_system_preferences()`, while `NanWindow` detaches auto-attached platform sources across `close()`, `~NanWindow()`, and failed `open()` before `platform_->destroy()`; (3) `SdlPlatformWindow` wires `SdlSystemPreferencesSource` (event-driven `SDL_GetSystemTheme()` + `SDL_EVENT_SYSTEM_THEME_CHANGED`, cross-platform) over platform backends (`LinuxSystemPreferencesSource` on Linux: XDG Desktop Portal `busctl` → `gsettings` / KDE `kcmfonts`/`kdeglobals` / GTK `settings.ini` with last-wins INI + UTF-8 BOM, 150 ms bounded command timeout, 500 ms `stat()`-gated polling with zero steady-state subprocesses including headless/no-`HOME`, zero new build deps; Windows keeps registry text scale + gains SDL3 appearance, pending Windows re-verification). Default font and 28 page goldens are untouched (`page_probe` bypasses `NanWindow`); GNOME Wayland startup & runtime live switching accepted interactively; full matrix + 7/7 CPU goldens PASS.
- **Default palette desktop-contrast refinement & `butter` clay-card redesign (committed 2026-11-25; `design_tokens.md`)**: (1) Default light/dark palettes split previously identical `muted`/`secondary`/`accent` into 3 progressive neutral/cool-slate tiers (light `0.946`/`0.916`/`0.882`, dark `0.248`/`0.296`/`0.342`) and sharpen `border`/`ring` while preserving achromatic `primary`, fixing washed-out Badges and selected rows (Linux 14 CPU+SDF page goldens recaptured & approved 2026-11-25; Windows 14 page goldens untouched pending Windows recapture); (2) `ThemeFamilyDefinition` adds optional `light_palette`/`dark_palette` (`SemanticColorSpec`) and `button_rules`/`badge_rules`/`dialog_rules`; `butter` is redesigned as Sunlit Butter Clay / Warm Cocoa Clay (`radius 8/12/20`, `border 1.25/2.25`, pure-white clay cards over `#FCF7EA` sunlit buttercream with restrained `offset_y=3/spread=8` espresso shadow, vibrant `#E0640D` orange with dark ink, clay-tile `outlined` & pastel `tonal` buttons, stickered Badges, warm cocoa scrim); (3) `theme_palette_contrast_tests` now enforces `default_contrast_profile()` + badge/selection/border separation floors across `default` and built-in families.
- **`AnchorCanvas` arranged-container composition & non-cyclic `content` sizing (committed 2026-11-25, `a7b44c3`; `anchors.md` §5.1/§5.3)**: (1) `NanControl::child_axis_assignment()` (`ChildAxisAssignment { none, pass_through, assigned }`) declares parent-assigned child axes across `Column`/`Row`/`Flex`/`Stack`/`Padding`/`Card`/`Expanded`/`FlexItem`/`PointerArea`/`IfRegion`/`FocusScope`/`Resizable`/`AspectRatio`/`ScrollView`/`AnchorCanvas` without upward `scene → widget` coupling, `NanControl::layout_to()` restores ancestor layout dirtiness on `on_layout()` exceptions, and `Expanded::on_measure()` preserves incoming non-zero min constraints (matching `FlexItem`); (2) `AnchorCanvas` defers eager container `ProvisionalRelayoutScope` passes without clobbering committed canvas sizes, composes cleanly via `Expanded`/`fill`/`percent` inside arranged containers, and solves non-cyclic `content` axes (`max(0, child_far_edge)`) whenever no child references far/center parent anchors or percentages on that axis (cyclic parent dependencies and unbounded `fill`/`percent` deterministically fail; `set_child_anchors()` validates against active axis mode); 0 showcase page goldens changed.
- **`NanControl` `max_width` / `max_height` precedence over parent tight `min` (committed 2026-11-26; `layout_convergence_and_text_measurement.md` §11)**: finite child `max_width`/`max_height` caps incoming `parent_min` (while own `min` still wins over conflicting own `max`), `NanControl::measure_layout_with_basis()` preserves parent percentage bases across linear container Pass 2 / arrange, and `Column`/`Row`/`Flex`/`Wrap` `stretch` + flex distribution + single-slot containers (`Expanded`, `FlexItem`, `Stack`, `PointerArea`, `IfRegion`, `FocusScope`, `RouterOutlet`, `Resizable`, `AspectRatio`, `NanSceneTree` root) honor the capped measured extent during arrange so layout converges in one pass; showcase pages using `.max_width(chrome.content_max)` (`960px`) narrow from `1136px` to `960px` on bare `1200×800` probes (Linux 10 affected CPU+SDF goldens recaptured & approved 2026-11-26, `anchors`/`home` 0-diff; Windows 14 baselines untouched pending Windows recapture).
- **Live window-resize unscaled target, `MAILBOX` pacing & wrapped-text interval caching (2026-11-26; `text_shaping_cost.md` §15, `render_device_path_contract.md` §10.4)**: (1) `IPlatformWindow::prepare_frame(clear_color)` aligns `SdlPlatformWindow`'s offscreen `SDL_TEXTUREACCESS_TARGET` `frame_target_` on a windowless `SDL_CreateGPURenderer(gpu_device_, nullptr)` before `begin_frame()`, and `present()` blits `1:1` (`SDL_GPU_FILTER_NEAREST`) via `make_present_transfer_plan()` after clearing uncovered margins (eliminating SDL `GPU_RenderPresent`'s stale-backbuffer linear stretch twitching); (2) `SDL_SetGPUAllowedFramesInFlight(..., 1)` + `120 ms` active-resize `MAILBOX` (or Wayland `IMMEDIATE`) switch with refresh-interval pacing (also active when hidden/minimized yields a null swapchain) eliminates Wayland `wp_fifo_v1` post-drag lag; (3) `TextLayoutResult` certifies word-break width intervals `[wrap_width_floor, wrap_width_ceiling)` for pure-LTR (`simple_ltr`, non-`U+00AD`) `TextOverflow::wrap` paragraphs and `Text::find_metrics_cache()` reuses wrapped layouts across intra-word resize steps; 14/14 Linux CPU+SDF page goldens 0-diff.
- **Zero-debt module DAG, Box2D header isolation & `default_design_system_shared()` (committed 2026-11-27, `6b020af`; `module_dependency.md`, `sdk_surface.md`)**: `FontFaceDeclaration`/`FontFamilyDeclaration` move to `theme/font_request.hpp` and `StyleDocument::apply(ThemeManager&)` decouples `theme → text` (font registration moves to `text::apply_font_declarations` composed by `NanApplication::apply_styles`); `physics2d` sits above `scene` and hides `<box2d/box2d.h>` inside `physics_world2d.cpp`; `default_design_system_shared()` eliminates residual `DesignSystem` value copies in `DialogPanel`/`SheetPanel`/`ThemeManager`/`ThemeSchemeContent`; `tools/check_headers.py` mechanically enforces the 11-module DAG across `.hpp`/`.cpp` and third-party header isolation on public/experimental headers.
- **D6 `Text` / `Label` derived style, orthogonal font sub-fields & override resets (committed 2026-11-28, `dde5870`; `authoring_dsl_and_content_measurement.md` §21, `sdk_surface.md`)**: `primitives::Text` adds `apply_derived_style()`/`clear_derived_style()` (non-explicit baseline), splits `font_explicit_` into orthogonal `family`/`weight`/`slant` flags, fixes `clear_font_family()` to restore `StyleContext`/`derived_style_` instead of locking out inheritance, adds `has_*_override()` + per-field `clear_*()` + `clear_style_overrides()` with single-pass `reconcile_style()` and strong exception rollback on failed font resolution; `Label` adds `clear_color_token()`/`clear_text_size()`/`clear_leading()`/`clear_typography_role()`, immediately reconciles leading on detached `set_text_size()` (matching in-tree behavior), and reconciles `visual::font_size_t` endpoint writes; 14/14 Linux CPU+SDF page goldens 0-diff.
- **P4.4 `page_probe` showcase asset wiring & `image` / `input_focus` Linux goldens approved (2026-11-29; `visual_regression.md`)**: `page_probe` wires synchronous deterministic `TextureCache` + lazy `showcase/assets` snapshot `MemoryBackend` (no `nanres`/`resource_sqlite` dependency, compatible with headless `visual-golden` CI), pins `SDL_SOFTWARE_RENDERER` on `--renderer sdl2d` for live-desktop/headless parity, and registers `ImagePage`; `image_showcase_tests` verifies 4-asset single-upload cache sharing across 11 drawn regions; Linux CPU+SDF baselines for `image` and `input_focus` (`4` entries, byte-identical across double capture) approved in `manifest.toml` (Linux 9 pages / 18 approved; Windows 7 pages / 14 approved pending Windows capture).
- **P4.3 D2 收口与动效生命周期补强 (2026-11-29 首版，2026-11-30 复核提交 `878c960`，2026-12-01 补强; `theme_authoring_and_state.md` §21, `sdk_surface.md`)**: `ThemeManager` adds `ThemeContrastPolicy` (`ThemeContrastMode::{off,shadow,enforce,strict}`, default `shadow`), explicit `ContrastExemption {optional<ThemeSchemeId> scheme, string rule}` matched by non-empty stable rule name plus optional valid scheme ID (never by display/family name or empty/invalid sentinels, with `evaluate_contrast()` normalizing invalid `ThemeSchemeId{}` to `nullopt`), and `shadow_contrast_diagnostics()`; scheme registration/replacement, anonymous `UnregisteredThemeSource` selection and `StyleDocument::apply` evaluate on staged state and reject before mutating the live catalog/selection/snapshot/revision/last report in `enforce` (unexempted required measured failures) and `strict` (additionally insufficient context, reported as its own error kind), while exempted measurements stay visible in diagnostics; `ThemeCatalogError`/`ThemeSelectionError` add formatted `detail`. Revision broadcast splits into `ThemeInvalidation {appearance, content, motion}`: `ThemeObserver::on_theme_invalidated()` receives every published revision (including identity-only `{false,false,false}`) and forwards visual dimensions by default (source-compatible for existing observers), `NanSceneTree` re-resolves widget styles only for visual dimensions and calls `NanNode::on_theme_motion_changed()` for motion changes, reduced motion immediately finishes/clears in-flight `AnimationHost` tracks, cancels `Button` ripple with paint-only dirt, and freezes `Spinner` rotation without per-frame paint wakeups, while `Button`/`Spinner` (and closed `AlertDialog`'s detached action buttons) reset `reduced_motion` on `on_theme_context_removed()`. Tests: `theme-contrast-diagnostics` 19/477, `theme-design-system` 41/902, `theme-scheme` 26/410, `button` 36/245, `spinner` 11/59, `alert-dialog` 11/60; Linux main suite 0 FAIL (147 tests, including `sdf_device_test --require-gpu` default-swapchain readback on GNOME Wayland + RADV) and 18/18 Linux CPU+SDF page goldens 0-diff/`deterministic=true`; Windows untouched.
- **P4.8a `NanRouter` structured page & `defer_section` timing diagnostics (2026-12-01 首版，2026-12-02 二次复核完成并随本批提交; `page_load_responsiveness.md` §8, `sdk_surface.md`)**: `nan_router.hpp` adds `PageTimingKind::{page_navigation,deferred_section}`, `PageTimingEvent` (`navigation_id`, `page_key`, `route_address`, `succeeded`, `async_dispatched`, `section_index`, `section_label`, `pending_sections`, `build_ms`, `mount_ms`, `total_ms`), locale-free `parse_page_timing_env()`, single-line sanitized `format_page_timing()`, and `NanRouter::set_page_timing_sink()` / `set_page_timing_logging()` (defaulting from `NANDINA_PAGE_TIMING` at construction, zero steady-clock/formatting cost when disabled, `noexcept` sink isolation); `PageContext::defer_section()` accepts an optional `label` (falling back to registration-time `placeholder->name()`), and `pump_deferred_sections()` co-owns `Frame::scope`/`async_scope` on stack + validates unmounted returns to survive synchronous mid-builder `navigate()`/`clear()` without heap-UAF; showcase `LabelPage` passes explicit per-section labels and headless `sdl2d` reproduction matches the recorded per-section profile (`router` 51/679).
- **组件文档覆盖：16 篇 🟡 提纲与两处索引 (2026-12-03; `docs/components/coverage.md`, `docs/components/README.md`)**: 为最后 16 个公开组件补齐模板化提纲（`TextField`/`Select`/`Badge`/`Switch`/`Checkbox`/`ContextMenu`/`Combobox`/`ListView`/`TreeView`/`Tabs`/`Tooltip`/`ProgressBar`/`Divider`/`Chip`/`Avatar`/`RadioButton`），符号名、默认配方值、键盘/语义行为逐项对照源码核对；叙述性正文仍按分工由维护者手写。公开组件文档覆盖 **46/46**（17 ✅ + 29 🟡 + 0 —，45 个组件文件，`PointerArea`/`GestureArea` 共用一篇）。复核修正索引一致性（README 主表全部带链接、coverage 图例/建议顺序/待办同步、docs 首页说明 `🟡` 提纲的完成度），并记录了两处既有组件缺陷（已在随后批次修复）。`release_check --ci` 8/8（docs 116）。
- **`Select` 键盘确认/取消通知与 `RadioGroup` 禁用成员防护修复 (2026-12-03; `docs/components/select.md`, `docs/components/radio_button.md`)**: (1) `Select` 增加打开态已提交基线 `open_committed_index_` 与 `preview_selected_index()`：打开态方向键/typeahead 仅更新预览高亮（不触发事件），`Enter`/`Space`/点击选项行经 `select()` 与打开前基线比较并在变更时触发恰好一次 owner-release 安全的 `on_change` + `selection_changed`，而 `Escape`/点击外部/失焦/`set_disabled(true)`/`on_exit_tree()` 通过 `close()` 静默回退未提交预览，程序化 `set_selected_index()` 同步更新基线；(2) `RadioGroup` 通过实时 `!disabled()` 过滤同步 `RovingFocus` 并在 `move_focus()` 前重同步，`RadioGroup::select()` 拒绝 `nullptr`/未注册/`disabled()` 成员，`RadioButton::on_input()` 在方向键分支前优先守卫 `disabled()`；两篇组件文档同步移除对应「已知空白」。
- **组件无障碍语义动作（`on_semantics_action`）与声明一致性收口 (2026-12-04; `docs/components/{chip,select,tabs,alert,dropdown_menu,combobox,command_palette}.md`)**: 清零“声明 `Action::activate` 但未覆写 `on_semantics_action()`”的组件缺口并补齐交互语义动作、空态焦点清理与全链路 owner-release 安全：(1) `Chip` 实现 `on_semantics_action(Action::activate)`、声明 `focus|activate`、`set_removable(false)` 主动清焦并释放场景树焦点、`remove()` 保活回调；(2) `AlertDismissButton` / `BreadcrumbLink` 声明 `focus|activate` 并实现 `on_semantics_action(Action::activate)`，`Pressable::emit_click()` 与 `Alert::set_dismissible()` 均保活宿主并拷贝回调；(3) `Pagination` 实现 `activate`/`increment`/`decrement`/`set_value`（严格 `std::from_chars` 解析、防 `INT_MAX` 溢出）、`set_page_count(0)` 清焦且 `go_to_page()` 保活回调；(4) `Select` 暴露 `state.expanded = open_`、空选项时关闭弹层并清焦/清空 `actions` 并实现 `activate`/`increment`/`decrement`/`set_value`；(5) `Tabs` 空标签时清焦/清空 `actions` 并实现 `increment`/`decrement`/`set_value` 且 `select()` 保活回调；(6) `DropdownMenu::MenuItemNode` / `Combobox::ComboboxOptionNode` / `CommandPalette::CommandPaletteRow` 实现 `on_semantics_action(Action::activate)`，`DropdownMenu::handle_activate` / `Combobox::activate_id` / `CommandPalette::activate_id` 全链路保活宿主并快照字段/回调，`CommandPalette` 补齐根 `Action::activate` 声明并同步行禁用态；(7) `NanSceneTree::perform_semantics_action(Action::focus)` 支持 `focus_delegate()` 且 `Combobox::focus_delegate()` 指向内嵌 `TextField`。二次复核补齐：`CommandPalette` 根 `Action::activate` 只在当前高亮条目可激活时声明（与 `on_semantics_action` 实际可执行性一致），并同步菜单族条目行/面板激活分发文档与 `[command-palette][semantics][action]` 回归用例。
- **组件桌面交互收口：焦点环独立解析、Tooltip 键盘可达性与展开语义收敛 (2026-12-04; `docs/components/{slider,switch,checkbox,radio_button,toggle,tooltip,popover,dropdown_menu,context_menu,combobox,text_field}.md`, `docs/components/selection_and_navigation.md`, `docs/engineering/sdk_surface.md`)**: (1) `Switch`/`Checkbox`/`RadioButton`/`Slider`/`Toggle` 的焦点环改为按 focused 状态独立解析（`focused() && !disabled() && focus_hint_visible()`），不再被互斥 `visual_state()` 的 hovered/pressed/dragging 吃掉；未聚焦静态渲染不变，Linux CPU+SDF golden 0 差异；(2) `Tooltip` 经 `on_input_capture()` 支持键盘/程序化 focus-show（兼容 `TextField`/`TextArea`/`Combobox`，同步修正 `EditableText` 不再吞掉 `focus_enter`/`focus_leave`）与 Escape 关闭（冒泡阶段，触发控件持有焦点时消费且不移动焦点），区分指针点击焦点（不抢先弹出且移出正常隐藏）与键盘焦点（组合条件），Escape 后遵守 hover `delay()` 并在替换活动触发控件时清理悬停/焦点态；(3) `Popover`/`DropdownMenu`/`ContextMenu`/`Combobox` 的展开态收敛为 `semantics::State::expanded`，不再以 `state.checked` 承载展开/收起（语义破坏性变更，测试/文档/`sdk_surface.md` 同步）；(4) `NodeBuilder` 新增 `.placeholder(std::string)` / `.read_only(bool)` / `.invalid(bool)` 简写；(5) `RadioGroup::handle_key()` 把方向键 / Home / End / PageUp / PageDown 交给共享 `RovingFocus`，`RadioButton::on_input` 转发导航键（成员 typeahead 仍未提供）。无新头文件，头文件总数保持 220。
- **主仓移除 `examples/`（2026-12-04；独立至 `NandinaExample`）**: 删除 `examples/notebook/` 与 Meson `examples` 选项，移除 `meson.build` / `.github/workflows/{ci,visual-golden}.yml` / `tests/resource_build_matrix_test.py` 中的 `examples` 入口（`tests/fixtures/sdk_app` 保留作为最小下游消费契约；历史 P2.4 `lab`/`notebook` 验收记录保留归档）。主套件基线调整为 **146**（123 unit + 23 integration）。
- **文档重组与 1.0 路线图更新（2026-12-04）**: 原 `docs/references/` 中的工程契约与 AI 协作设计文档整体迁至 `docs/engineering/`，剔除 7 份过期一次性草稿与 `docs/images/` 下 7 个历史调试/旧验收截图目录；`docs/references/` 重置为空白起点供维护者手工编写面向人类读者的参考手册；重写 `README.md` 与 `docs/README.md` 为人类友好表述，并在 `docs/engineering/development_roadmap.md` / `development_loop.md` 固化迈向 1.0 的推进主线。
- **v1.0 收口批 1：密码语义掩码、internal 类型公开暴露清理与历史别名清理 (2026-12-05; `docs/engineering/development_roadmap.md` 阶段 1、`docs/engineering/sdk_surface.md`、`docs/engineering/design_tokens.md`、`docs/components/text_field.md`)**: (1) `EditableText` 新增 `masked_value()` / `set_on_input_purpose_changed()`，`TextField`/`TextArea` 的无障碍 `value` 在 `TextInputPurpose::password` 下按字形输出 `U+2022`（组合文本不进入语义值，purpose 切换即时刷新；`value()`/剪贴板等编辑 API 仍返回原文）；(2) 浮层定位枚举升格到公开头 `nandina/widget/overlay_placement.hpp`，`Popover`/`HoverCard`/`DropdownMenu` 公开签名不再出现 `internal::`；`RowWindow`/`UniformRowWindow` 与 `window_math()` 从 `DataTable`/`ListView`/`TreeView` 公开头移入实现文件；(3) 清理历史别名：`NanColorScheme` 14 个兼容字段、对应 `ColorToken` 与 TOML `$palette.*` 别名、`ThemeManager::set_style()/style()`、`ScalarToken::typography_label_sm/md/lg` 与 `$tokens.typography.label_*` / `[themes.<name>.tokens.typography] label_*` 全部移除，解析时给出迁移到 `typography_role_*` / `roles.{label,body,subtitle}` 的明确报错；旧 TOML palette 别名键（`[themes.*.palette]` 与 `[[styles.*]]` 的 `$palette.*` 两条路径）同样报迁移提示，`$palette.*` 覆盖全部 34 个规范角色。挂载态密码 purpose 切换同时标脏语义与布局/重绘。无新增公共头（header-surface 221 = 201 experimental + 20 internal）。红先/证据：密码语义 value 明文与 purpose 切换不刷新语义先红后绿（TextField/TextArea 各一用例）；移除旧别名/旧写入口后旧引用按预期编译红（typography token、`set_style`、兼容字段）；TOML 规范 `$palette.*` 全量 34 角色与旧 palette/typography 别名的迁移报错由新增回归覆盖（含 14 组 palettes 键 + 规则两条路径、34 角色 exhaustive 用例）；header gate 221 = 201 experimental + 20 internal，公开头不再包含 internal 头。
- **v1.0 收口批 2A：表单/展示组件配方与度量一致性修正 (2026-12-06; 提交 `38a4072`; `docs/engineering/sdk_surface.md`、`docs/components/{text_field,checkbox,badge,progress_bar,divider}.md`)**: (1) `TextFieldVisualState` 新增 `read_only` 位（TOML `state="read_only"` 也接通），默认配方用 `muted` 弱化底，`set_read_only()` 仅在高度/内边距/字号变化时重排、否则 paint-only；(2) `CheckboxRecipeRule::check_color`、`BadgeRecipeRule::metrics_min_height`（测量与 detached 尺寸共用 `max(height,min_height,文本高)`）；(3) ProgressBar track/fill 边框真正绘制并补 `fill_border_width`，测量消费 `min_height`；Divider 双线交叉轴测量改为 `3*thickness` 并标脏布局。Linux CPU+SDF `input_focus` 仅只读字段预期差异，维护者审批后重采；主套件在 GPU 可用环境 146/146。
- **v1.0 收口批 2B：弹层长列表滚动、菜单/命令面板可用性与 Select 无选中态契约 (2026-12-06，提交 `cda8cb3`; `docs/engineering/popup_list_scrolling.md`、`docs/components/{select,dropdown_menu,context_menu,combobox,command_palette}.md`)**: 新增 internal `widget/internal/popup_scroll.hpp`（变高区段 `PopupScrollState` + 先 flip 后夹高的 `resolve_popup_placement`；header surface 222 = 201 experimental + 21 internal）。`Popover` 增加私有 scrollable-content/内容尺寸失效入口；`DropdownMenu`/`ContextMenu`/`Combobox` 新增 `set_max_list_height`（默认 320，0 不限），列表裁剪/偏移/命中/键盘 reveal/wheel 与父滚动关闭子菜单；`Combobox` 过滤变化使 Popover 高度缓存失效；`CommandPalette` 删除 `set_max_visible_results`/`max_visible_results`/`hidden_result_count`，结果全量可达并滚动，新增像素级 `set_max_list_height` 与 Shell 高度预算；`Select` 新增 placeholder/无选中态（`selected_index() == -1`、`clear_selection`/`has_selection`）、`set_max_list_height`、`SelectVisualState` 位掩码（hovered/pressed）、`SelectRecipe` placeholder/option_hover_fill 与 default hover/pressed 规则；无选中打开预览首项、取消恢复无选中，关闭态方向键与 increment/decrement 的边项落位、`set_value` 空/负数/越界拒绝；portal 与树内回退共用滚动/裁剪/命中。验证：主套件 147/147，ASan 123 OK +1 SKIP，no-RTTI 124 OK，no-SQLite 120 OK +1 SKIP，tools 8/8，release_check 8/8，Linux CPU/SDF 页面 golden 各 9/9 0 差异 deterministic=true。
- **v1.0 收口批 2C：Checkbox 半选三态、Chip 禁用/交互态与 ContextMenu 构建器补全 (2026-12-07，提交本批; `docs/components/{checkbox,chip,context_menu}.md`、`docs/engineering/sdk_surface.md`)**: (1) `semantics::State` 增量 `bool mixed`；`Checkbox` 增加 `set_indeterminate`/`indeterminate`（与 checked 正交不变量、`set_checked` 清 indeterminate、点击 indeterminate→checked 且只发一次 bool 事件、默认 primary 指示块 + 横杠；`CheckboxRecipeRule` 增加严格 `indeterminate` 值选择器）；(2) `Chip` 增加 `set_disabled`/`disabled`/`visual_state`，`ChipVisualState` 位掩码 + `ChipRecipeRule::state`，默认 hovered/pressed 规则与 disabled alpha；disabled/非 removable 拒绝移除/焦点，非 removable 不进入 hover/pressed，不新增 on_click；(3) `ContextMenu` 增加 placement/alignment/gap/disabled setters，NodeBuilder 通用助手 `.on_select`/`.on_submenu`/`.on_close`/`.selection_mode`/`.checked(id,bool)`/`.max_list_height`/`.placement`/`.alignment`/`.gap`/`.disabled` 及 Checkbox `.indeterminate`、Chip `.removable`/`.on_remove`；无头文件与 TOML 表面变化。复核补齐：`Chip::on_input` 对 `MouseEnterEvent` 使用 `MouseEvent` 基类转换而非非法平级强转；ContextMenu 禁用态在捕获阶段透传右键/Menu/Shift+F10；`semantics::State::mixed` 纳入 `merge_descendants`；Chip pressed/hover 与 pointer capture 在 release/移出/失焦/禁用/离树统一清理，hovered/pressed 默认规则补齐 `border_thin`；ContextMenu `close()`/`set_disabled(true)` 的 owner-release 回调保活；`NodeBuilder` 直接包含 `<string_view>`。验证（最终树）：主套件 147/147（GPU 可用），ASan 123 OK +1 SKIP，no-RTTI 124 OK，no-SQLite 120 OK +1 SKIP，tools 8/8，release_check 8/8，Linux CPU/SDF 页面 golden 各 9/9 0 差异 deterministic=true；红先注入 5 处（Checkbox mixed 语义/清 indeterminate、Chip disabled 守卫/hover、ContextMenu disabled 打开）均先红后绿。
- **Baseline counts**: 140 tests (117 unit + 23 integration), 228 headers (178 public +
  22 experimental + 28 internal), 26 approved page goldens (Linux 13 Stage 2 pages × CPU/SDF = 26;
  Windows 0 pending Stage 4 native Windows recapture), 46 public components; the CPU page-golden CI
  gate is blocking (13 Linux CPU pages).
- **Do not over-claim**: Windows is experimental (only real exit codes/logs count; GPU/SDF and
  GUI checks need an interactive desktop, CPU paths can use `--renderer sdl2d` over SSH);
  macOS unsupported. Open: real IME candidate placement / standalone Xorg / Windows
  interaction, Wayland fractional scaling, display hot-plug and online scale changes,
  app-level text-scale persistence & Windows appearance live re-verification, Theme Shell page and remaining
  probe/golden coverage, P4.8c build-time
  measurement batching. The registration contrast policy is wired (`shadow` default;
  `enforce`/`strict` opt-in) and encoded-sRGB offscreen + default-swapchain readback is verified
  on Windows 11 D3D12 and Linux Wayland Vulkan (RADV), but that is not a full color/accessibility
  certification — never claim the full color gate passes across untested GPU drivers, X11, or
  non-8-bit-sRGB/HDR targets. P4.7 real multi-face assets are deferred (synthetic fallback is the
  default). Page goldens are platform-isolated; never copy baselines across platforms.
- **Dual-platform workflow**: Windows and Linux share `main`; never commit remote credentials. Page goldens remain platform-isolated.
- **Capability snapshot** (review records and exact evidence live in the linked docs):
  - Text/label: typography scale (`TextSize`/`Leading`/`NanTypeScale`), `TypographyRole`,
    user text scaling + cap, overflow/max-lines, box vertical alignment, derived-style baseline vs
    per-field override/reset (`apply_derived_style`, `clear_*`, `clear_style_overrides`), and one
    managed text binding shared by Property/Label/BuildContext. See `typography_scale.md`,
    `authoring_dsl_and_content_measurement.md` §16–§17, §21.
  - Surfaces/layout: `ui.surface()`, Card content insets, Image cover anchors (rounded corners
    do not mask children — rectangular scene clip); Table shared tracks/natural row
    heights/semantics (selection/sort/virtualization belong to DataTable); Collapsible retained
    content + Signal + focus restore; Accordion v1 composes Collapsible sections (single/multiple,
    view-owned open state, Up/Down/Home/End roaming, no new recipe). See
    `data_components_and_virtualization.md` §8, `disclosure_components.md` §7.
  - Theme: presentation/selection/catalog projections, before/after change events, scheme
    catalog + typed IDs, author color entry, 148 named colors (C++/TOML), CPU compositor +
    contrast diagnostics, registration contrast policy (`shadow` default / `enforce` / `strict`
    with explicit rule/scheme exemptions) and appearance/content/motion narrow invalidation.
    See `theme_authoring_and_state.md` §5–§21.
  - Platform/fonts/pages: high-DPI logical-unit seam (`high_dpi=false` for tests/probes/
    goldens); mixed-DPI multi-monitor verified; synthetic weight/slant fallback;
    `PageContext::defer_section` progressive page mounting. See
    `high_dpi_and_multi_display.md`, `font_synthesis.md`, `page_load_responsiveness.md`.
  - Visual: Simplified-Chinese Stage 2 Component Lab (`LabShell` + 13 pages, 46/46 public catalog
    coverage), 26 approved Linux light page goldens (13 pages × CPU/SDF; Windows pending Stage 4)
    with a blocking CPU gate; fixed measure-time flex distribution, GlyphAtlas two-axis growth and
    175% dropdown-menu text regressions. See `visual_regression.md`, `text_shaping_cost.md` §11.
- **Stage 1 · Batch 3 (1.0 公开契约拍板与冻结，2026-12-07/08；3A/3B-1/3C 已提交 `708b641`，3B-2 提交本批；`sdk_surface.md`, `development_roadmap.md`)**:
  - **3A-1/3A-2**: `TextOverflow` split into orthogonal `TextWrap { no_wrap, wrap }` + `TextOverflow { clip, ellipsis }` (`scale` removed), `TextStyle::max_lines = 0` default (`0` = unlimited, ignored under `no_wrap`), full `wrap + ellipsis` with `max_height` clamping (`effective_max_lines = min(max_lines_or_inf, max(1, floor(max_height / line_height)))`, `wrap + clip` never height-clamped) and `Text` metrics-cache height invalidation across Deterministic + HarfBuzz backends; `Button::set_text_wrap` + `NodeBuilder::text_wrap`/`text_overflow`; `NodeBuilder::anchors(...)` renamed to `.anchor_to(...)` (no legacy alias).
  - **3B-1 / 3B-2**: 11 core `semantics::Role` values appended (`menu`, `menu_item`, `menu_item_checkbox`, `menu_item_radio`, `tree`, `tree_item`, `tab_list`, `toggle`, `navigation`, `link`, `alert`) with hyphenated `role_name()` and wired across `DropdownMenu`, `Toggle`, `Breadcrumb`/`BreadcrumbLink`, `Pagination`, `Alert` (role-only, no live-region), `Tabs` (`Role::tab_list` root + per-tab non-hit-blocking `Role::tab` child nodes with `Action::activate`), `ListView` (`Role::list` + ordered `ItemHost::SemanticSlot` `Role::list_item` rows), and `TreeView` (`Role::tree` + ordered `Role::tree_item` rows with branch `expanded` + `increment`/`decrement` expand/collapse); also fixed deferred `NanNode::add_child()` child-order reversal (`insert_child(npos, ...)`). All 33 frozen `Role` values are now actively wired.
  - **3C**: H1+ font decoupling (`NanApplication` removes `font_loader()`/`font_families()` & experimental font includes, adds transactional public `register_font_family`/`register_font_families`, bridges internals via `app/detail/application_font_access.hpp`; `NanWindow` pimpls `FontRuntime`; `PageContext`/`NanRouter`/`ShellContext` drop experimental font pointers); `tools/header_surface.toml` promoted (**225 = 178 public + 22 experimental + 25 internal**), adding public opaque `text/font_context.hpp` + internal `text/font_context_access.hpp`; `tools/check_headers.py` enforces `public ↛ experimental/internal` + global forbidden experimental engine symbol scan on `public` headers.
- **Stage 2 · `showcase/` 重写与 Linux 页面 Golden 基线重建（✅ 已完成 2026-12-10；S2-B `a5aefbd`、S2-C `04e8efb`/`5d5266b`/`9678445`、框架离树文本修复 `d2439a9`、S2-D `1b4786f`、S2-E 本批）**：
  - 单一注册表：`showcase_lib` 静态库（`showcase`/`page_probe`/`showcase-registry` 共用），`showcase/pages.toml` ↔ `showcase/page_registry.{hpp,cpp}` 承载 13 个官方组件实验室页面（`overview`/`foundations`/`actions`/`inputs`/`display`/`feedback`/`data_views`/`navigation`/`overlays`/`dialogs`/`layout`/`interaction`/`theme_motion`），覆盖全部 **46/46** 公开组件，零 1.0 公开 API 变更。
  - `LabShell` + 居中弹性 1040px `LabChrome`：左侧可滚动无框导航 + 底部实时设计系统控制坞（4 套内置主题族 / 亮暗模式 / 减弱动效）；全语义 token，静态首屏仅真实可编程态。
  - 独立框架修复（`d2439a9`）：`Breadcrumb`/`Pagination`/`Tabs`/`Select`（含 `SelectPopup`）缓存 `default_text_pipeline_`/`explicit_text_pipeline_`/`font_context_`，修复动态重建离树 `primitives::Text` 退回黑块缺陷并补红先测试。
  - S2-E 切换与清理：默认入口切至 `LabShell` + 13 页，移除旧 9 页 / 旧 `Sidebar` / `PageChrome` / `ComponentInfoTable` / 8 个旧 showcase 测试（`DisplayPage` `TextureCache` 复用与 `LabShell` 外部主题同步迁入 `showcase_registry_tests`），`NANDINA_PROBE_INTERACTION` 迁至 `overview ↔ actions`；清除旧 32 条历史 golden，人工审阅批准 **26 条 Linux Light 基线**（13 页 × CPU/SDF，`deterministic=True`、0 像素差异；Windows 0 条待 Stage 4 真机重拍）。
- **Linux 系统默认 UI 字体发现（2026-12-10，本批；`desktop_font_preferences`, `fontconfig_api`, `DefaultFontPolicy`）**：Linux `system` 策略按显式 `NANDINA_FONT_FAMILY`/`NANDINA_MONO_FONT_FAMILY` → GNOME/GTK（gsettings → GTK4/GTK3 INI）→ KDE（kreadconfig6/5 → kdeglobals，不读 gsettings）→ 纯 WM（Fontconfig `sans-serif`/`monospace`）分层取桌面偏好；字体族解析用 Fontconfig 已知 family 列表做最长前缀校验（`Google Sans Flex Medium 11` 不会把 `Medium` 当 family），经 `dlopen("libfontconfig.so.1")` 零新增编译/链接依赖地解析 `FC_FILE`/`FC_INDEX`、可变字体命名实例、可缩放过滤与 6 个受控 fallback，CJK 覆盖不足时补旧目录 CJK，链尾固定内嵌 `families/default-ui`。`NanApplicationConfig::default_font_policy` 公开为 `legacy_builtin`/`system`（聚合默认 legacy；`for_process()` 默认 system）；`showcase` 走 system，`page_probe`/`sdf_device_test`/window lifecycle 与既有 golden 显式 legacy。大字体矩阵：主套件 140/140、ASan 116 +1 SKIP、no-RTTI 117、no-SQLite 113 +1 SKIP、tools 8/8、release_check 8/8、Linux 13 页 CPU/SDF golden 各 13/13 0 差异；header surface **227 = 178 public + 22 experimental + 27 internal**。Fontconfig 头缺失时内部最小 ABI 兜底可独立语法编译，`-Dshowcase=false`/no-SQLite/no-fontconfig 环境保持可启动。
- **Data/resources**: P1/P2 closed (scoped manager results, cache identity and
  reclamation, resource identity/lock, `nanres keys` header). Standalone example apps now live in
  the external `NandinaExample` repository (in-tree `examples/notebook` retired 2026-12-04). See
  `resource_build_and_deployment.md` §8.
- The plan and exit criteria are **not** owned by this file: read
  `docs/engineering/development_roadmap.md` and the D5 contract
  (`resource_build_and_deployment.md` §8) before claiming a sub-batch is complete.

## Architecture & Data Flow

### Layer direction

Dependencies point downward only:

```text
app → { widget, physics2d } → { scene, semantics, text, render } → theme → { foundation, reactive, resource }
```

`foundation` has no upstream dependency; `reactive` is pure logic and testable without a window.
Do not introduce upward or cyclic includes (`tools/check_headers.py` enforces the 11-module DAG across `.hpp`/`.cpp` and blocks raw third-party `<...>` includes in public/experimental headers except `foundation/json.hpp`); move shared types down rather than adding upward edges.

### Boot and ownership

- Entry: `app::run(...)` / `app::run<PageT>(...)` in `nandina/app/nan_application.hpp`;
  manual apps subclass `NanWindow`, use `on_setup()` → `use_routes(...)` + `router.start<Page>()`
  (no-arg `use_router()` remains the low-level single-page entry).
- `NanApplication` owns the reactive `Graph`, `NanStore`, `ThemeManager`, `ResourceManager`,
  `FontLoader`, `UiDispatcher`, and `BackgroundExecutor`.
- `NanWindow` owns the scene tree, `OverlayHost`, router, platform window, render device, and
  caches. Services reach widgets through `BuildContext`/`PageContext`, never globals.

### Per-frame pipeline

Order is contractual (`nandina/app/nan_window.cpp`):

```text
texture_cache.begin_frame → input → tasks (UiDispatcher) → process/on_frame
→ tree_commit (deferred mutations) → physics → reactive effects → animation
→ layout_root → semantics → render → present → dispose
```

Tree mutations (`add_child`, `remove_child`, `replace_child`, reparent) are illegal during
traversal. Use `defer_tree_mutation`, `queue_delete`, `post_layout`, or the animation host.
`layout_root()` allows one post-layout pass; do not reintroduce ancestor dirtying during layout
(`layout_size_epsilon` absorbs float noise).

### Reactive, layout, paint

- Push invalidation + pull evaluation: `Signal::set` bumps a version and invalidates subscribers;
  `Computed` recomputes lazily; `Effect`s are deferred during a window tick and flushed in the
  `reactive` phase.
- Widgets bind through `ReactiveScope::effect`, `BuildContext::bind`, `NodeBuilder::bind_scope`,
  or `Property`/`NanReactiveControl::bind`.
- Layout: `measure_layout(constraints)` then `layout_to(rect)`; `layout_pass_active()` tells
  measure output from real invalidation.
- Paint: `NanSceneTree::render(DrawContext&)` threads world transform, inherited opacity, and an
  RAII `ClipStack`. Keep `logical_to_screen` and `screen_to_physical` separate.

### Render, text, theme, resources

- `render::IRenderDevice` is a stateless primitive executor with frame bracketing and capability
  queries. `app::IPlatformWindow` provides window/input/present and `make_render_device()`;
  `set_render_device_wrapper` supports decorators such as the recording device.
- Text: `ITextLayoutBackend` + `ITextLayoutRenderer` in `TextPipeline`; real path is
  `FontLoader` → `FontPipeline` (HarfBuzz + `GlyphAtlas`) → texture upload. The deterministic
  backend is the no-font fallback.
- Theme: immutable `DesignSystem` snapshots (primitive → semantic → component recipes).
  `ThemeManager` publishes a revision; widgets re-resolve in `on_theme_changed`. Never hardcode
  component colors; use semantic tokens.
- Resources: `ResourceManager` returns `ResolvedResource`/`ResolvedStream` carrying a weak domain
  token, `MountId`, `PublishGeneration`, consistency class, record ID, and handle. Cache identity
  is `ResourceScopeIdentity` (domain + MountId + generation + ID). `non_snapshot` content
  (directory, external files) must not enter a shared cache; direct `ResourceHandle` loads bypass
  the shared font cache. Re-resolution uses `resolve(...)` and fails with `expired_scope` after a
  domain/mount/generation change.
- `FontLoader` caches by `(ResourceScopeIdentity, face_index)` with a bounded LRU
  (`FontLoaderLimits::max_entries`, default 64) and exposes `cached_entries()`;
  `invalidate(resolved)` is scoped and `invalidate_wide(id)` is explicitly wide. Eviction only
  drops associations, never destroys faces still held by callers.
- `TextureCache` keys resource images by `(ResourceScopeIdentity, ImageLoadOptions)`. Use
  `load_resolved(...)` for synchronous resolved loads. Async resource loading is two-phase: the
  worker resolves the scope, the UI thread checks the scoped cache, and only a miss submits the
  decode; a cache hit performs no decode/upload. `non_snapshot` images may be uploaded but are
  never indexed or retained. Reclamation is `sweep_expired()` (frame boundary/trim), targeted
  `invalidate(resolved)`, and the `max_retained_entries`/`max_retained_bytes` LRU; there is no
  manager-wide invalidation broadcast.

## Key Directories

| Path | Purpose |
| --- | --- |
| `nandina/foundation/` | Geometry, OKLCH color, constraints, UTF-8, JSON wrapper, logging, value motion |
| `nandina/reactive/` | Graph, signal/computed/effect/event/property/batch, `ReactiveScope` |
| `nandina/resource/` | IDs/keys/URIs, scoped manager, backends, streams, manifest/scanner |
| `nandina/theme/` | Tokens, palettes, `DesignSystem`, `ThemeManager`, `styles.toml` parsing |
| `nandina/render/` | `IRenderDevice`, draw context/clipping, `TextureCache`, image decoding |
| `nandina/text/` | Layout protocol, FreeType/HarfBuzz pipeline, glyph atlas, font caches |
| `nandina/scene/` | Node/control tree, anchors, layout kernel, animation host, overlays, clipboard |
| `nandina/semantics/` | Accessibility semantics tree |
| `nandina/widget/` | Layout primitives, `NodeBuilder`, components, painters |
| `nandina/app/` | Application, window, router/page, store, async, platform seam |
| `nandina/physics2d/` | Optional Box2D bridge (`-Dphysics2d=enabled`) |
| `tests/` | Catch2 unit tests, Python integration tests, fixtures, golden manifest |
| `tools/` | Gates, packaging, resource tools, golden/performance harnesses |
| `docs/engineering/` | Maintainer & AI engineering contracts, 1.0 roadmap, architecture, verification records |
| `docs/references/` | Hand-written, human-friendly developer reference docs (maintained by author; AI polishes on request) |
| `docs/components/`, `docs/getting_started/`, `docs/guide/` | Component docs, tutorial, topic guides |
| `stories/` | Narrative “why” and root-cause history |
| `showcase/` | Reference application and visual acceptance target |
| `subprojects/`, `third_party/` | Vendored dependencies; do not edit or reformat |

## Development Commands

```bash
# First build (online) or offline after prewarming wraps
meson subprojects download
meson setup buildDir --wrap-mode=nodownload

# After editing meson.build / meson_options.txt
meson setup --reconfigure buildDir

# Compile and test in one chain; never test stale binaries
meson compile -C buildDir && meson test -C buildDir --print-errorlogs
meson compile -C buildDir && meson test -C buildDir --suite unit --print-errorlogs
meson test -C buildDir resource --print-errorlogs          # one Meson test name
./buildDir/tests/resource/resource_tests "[cache]"         # Catch2 tag/name filter

# Sanitizers / alternate configurations
meson compile -C buildDir-asan && \
  LSAN_OPTIONS=detect_leaks=0 meson test -C buildDir-asan --suite unit --print-errorlogs
meson compile -C buildDir-no-rtti && \
  meson test -C buildDir-no-rtti --suite unit --print-errorlogs

# Alternate configurations (no-SQLite, pure tools)
meson compile -C buildDir-nosqlite && meson test -C buildDir-nosqlite --suite unit
meson compile -C buildDir-tools && meson test -C buildDir-tools

# Format only the files you changed (exact clang-format 23.1.1)
pip install clang-format==23.1.1
clang-format -i <changed files>
python3 tools/check_format.py

# Gates
python3 tools/check_headers.py --source . --build-dir buildDir
python3 tools/check_test_suites.py buildDir
python3 tools/release_check.py --ci --build-dir buildDir
```

Useful options: `-Dbuild_ui=false` (resource tools only), `-Dresource_sqlite=disabled`,
`-Dresource_tools=false -Dexternal_nanres=/path/to/nanres`, `-Dsdl_backend=disabled
-Dshowcase=false` (headless), `-Dphysics2d=enabled`, `-Dcpp_rtti=false`.
`resource_sqlite=auto` equals enabled. `showcase` builds resource packages, so
`-Dresource_tools=false` without `-Dexternal_nanres` requires `-Dshowcase=false`
(otherwise configure stops with an explanatory error). Keep that in mind when
configuring a tools-free sanitizer or minimal build directory.

Gotchas: `meson test` does not rebuild; do not edit the workspace while the full suite runs
(`nandina-subproject-fixture` packages the tree twice and byte-compares). After target-set
changes, a stale thin archive can require deleting `buildDir/nandina/libnandina.a` or reconfiguring.

## Change Workflow (review / refine / commit)

The usual collaboration is: a maintainer writes a sub-batch in the working tree, an agent reviews
it, completes gaps, verifies, and commits. Follow this order:

1. **Read before editing**: `git status`, `git diff`, the task statement, and the owning contract
   (D5 §8 for resource work). Build and run the relevant tests first so a pre-existing failure is
   not attributed to the review.
2. **Complete the behavior, not just compilation**: check the contract's exit criteria, error
   paths, non-snapshot/expiry semantics, and consumer migrations. Add the missing boundary tests
   rather than weakening existing assertions.
3. **Red-first for every fix**: temporarily break the line that implements the behavior and confirm
   the new test fails, then restore it. Do not weaken gates to make a change pass.
4. **Run the verification matrix** (below) on the final tree, not on a stale binary.
5. **Keep the first implementation uncommitted for maintainer review.** The maintainer may add
   fixes in the same working tree; then review hidden gaps and rerun affected verification.
   Only after that review cycle is closed, commit the whole reviewable sub-batch once, with a
   conventional prefix (`feat/fix/refactor/test/docs/perf/chore`) and a body stating behavior,
   verification and remaining boundaries. Push that approved combined commit; retry transient
   network failures. Do not auto-commit the first implementation or start the next batch early.
6. **Sync docs in the same change**: roadmap status, project status, `sdk_surface.md` for
   experimental/breaking API changes, `module_dependency.md` for boundary changes, and the owning
   reference document's implementation record.

### Verification matrix

| Scope | Command / evidence |
| --- | --- |
| Main suite | `meson compile -C buildDir && meson test -C buildDir --print-errorlogs` |
| Unit only | `meson test -C buildDir --suite unit --print-errorlogs` |
| ASan/UBSan | `meson compile -C buildDir-asan && meson test -C buildDir-asan --suite unit` |
| No RTTI | `meson compile -C buildDir-no-rtti && meson test -C buildDir-no-rtti --suite unit` |
| No SQLite UI | `meson compile -C buildDir-nosqlite && meson test -C buildDir-nosqlite --suite unit` |
| Pure tools | `meson compile -C buildDir-tools && meson test -C buildDir-tools` |
| Gates | `python3 tools/release_check.py --ci --build-dir buildDir` |
| Formatting | `PATH=<pinned venv>/bin:$PATH python3 tools/check_format.py` |
| Windows | see below; only claim it with a real exit code/log |

`window-lifecycle` is skipped in the ASan configuration because opening a real GPU window makes
Mesa's LeakSanitizer report a 256-byte driver-side leak. That is expected; do not report it as a
project leak. `release_check` may report SKIP for tools that are unavailable; a SKIP is not proof.
Display/GPU-dependent integrations (`sdf-device`, `sdf-state-probe`, `sdf-display-skip`) classify
an unusable session as SKIP (exit 77) by actually probing `SDL_Init`/`SDL_CreateGPUDevice`; do not
reintroduce environment-variable heuristics such as "DISPLAY is set", because tool sandboxes can
inherit dead display variables. `sdf-display-skip` forces a missing SDL video driver to verify the
77/1 classification deterministically.

### Windows verification (experimental)

Windows is verified on the operator-provided MSYS2 UCRT64 machine; never commit credentials or
tokens. Keep the tree in sync (network, or a `git bundle` when the remote is unreachable).

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cd D:\CLang\NandinaUI
git pull --ff-only            # or git fetch <bundle> refs/heads/main:refs/remotes/bundle/main
meson subprojects download    # SDK packaging fixtures bundle every wrap source (incl. optional box2d)
meson setup --reconfigure buildDir
ninja -C buildDir
meson test -C buildDir --print-errorlogs   # full suite: unit + integration (latest record 129/129 as of 2026-11-13)
```

- A reused build directory may keep a stale thin archive after a target-set change; delete
  `buildDir\nandina\libnandina.a` (or configure a clean directory) and rebuild.
- SSH runs in a non-interactive session: GPU/swapchain-dependent checks fail with
  `0x887A0022`. Run GPU device tests, SDF goldens, and any GUI interaction in an interactive
  desktop session; CPU paths can use `--renderer sdl2d` over SSH.
- The CPU-only tests (`nanres-cli`, `nanres-build-workflow`, `portable-stage`, `nanres-keys`,
  `notebook-data`) do run over SSH and belong to Windows verification: they exercise `pack`,
  `unchanged`, external files, portable staging, the generated key header with a real C++ compile
  and the notebook data layer (resource-driven migrations + repositories). They found both Windows
  packaging defects fixed in `3c86927`, so do not treat `--suite unit` alone as proof that
  packaging works.
- As of 2026-11-09 the **full** Windows suite is green (125 OK / 0 FAIL) after fixing five tooling
  portability defects: shader-artifact CRLF hashing, quoted/backslash `compile_commands` parsing in
  the header gate, POSIX fake paths in the format gate, `.obj` object suffixes in the tool-dependency
  fixture, and byte-exact fixture checkouts via `.gitattributes` (`-text`). Do not reintroduce a
  raw-byte assumption on a text file without that attribute. The SDK consumer fixture
  (`sdk-vendored-consumer`) is registered on Linux only: its `ldd`/rpath assertions are Linux
  loader semantics, and a deep Windows temp build path hits the 32K `CreateProcess` command-line
  limit. Windows SDK consumer delivery stays unverified. Record:
  `docs/engineering/windows_acceptance.md` §9.
- **High-DPI content scaling (P4.5a, 2026-11-09) and mixed-DPI multi-monitor (P4.5b, 2026-11-10)
  are implemented and verified on this machine** (primary 2880×1800@175%, second 2560×1440@125%).
  `WindowConfig::width/height` and the whole scene/input/IME seam are logical units; the SDL
  platform layer sizes the native window by `content_scale = display_scale / pixel_density`
  (1.75 / 1.25 here), sets the renderer scale to `display_scale`, converts pointer coordinates
  back to logical space and scales `SDL_SetTextInputArea`; text rasterizes at physical density;
  scale changes recompute all of the above, restore the author's logical window size and clamp
  the frame into the target display's usable area. Verified: window opens at 2100×1400 physical
  (175%); moving to the 125% display keeps logical 1200×800 with native 1500×1000 and
  render_scale 1.25; a real title-bar drag across the boundary works; a resize on the 125%
  display carries back as 2240×1540 at 175%; physical-coordinate sidebar clicks switch pages at
  both scales. Diagnostic log line per scale event: `SdlPlatformWindow: display scale …
  logical=… native=… pixels=… render_scale=…`. Tests/probes/goldens must use
  `WindowConfig::high_dpi=false` (fixed 1×) — the page probe has its own 1× host, so existing
  goldens are unaffected; do not compare goldens across DPI. Contract, evidence and residual
  mixed-DPI items: `docs/engineering/high_dpi_and_multi_display.md`. Real IME candidate placement,
  Linux Wayland fractional scaling remain unverified; do not claim full high-DPI support.
- **Manual visual acceptance (2026-11-10) passed for the showcase**: the maintainer reviewed
  10 page captures (5 pages × light/dark) plus 6 interaction states at 175% (record in
  `docs/engineering/windows_acceptance.md` §8; historical screenshots archived in git). Two findings:
  the Label page "Font style" specimens look identical because the builtin default family ships a
  single face (Caskaydia Cove Regular) and there is no synthetic bold/italic — **fixed by P4.7 on
  2026-11-10** (graded synthetic bold + oblique, page goldens unchanged; see
  `docs/engineering/font_synthesis.md`); and editable `TextField`s had no hover feedback — the
  default recipe now paints an accent hover fill plus a ring border (focused resets both), covered
  by `[widget][text-field][hover]` and `[theme][text-field][hover]` tests. Re-check the visual
  evidence before changing that rule.
- Windows refuses to rename a directory while a file inside it is open. Finalize prepared
  statements and close the SQLite connection with `sqlite3_close` (a `sqlite3_close_v2` with live
  statements defers the close and keeps the handle) before renaming the package directory.
- Keep format files byte-stable across platforms: write them with binary streams when a text-mode
  CRLF would change the on-disk format, and tolerate a trailing `\r` when reading legacy files
  (the package fingerprint is the current example).
- Sync without network: on Linux create a bundle with `git bundle create <file> main --not <old>`,
  copy it over, fetch it to `refs/remotes/bundle/main`, and `git reset --hard` that ref.
- The Windows machine currently has MSYS2 clang-format 23.1.3, which the format gate rejects by
  design. For `release_check`, install the pinned tool into a venv and put it first on `PATH`:
  `python -m venv buildDir\format-venv; buildDir\format-venv\Scripts\pip install clang-format==23.1.1`.

## Code Conventions & Common Patterns

- **Namespaces**: one module namespace `nandina::<module>` per directory; sub-namespaces such as
  `widget::authoring`, `widget::primitives`, `foundation::utf8`. Import individual names; never
  `using namespace`.
- **Naming**: public framework types use the `Nan` prefix; files `snake_case`; functions/methods
  lower-case; private members trailing `_`; `enum class` values lower-case; macros upper-case.
- **Signatures**: trailing return types, `[[nodiscard]]` on queries, `noexcept` on non-throwing
  handles/destructors, concepts instead of runtime checks. Header guards are
  `NANDINA_EXPERIMENT_<MODULE>_<FILE>_HPP` (historical literal).
- **No RTTI**: builds may use `-Dcpp_rtti=false`. No `dynamic_cast`/`typeid`. Use explicit virtual
  `as_*()` hooks or `static const int` type-token addresses (`page_key`, `params_key`, `store_key`).
- **Errors**: recoverable failures use `std::expected` with typed structs (`ResourceError`,
  `FontError`, `RoutesError`, `NavigationError`). Exceptions are for misuse/call-order only.
  `navigate()` reports failures through `NanWindow::on_error`, not exceptions.
- **Threading**: the reactive graph is single-threaded. Background work uses
  `BackgroundExecutor`/`AsyncScope` and re-enters via `UiDispatcher::post`/`drain` in the `tasks`
  phase. Do not call `Signal::set` from a worker. Caches take their own locks; texture uploads
  happen on the UI thread.
- **DI seams**: `IPlatformWindow`, `IRenderDevice`, `IImageDecoder`, `IResourceBackend`,
  `ITextLayoutBackend`/`ITextLayoutRenderer`, `FontLoader`, `ThemeManager`, `TextureCache`,
  `IClipboard`. Inject through application/window/build context; no service locator/globals.
- **State**: `Signal<T>`, `Computed<T>`, `Effect`/`EffectScope`, `Event`/`Subscription`,
  `Property<T>`, `batch(...)`; lifetime and callback guarding belong to `ReactiveScope`
  (invalidate generation → events → effects → computeds → signals).
- **Resources**: carry full `ResolvedResource`/`ResolvedStream` scope through consumers. Never key
  a shared cache by raw ID/key alone; use `scope_identity(...)`. Honor
  `ResourceConsistency` and `invalidate(resolved)` vs `invalidate_wide(...)`.
- **Resource identity**: `[[resources]]` in `resources.toml` may declare `key` together with a
  relative `path`; an explicit mapping wins over the path-derived key, the file may live outside
  the scan roots, and directories, absolute/rooted paths or `.`/`..` are rejected. The scanner
  receives those paths through `ResourceScanOptions::mapped_paths` and neither derives a key nor
  reports diagnostics for them, so a root file whose path cannot form a canonical key can still be
  mapped explicitly. Compare path identity with `resource_path_identity(...)` (absolute + normalized
  generic string, ASCII case-folded on Windows); never compare raw `generic_string()` spellings.
  Derived keys follow `derive_resource_key(prefix, relative)` = `prefix + "/" + relative`;
  `ResourceKey` still only accepts lowercase canonical segments. New record IDs come from
  `derive_resource_id(package_id, key)` (version prefix + NUL + big-endian u32 lengths +
  package_id + key, SHA-256 truncated to 128 bit); it is implemented in
  `tools/resource_manifest.cpp` (tools layer, OpenSSL) so keep it out of the runtime core. Never
  invent random IDs for new keys. `build_resource_lock` always writes derived IDs; `scan` fails on
  legacy random IDs unless `--rewrite-lock` is explicit, and lock loading lists duplicate-ID or
  duplicate-key collisions. `--lock`/`--rewrite-lock` are manifest-mode only (raw scan overrides
  reject them); a lock whose `package_id` differs from the policy fails before migration advice.
  The build helper writes the lock to `<output>.lock.toml` in the build tree (`--lock <path>`); do
  not reintroduce content-hash identity inheritance or source-tree lock writes from the normal
  build. `nanres keys --header <path>` emits the optional author constant header: logical keys
  only, `RESOURCE_*` symbols inside `nandina::resource_keys::pkg_*` (package-id `.`/`-`/`_` are
  escaped as `DOT`/`DASH`/`UNDERSCORE`), alias constants included, symbol collisions fail loudly,
  and an unchanged header is not rewritten. Treat it as a build-side generated input, never as a
  hand-maintained source of truth.
- **Components**: follow `docs/engineering/adding_a_component.md`; recipe/default/style edits span
  `theme/visual_state.hpp`, `design_system.hpp/.cpp`, and component code. Use semantic tokens.
- **Formatting**: clang-format 23.1.1 only, column limit 100, 4-space indent, namespace
  indentation, pointer-left. Format changed files only; never reformat the repo.
- **New files**: add `.cpp/.hpp` to the relevant list in `nandina/meson.build` (no globbing);
  classify new headers in `tools/header_surface.toml` and confirm their level manually.

## Important Files

- `nandina/app/nan_application.hpp`, `nandina/app/nan_window.cpp` (frame loop, `tick()` ~514-640),
  `nandina/app/nan_router.hpp`, `nandina/app/nan_page.hpp`
- `nandina/foundation/input.hpp` (key identities), `nandina/scene/input_event.hpp`
- `nandina/reactive/graph.hpp`, `signal.hpp`, `computed.hpp`, `effect.hpp`, `scope.hpp`, `property.hpp`
- `nandina/scene/scene_tree.hpp`, `control.hpp`, `node.hpp`, `frame_scheduler.hpp`
- `nandina/render/render_device.hpp`, `draw_context.hpp`, `texture_cache.hpp`, `image_decoder.hpp`
- `nandina/resource/resource_manager.hpp`, `resource_backend.hpp`, `resource_stream.hpp`
- `nandina/text/text_layout.hpp`, `font_loader.hpp`, `font_pipeline.hpp`, `glyph_atlas.hpp`
- `nandina/theme/design_system.hpp`, `theme_manager.hpp`
- `nandina/widget/authoring.hpp`, `build_context.hpp`, `controls.hpp`
- `nandina/app/platform_window.hpp` (host seam), `nandina/render/recording_device.hpp` (internal probe)
- `meson.build`, `meson_options.txt`, `nandina/meson.build`, `nandina/resource/meson.build`,
  `tests/meson.build`, `tests/resource/meson.build`
- `tools/header_surface.toml`, `tools/check_format.py`, `tools/check_headers.py`,
  `tools/check_test_suites.py`, `tools/release_check.py`, `tools/check_tool_dependencies.py`,
  `tools/capture_backend_golden.py`, `tools/compare_backend_golden.py`,
  `tools/approve_backend_golden.py`, `tools/check_backend_budget.py`, `tools/copy_runtime_dlls.py`
- `docs/engineering/development_loop.md`, `coding_conventions.md`, `module_dependency.md`,
  `sdk_surface.md`, `dependency_policy.md`, `adding_a_component.md`

## Runtime/Tooling Preferences

- **OS/compiler**: Linux desktop; GCC ≥ 16 or Clang ≥ 21 with C++26. Ninja, CMake, pkg-config,
  Python 3.11+ (`tomllib`); system OpenSSL ≥ 3.0 when building resource tools.
- **Meson**: CI pins **1.7.2**. Reconfigure only after build-file changes; build dirs are ignored
  and local names include `buildDir`, `buildDir-asan`, `buildDir-nosqlite`, `buildDir-no-rtti`,
  `buildDir-tools`.
- **Dependencies**: default `vendored`; wraps are `wrap-git` with full 40-hex commit pins.
  SDL3 supports `system|vendored|auto` and static/shared. SQLite is the in-tree amalgamation under
  `third_party/sqlite3`; only the font data is a git submodule. Use
  `meson subprojects download` then `--wrap-mode=nodownload` for offline builds.
- **Tooling**: clang-format is pinned to **23.1.1**; `check_format.py` refuses other versions.
  `.clang-tidy` is editor/optional and not run by CI. `.clangd` expects `buildDir/compile_commands.json`.
- **Platforms**: Windows uses MSYS2 UCRT64 (experimental); macOS is unsupported. Do not claim
  Windows/macOS verification without real evidence.

## Testing & QA

- **Frameworks**: Catch2 v3 for C++; Python 3 scripts for CLI/build/workflow tests. No pytest.
- **Registration**: every test must declare suite `unit` (C++) or `integration` (Python/build).
  Register in `tests/meson.build` or `tests/resource/meson.build`; missing suites silently lose
  sanitizer coverage and fail `tools/check_test_suites.py`.
- **Red first**: a new capability needs a test that fails when the relevant implementation line is
  deliberately broken. Record the failing check, then make it pass. Add regression tests for
  bugs; avoid tests that merely re-pin incidental wording/implementation.
- **Determinism**: fixed fonts/sizes/frame counts, analytic expected values, tolerances only where
  necessary. Do not assert whole-image means or duplicate existing coverage.
- **Suites**: normal full suite, ASan/UBSan unit, no-RTTI unit, no-SQLite unit, and the pure-tools
  build are the standard matrix; compile and test in one `&&` chain. The ASan configuration keeps
  window tests disabled (driver-side LSan); `LSAN_OPTIONS=detect_leaks=0` is available when a local
  font-pipeline allocation report needs to be separated from a real failure.
- **Skips**: window tests map Catch2 skip to Meson 77; `window-lifecycle` is skipped in ASan on
  driver-side LeakSanitizer. GPU/SDF page-golden and performance work are local/release checks;
  the CPU-path page-golden gate is a **blocking** CI workflow (`visual-golden.yml`, promoted
  2026-11-14) that auto-covers every approved Linux CPU page; do not add new pages to the
  workflow's page list — approve their manifest entry instead.
- **Golden/visual**: page goldens compare per-channel tolerances against approved entries; capture
  never overwrites approved baselines, and approval needs human review metadata. Never copy
  baselines across platforms. The plain-language overview and the full capture/approve workflow
  live in `docs/engineering/visual_regression.md` §0; a new page only gets a baseline after it is
  registered in `probe/cross_platform/desktop/page_probe.cpp` (with a mounted resource package
  when it uses `res://`), captured per platform/render path, reviewed and approved.
- **Coverage expectation**: no numeric percentage gate; require behavioral coverage of new public
  API/boundaries and configuration-specific builds. Do not edit tracked files during a full suite
  run, and do not trust a green `release_check` that reports SKIPs for unavailable tools.
- **Standalone examples & playground boundary**: full example apps live in the external
  `NandinaExample` repository (in-tree `examples/notebook` retired 2026-12-04); UI/interaction
  experiments live in the untracked `playground/` and are never cited as CI evidence. Reusable
  widgets and visual baselines live in `showcase/` and `tests/`.

### D2 review history

D2 step-3/4/4a–4d/Shell review cycles are closed (commits `995e6ae`, `4746173`, `fef829a`,
`3e2542a`, `f383201`, `5061b39`, `f821f40`, `d9d234c`), and the D2 closure + reduced-motion
lifecycle hardening batches (`878c960`, 2026-12-01; §21) are reviewed. Per-step evidence, Windows
D3D12 + Linux Wayland/Vulkan (RADV) offscreen & default-swapchain readback, and the remaining
color-gate boundaries live in [theme_authoring_and_state.md](docs/engineering/theme_authoring_and_state.md);
the registration policy is wired (`shadow` default) but is not a full color/accessibility
certification, and untested GPU drivers, X11, and non-8-bit-sRGB/HDR targets remain open.
