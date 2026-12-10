/// showcase/page_registry.cpp — Stage 2 单一页面注册表实现。

#include "page_registry.hpp"

#include "pages/v2/lab_pages.hpp"

#include <array>

namespace nandina::showcase
{
    namespace
    {
        template<typename PageT>
        [[nodiscard]] auto key_of() noexcept -> app::PageKey {
            return app::page_key<PageT>();
        }

        template<typename PageT>
        [[nodiscard]] auto make_route_entry(app::RouteOptions options) -> app::RouteEntry {
            return app::route<PageT>(std::move(options));
        }

        template<typename PageT>
        [[nodiscard]] auto start_page(app::NanRouter& router) -> bool {
            return router.start<PageT>();
        }

        constexpr std::array kFoundationsComponents = {
            ComponentId::label,
            ComponentId::divider,
        };
        constexpr std::array kActionsComponents = {
            ComponentId::button,
            ComponentId::button_group,
            ComponentId::toggle,
            ComponentId::toggle_group,
            ComponentId::chip,
        };
        constexpr std::array kInputsComponents = {
            ComponentId::text_field,
            ComponentId::text_area,
            ComponentId::select,
            ComponentId::combobox,
            ComponentId::checkbox,
            ComponentId::radio_button,
            ComponentId::switch_control,
            ComponentId::slider,
        };
        constexpr std::array kDisplayComponents = {
            ComponentId::image,
            ComponentId::avatar,
            ComponentId::badge,
            ComponentId::divider,
            ComponentId::label,
        };
        constexpr std::array kFeedbackComponents = {
            ComponentId::alert,
            ComponentId::progress_bar,
            ComponentId::spinner,
            ComponentId::skeleton,
            ComponentId::empty_state,
        };
        constexpr std::array kDataViewsComponents = {
            ComponentId::table,
            ComponentId::data_table,
            ComponentId::list_view,
            ComponentId::tree_view,
        };
        constexpr std::array kNavigationComponents = {
            ComponentId::tabs,
            ComponentId::breadcrumb,
            ComponentId::pagination,
            ComponentId::collapsible,
            ComponentId::accordion,
        };
        constexpr std::array kOverlaysComponents = {
            ComponentId::tooltip,
            ComponentId::popover,
            ComponentId::hover_card,
            ComponentId::dropdown_menu,
            ComponentId::context_menu,
        };
        constexpr std::array kDialogsComponents = {
            ComponentId::dialog,
            ComponentId::alert_dialog,
            ComponentId::sheet,
            ComponentId::command_palette,
        };
        constexpr std::array kLayoutComponents = {
            ComponentId::card,
            ComponentId::aspect_ratio,
            ComponentId::resizable,
        };
        constexpr std::array kInteractionComponents = {
            ComponentId::pointer_area,
            ComponentId::gesture_area,
        };

        constexpr std::size_t kV2PageCount = 13;

