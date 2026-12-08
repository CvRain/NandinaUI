/// showcase/pages/v2/lab_skeleton_pages.cpp — Stage 2 S2-B 骨架实现。
///
/// S2-C / S2-D 会按批次将各页迁入独立 .cpp 实现；骨架遵循同一套 LabChrome 约束
/// （纯语义 token、紧凑 <=84px 页头、960px 宽度、无动画/随机/异步）。

#include "lab_pages.hpp"

#include "../../component_catalog.hpp"
#include "../../components/lab_chrome.hpp"
#include "../../page_registry.hpp"

#include <nandina/widget/badge.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/label.hpp>

#include <array>
#include <string>
#include <string_view>

namespace nandina::showcase
{
    namespace
    {
        [[nodiscard]] auto component_name(const ComponentId id) -> std::string_view {
            for (const auto& info: kComponentCatalog) {
                if (info.id == id) {
                    return info.name;
                }
            }
            return "unknown";
        }

        [[nodiscard]] auto build_skeleton_page(
            app::PageContext& context,
            const PageId page_id,
            const std::string_view summary,
            const std::string_view static_matrix_note,
            const std::string_view interactive_lab_note
        ) -> widget::View {
            auto ui = context.ui();
            const auto chrome = make_lab_chrome(ui);
            const auto* descriptor = find_page_by_id(page_id);
            const std::string_view title_zh = descriptor != nullptr ? descriptor->title : "页面";
            const std::string_view title_en =
                descriptor != nullptr ? descriptor->english_title : "Page";
            const std::array<std::string_view, 2> tags = {"Stage 2", "Skeleton"};

            auto badge_wrap =
                ui.wrap()
                    .gap(chrome.sm)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.sm](widget::Wrap& wrap) { wrap.set_run_gap(gap); });
            if (descriptor != nullptr && !descriptor->components.empty()) {
                for (const auto component: descriptor->components) {
                    badge_wrap.children(
                        ui.make<widget::Badge>(std::string(component_name(component)))
                    );
                }
            }
            else {
                badge_wrap.children(ui.make<widget::Badge>("System / Tokens"));
            }

            auto static_card =
                lab_card(ui, chrome, "首屏静态矩阵区", static_matrix_note, badge_wrap.build());
            auto interactive_card = lab_card(
                ui,
                chrome,
                "交互验收区",
                interactive_lab_note,
                ui.make<widget::Label>("S2-C / S2-D 填充真实可编程态与交互实验。")
                    .typography_role(theme::TypographyRole::body)
                    .color_token(theme::ColorToken::muted_foreground)
                    .text_wrap(text::TextWrap::wrap)
                    .text_overflow(text::TextOverflow::clip)
                    .width(widget::authoring::fill)
                    .build()
            );

            return lab_page_shell(
                ui,
                chrome,
                lab_page_header(ui, chrome, title_zh, title_en, summary, tags),
                lab_grid_row(ui, chrome, std::move(static_card), std::move(interactive_card))
            );
        }
    } // namespace

    auto OverviewPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::overview,
            "1.0 官方组件视觉验收与回归基准总览，映射全部 46 个公开组件。",
            "展示 13 页实验室目录与 46 组件覆盖摘要。",
            "点击分类卡片直接跳转至对应组件实验室页面。"
        );
    }

    auto FoundationsPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::foundations,
            "语义色板角色、TypographyRole / TextSize / Leading 与 4px 间距/圆角/边框/阴影令牌。",
            "首屏展示色板色卡与排版阶梯静态矩阵。",
            "核对亮暗对比度与文本缩放边界。"
        );
    }

    auto ActionsPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::actions,
            "按钮、按钮组、两态切换与可移除标签的变体、尺寸、禁用态与交互实验。",
            "并排展示 Button tone/treatment/size、ButtonGroup、Toggle/ToggleGroup、Chip 静态态。",
            "实时验证 hover/pressed/Tab 聚焦与 Chip 移除回调。"
        );
    }

    auto InputsPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::inputs,
            "单行/多行输入、选择器、可筛选下拉、复选半选、单选、开关与滑块的表单矩阵。",
            "覆盖 normal / disabled / read_only / invalid / indeterminate / placeholder 静态态。",
            "实时输入、IME 组合、下拉滚动筛选与键盘导航验收。"
        );
    }

    auto DisplayPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::display,
            "文本换行省略、对齐、图片裁剪锚点、头像、徽章与单双线分隔符。",
            "首屏展示 Label wrap+ellipsis、Image cover 锚点、Avatar、Badge 与 Divider 矩阵。",
            "验证动态文本绑定、图片缩放裁切与自定义徽章规格。"
        );
    }

    auto FeedbackPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::feedback,
            "告警提示、确定性进度条、加载指示、骨架占位与空状态。",
            "并排展示 Alert 各 tone、ProgressBar、固定 dt Spinner、Skeleton 与 EmptyState。",
            "交互关闭 Alert、调整进度值与切换减弱动效。"
        );
    }

    auto DataViewsPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::data_views,
            "静态 Table 与虚拟化 DataTable / ListView / TreeView 的选择、排序与展开契约。",
            "首屏并排展示 Table、DataTable、ListView 与 TreeView 选中/当前行/展开态。",
            "实时滚动虚拟化窗口、列排序、Shift/Ctrl 多选与树节点折叠。"
        );
    }

    auto NavigationPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::navigation,
            "标签栏、面包屑、分页与折叠/手风琴的导航与展开状态。",
            "首屏展示 Tabs、Breadcrumb、Pagination、Collapsible 与 Accordion 展开/收起态。",
            "键盘左右漫游、分页切换与手风琴单/多展开交互验收。"
        );
    }

    auto OverlaysPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::overlays,
            "Tooltip、Popover、HoverCard、DropdownMenu 与 ContextMenu 的停靠、翻转与长列表滚动。",
            "首屏展示锚定触发器、说明标签与长列表/勾选菜单入口。",
            "真实打开浮层、右键菜单、递归子菜单与滚轮/键盘漫游。"
        );
    }

    auto DialogsPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::dialogs,
            "Dialog、AlertDialog、Sheet 抽屉与 CommandPalette 命令面板的焦点圈定与恢复。",
            "首屏展示四类模态入口与焦点恢复摘要。",
            "真实打开模态面板，验收 Esc 取消、背景遮罩、焦点陷阱与关闭恢复。"
        );
    }

    auto LayoutPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::layout,
            "Card、Surface、AspectRatio、Resizable、AnchorCanvas 与线性/换行/滚动容器。",
            "首屏展示 Surface/Card、AspectRatio 比例框、Resizable 分栏与 AnchorCanvas 停靠。",
            "拖拽 Resizable 手柄、切换锚点停靠边与验证滚动边界。"
        );
    }

    auto InteractionPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::interaction,
            "PointerArea / GestureArea、键盘焦点环、Tab 顺序、禁用屏蔽与语义树抽样。",
            "首屏展示焦点顺序卡片、交互区边界与语义角色/状态摘要。",
            "使用 Tab/Shift+Tab、指针拖拽/点击与键盘快捷键验收真实运行时状态。"
        );
    }

    auto ThemeMotionPage::build(app::PageContext& context) -> widget::View {
        return build_skeleton_page(
            context,
            PageId::theme_motion,
            "default / butter / fluent / material 主题色板令牌预览、Light/Dark 与 reduced_motion 边界。",
            "首屏展示 4 主题族 token/palette 实例预览卡片与亮暗对比样本（零 API 变更）。",
            "实时切换全局 ThemeManager 主题族、亮暗外观与减弱动效查看完整配方规则。"
        );
    }
} // namespace nandina::showcase