        const std::array<PageDescriptor, kV2PageCount> kAllPages = {{
            // ─── Stage 2 Pages (13) ─────────────────────────────────────────
            {
                .id = PageId::overview,
                .key = "overview",
                .route_address = "overview",
                .title = "总览",
                .english_title = "Overview",
                .nav_group = "总览",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = {},
                .page_key_fn = &key_of<OverviewPage>,
                .route_fn = &make_route_entry<OverviewPage>,
                .start_fn = &start_page<OverviewPage>,
            },
            {
                .id = PageId::foundations,
                .key = "foundations",
                .route_address = "foundations",
                .title = "令牌与排版",
                .english_title = "Foundations",
                .nav_group = "基础",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kFoundationsComponents,
                .page_key_fn = &key_of<FoundationsPage>,
                .route_fn = &make_route_entry<FoundationsPage>,
                .start_fn = &start_page<FoundationsPage>,
            },
            {
                .id = PageId::actions,
                .key = "actions",
                .route_address = "components/actions",
                .title = "动作与切换",
                .english_title = "Actions",
                .nav_group = "组件",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kActionsComponents,
                .page_key_fn = &key_of<ActionsPage>,
                .route_fn = &make_route_entry<ActionsPage>,
                .start_fn = &start_page<ActionsPage>,
            },
            {
                .id = PageId::inputs,
                .key = "inputs",
                .route_address = "components/inputs",
                .title = "输入与表单",
                .english_title = "Inputs",
                .nav_group = "组件",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kInputsComponents,
                .page_key_fn = &key_of<InputsPage>,
                .route_fn = &make_route_entry<InputsPage>,
                .start_fn = &start_page<InputsPage>,
            },
            {
                .id = PageId::display,
                .key = "display",
                .route_address = "components/display",
                .title = "展示与媒体",
                .english_title = "Display",
                .nav_group = "组件",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = true,
                .components = kDisplayComponents,
                .page_key_fn = &key_of<DisplayPage>,
                .route_fn = &make_route_entry<DisplayPage>,
                .start_fn = &start_page<DisplayPage>,
            },
            {
                .id = PageId::feedback,
                .key = "feedback",
                .route_address = "components/feedback",
                .title = "反馈与状态",
                .english_title = "Feedback",
                .nav_group = "组件",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kFeedbackComponents,
                .page_key_fn = &key_of<FeedbackPage>,
                .route_fn = &make_route_entry<FeedbackPage>,
                .start_fn = &start_page<FeedbackPage>,
            },
            {
                .id = PageId::data_views,
                .key = "data_views",
                .route_address = "components/data_views",
                .title = "数据视图",
                .english_title = "Data Views",
                .nav_group = "组件",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kDataViewsComponents,
                .page_key_fn = &key_of<DataViewsPage>,
                .route_fn = &make_route_entry<DataViewsPage>,
                .start_fn = &start_page<DataViewsPage>,
            },
            {
                .id = PageId::navigation,
                .key = "navigation",
                .route_address = "components/navigation",
                .title = "导航与折叠",
                .english_title = "Navigation",
                .nav_group = "组件",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kNavigationComponents,
                .page_key_fn = &key_of<NavigationPage>,
                .route_fn = &make_route_entry<NavigationPage>,
                .start_fn = &start_page<NavigationPage>,
            },
            {
                .id = PageId::overlays,
                .key = "overlays",
                .route_address = "overlays/menus",
                .title = "弹层与菜单",
                .english_title = "Overlays",
                .nav_group = "浮层",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kOverlaysComponents,
                .page_key_fn = &key_of<OverlaysPage>,
                .route_fn = &make_route_entry<OverlaysPage>,
                .start_fn = &start_page<OverlaysPage>,
            },
            {
                .id = PageId::dialogs,
                .key = "dialogs",
                .route_address = "overlays/dialogs",
                .title = "对话框与面板",
                .english_title = "Dialogs & Sheets",
                .nav_group = "浮层",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kDialogsComponents,
                .page_key_fn = &key_of<DialogsPage>,
                .route_fn = &make_route_entry<DialogsPage>,
                .start_fn = &start_page<DialogsPage>,
            },
            {
                .id = PageId::layout,
                .key = "layout",
                .route_address = "layout/composition",
                .title = "布局与容器",
                .english_title = "Layout & Composition",
                .nav_group = "布局",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kLayoutComponents,
                .page_key_fn = &key_of<LayoutPage>,
                .route_fn = &make_route_entry<LayoutPage>,
                .start_fn = &start_page<LayoutPage>,
            },
            {
                .id = PageId::interaction,
                .key = "interaction",
                .route_address = "system/interaction",
                .title = "交互与焦点",
                .english_title = "Interaction & Focus",
                .nav_group = "系统",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = kInteractionComponents,
                .page_key_fn = &key_of<InteractionPage>,
                .route_fn = &make_route_entry<InteractionPage>,
                .start_fn = &start_page<InteractionPage>,
            },
            {
                .id = PageId::theme_motion,
                .key = "theme_motion",
                .route_address = "system/theme_motion",
                .title = "主题与动效",
                .english_title = "Theme & Motion",
                .nav_group = "系统",
                .legacy = false,
                .golden = true,
                .deterministic = true,
                .needs_assets = false,
                .components = {},
                .page_key_fn = &key_of<ThemeMotionPage>,
                .route_fn = &make_route_entry<ThemeMotionPage>,
                .start_fn = &start_page<ThemeMotionPage>,
            },
        }};

        [[nodiscard]] auto make_entry_for(
            const PageId id,
            const std::string_view address_override = {},
            const std::string_view nav_group_override = {},
            const bool show_in_nav = true
        ) -> app::RouteEntry {
            const auto* page = find_page_by_id(id);
            return page->route_fn(
                app::RouteOptions {
                    .address = std::string(
                        address_override.empty() ? page->route_address : address_override
                    ),
                    .title = std::string(page->title),
                    .nav_group = std::string(
                        nav_group_override.empty() ? page->nav_group : nav_group_override
                    ),
                    .show_in_nav = show_in_nav,
                }
            );
        }
    } // namespace

    auto all_pages() noexcept -> std::span<const PageDescriptor> {
        return kAllPages;
    }

    auto v2_pages() noexcept -> std::span<const PageDescriptor> {
        return kAllPages;
    }

    auto find_page_by_id(const PageId id) noexcept -> const PageDescriptor* {
        for (const auto& page: kAllPages) {
            if (page.id == id) {
                return &page;
            }
        }
        return nullptr;
    }

    auto find_page_by_key(const std::string_view key) noexcept -> const PageDescriptor* {
        for (const auto& page: kAllPages) {
            if (page.key == key) {
                return &page;
            }
        }
        return nullptr;
    }

    auto find_page_by_page_key(const app::PageKey key) noexcept -> const PageDescriptor* {
        for (const auto& page: kAllPages) {
            if (page.page_key_fn != nullptr && page.page_key_fn() == key) {
                return &page;
            }
        }
        return nullptr;
    }

    auto build_v2_routes() -> app::Routes {
        return app::Routes {
            make_entry_for(PageId::overview),
            make_entry_for(PageId::foundations),
            make_entry_for(PageId::actions),
            make_entry_for(PageId::inputs),
            make_entry_for(PageId::display),
            make_entry_for(PageId::feedback),
            make_entry_for(PageId::data_views),
            make_entry_for(PageId::navigation),
            make_entry_for(PageId::overlays),
            make_entry_for(PageId::dialogs),
            make_entry_for(PageId::layout),
            make_entry_for(PageId::interaction),
            make_entry_for(PageId::theme_motion),
        };
    }
} // namespace nandina::showcase
