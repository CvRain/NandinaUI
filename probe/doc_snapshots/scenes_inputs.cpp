//
// probe/doc_snapshots/scenes_inputs — 输入与选择类组件文档预览场景。
//
// 覆盖 10 个核心输入控件：Checkbox / Switch / Toggle / ToggleGroup / ButtonGroup /
// RadioButton / Slider / TextArea / Select / Combobox。
//

#include "scene_helpers.hpp"
#include "scene_registry.hpp"

#include <nandina/theme/design_system.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/button_group.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/combobox.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/menu_item.hpp>
#include <nandina/widget/radio_button.hpp>
#include <nandina/widget/radio_group.hpp>
#include <nandina/widget/select.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_area.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nandina::doc_snapshots
{
    namespace
    {
        using foundation::NanInsets;
        using theme::ButtonTone;
        using theme::ButtonTreatment;
        using theme::ColorToken;
        using theme::ScalarToken;
        using theme::ThemeColor;
        using theme::ThemeScalar;
        using widget::authoring::fill;

        [[nodiscard]] auto subtle_card_style() -> theme::BoxStyle {
            return theme::BoxStyle {
                .fill = ThemeColor::token(ColorToken::background),
                .border = ThemeColor::token(ColorToken::border),
                .border_width = ThemeScalar::token(ScalarToken::border_thin),
                .radius = ThemeScalar::token(ScalarToken::radius_md),
            };
        }

        // ─── 1. Checkbox ────────────────────────────────────────────────────────
        auto build_checkbox_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto left_col =
                ui.column(
                      section_caption(ui, "基础与三态（unchecked / checked / indeterminate）"),
                      ui.make<widget::Checkbox>("接收版本更新通知", false),
                      ui.make<widget::Checkbox>("自动保存未提交草稿", true),
                      ui.make<widget::Checkbox>("全选（部分已选）").indeterminate(true)
                )
                    .gap(14.0F)
                    .width(fill)
                    .build();

            auto right_col =
                ui.column(
                      section_caption(ui, "多行标签与禁用态（label_max_lines / disabled）"),
                      ui.make<widget::Checkbox>(
                            "启用 GPU 硬件加速与离屏 SDF 抗锯齿渲染（修改后下次启动生效）",
                            true
                      )
                          .label_max_lines(2)
                          .width(fill),
                      ui.make<widget::Checkbox>("允许匿名诊断上报（策略锁定）", false)
                          .disabled(true),
                      ui.make<widget::Checkbox>("遵循系统无障碍高对比度偏好", true).disabled(true)
                )
                    .gap(14.0F)
                    .width(fill)
                    .build();

            auto columns =
                ui.row(ui.expanded(std::move(left_col)), ui.expanded(std::move(right_col)))
                    .gap(24.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(columns), 24.0F);
        }

        // ─── 2. Switch ──────────────────────────────────────────────────────────
        auto build_switch_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto focused_switch =
                ui.make<widget::Switch>("实时同步桌面主题外观（聚焦态）", true).build();

            auto active_col = ui.column(
                                    section_caption(ui, "常规状态（关闭 / 开启 / 聚焦）"),
                                    ui.make<widget::Switch>("自动检查版本更新", false),
                                    ui.make<widget::Switch>("启用硬件加速渲染", true),
                                    focused_switch
            )
                                  .gap(14.0F)
                                  .width(fill)
                                  .build();

            auto disabled_col =
                ui.column(
                      section_caption(ui, "策略锁定（disabled）"),
                      ui.make<widget::Switch>("发送匿名遥测数据", false).disabled(true),
                      ui.make<widget::Switch>("强制沙箱安全隔离", true).disabled(true)
                )
                    .gap(14.0F)
                    .width(fill)
                    .build();

            auto card_body =
                ui.row(ui.expanded(std::move(active_col)), ui.expanded(std::move(disabled_col)))
                    .gap(28.0F)
                    .width(fill)
                    .build();

            auto settings_card = ui.surface(std::move(card_body))
                                     .box_style(subtle_card_style())
                                     .padding(NanInsets::all(18.0F))
                                     .width(fill)
                                     .build();

            auto content = ui.column(
                                 section_caption(ui, "系统偏好设置卡片（Switch）"),
                                 std::move(settings_card)
            )
                               .gap(12.0F)
                               .width(fill)
                               .build();

            std::weak_ptr<widget::Switch> weak_switch = focused_switch;
            after_mount = [weak_switch] {
                if (const auto sw = weak_switch.lock()) {
                    sw->request_focus();
                }
            };

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 3. Toggle ──────────────────────────────────────────────────────────
        auto build_toggle_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto treatments = ui.row(
                                    ui.make<widget::Toggle>("幽灵 未按")
                                        .treatment(ButtonTreatment::ghost)
                                        .checked(false),
                                    ui.make<widget::Toggle>("幽灵 已按")
                                        .treatment(ButtonTreatment::ghost)
                                        .checked(true),
                                    ui.make<widget::Toggle>("描边 未按")
                                        .treatment(ButtonTreatment::outlined)
                                        .checked(false),
                                    ui.make<widget::Toggle>("描边 已按")
                                        .treatment(ButtonTreatment::outlined)
                                        .checked(true),
                                    ui.make<widget::Toggle>("柔和 未按")
                                        .treatment(ButtonTreatment::tonal)
                                        .checked(false),
                                    ui.make<widget::Toggle>("柔和 已按")
                                        .treatment(ButtonTreatment::tonal)
                                        .checked(true)
            )
                                  .gap(10.0F)
                                  .cross_alignment(widget::LayoutAlignment::center)
                                  .build();

            auto tones_and_disabled = ui.row(
                                            ui.make<widget::Toggle>("主要 Primary")
                                                .tone(ButtonTone::primary)
                                                .treatment(ButtonTreatment::outlined)
                                                .checked(true),
                                            ui.make<widget::Toggle>("危险 未按")
                                                .tone(ButtonTone::danger)
                                                .treatment(ButtonTreatment::outlined)
                                                .checked(false),
                                            ui.make<widget::Toggle>("危险 已按")
                                                .tone(ButtonTone::danger)
                                                .treatment(ButtonTreatment::outlined)
                                                .checked(true),
                                            ui.make<widget::Toggle>("危险 Tonal")
                                                .tone(ButtonTone::danger)
                                                .treatment(ButtonTreatment::tonal)
                                                .checked(true),
                                            ui.make<widget::Toggle>("禁用 未按")
                                                .treatment(ButtonTreatment::outlined)
                                                .disabled(true),
                                            ui.make<widget::Toggle>("禁用 已按")
                                                .treatment(ButtonTreatment::outlined)
                                                .checked(true)
                                                .disabled(true)
            )
                                          .gap(10.0F)
                                          .cross_alignment(widget::LayoutAlignment::center)
                                          .build();

            auto content =
                ui.column(
                      section_caption(ui, "外观样式：未按下 vs 已按下（ghost / outlined / tonal）"),
                      std::move(treatments),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(ui, "语义色调与禁用态（primary / danger / disabled）"),
                      std::move(tones_and_disabled)
                )
                    .gap(14.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 4. ToggleGroup ─────────────────────────────────────────────────────
        auto build_toggle_group_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto align_group = widget::ToggleGroup::create();
            align_group->set_mode(widget::ToggleGroupMode::single);
            align_group->set_allow_empty(false);
            align_group->set_orientation(widget::RovingOrientation::horizontal);

            auto align_row = ui.row(
                                   ui.make<widget::Toggle>("左对齐", align_group)
                                       .treatment(ButtonTreatment::ghost),
                                   ui.make<widget::Toggle>("居中", align_group)
                                       .treatment(ButtonTreatment::ghost),
                                   ui.make<widget::Toggle>("右对齐", align_group)
                                       .treatment(ButtonTreatment::ghost)
            )
                                 .gap(4.0F)
                                 .cross_alignment(widget::LayoutAlignment::center)
                                 .build();
            align_group->select(0);

            auto align_toolbar = ui.surface(std::move(align_row))
                                     .box_style(subtle_card_style())
                                     .padding(NanInsets::all(4.0F))
                                     .build();

            auto style_group = widget::ToggleGroup::create();
            style_group->set_mode(widget::ToggleGroupMode::multiple);
            style_group->set_orientation(widget::RovingOrientation::horizontal);

            auto style_row = ui.row(
                                   ui.make<widget::Toggle>("加粗", style_group)
                                       .treatment(ButtonTreatment::ghost),
                                   ui.make<widget::Toggle>("斜体", style_group)
                                       .treatment(ButtonTreatment::ghost),
                                   ui.make<widget::Toggle>("下划线", style_group)
                                       .treatment(ButtonTreatment::ghost),
                                   ui.make<widget::Toggle>("删除线", style_group)
                                       .treatment(ButtonTreatment::ghost)
            )
                                 .gap(4.0F)
                                 .cross_alignment(widget::LayoutAlignment::center)
                                 .build();
            style_group->select(0);
            style_group->select(2);

            auto style_toolbar = ui.surface(std::move(style_row))
                                     .box_style(subtle_card_style())
                                     .padding(NanInsets::all(4.0F))
                                     .build();

            auto content =
                ui.column(
                      section_caption(ui, "单选对齐工具栏（ToggleGroupMode::single，不可清空）"),
                      std::move(align_toolbar),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(
                          ui,
                          "多选格式工具栏（ToggleGroupMode::multiple，方向键漫游）"
                      ),
                      std::move(style_toolbar)
                )
                    .gap(14.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 5. ButtonGroup ─────────────────────────────────────────────────────
        auto build_button_group_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto primary_toolbar =
                ui.make<widget::ButtonGroup>(widget::LayoutAxis::horizontal).build();
            primary_toolbar->add_button(ui.make<widget::Button>("保存更改")
                                            .tone(ButtonTone::primary)
                                            .treatment(ButtonTreatment::filled)
                                            .build());
            primary_toolbar->add_button(
                ui.make<widget::Button>("另存为").treatment(ButtonTreatment::outlined).build()
            );
            primary_toolbar->add_button(
                ui.make<widget::Button>("导出 PDF").treatment(ButtonTreatment::outlined).build()
            );

            auto secondary_toolbar =
                ui.make<widget::ButtonGroup>(widget::LayoutAxis::horizontal).gap(6.0F).build();
            secondary_toolbar->add_button(
                ui.make<widget::Button>("撤销").treatment(ButtonTreatment::tonal).build()
            );
            secondary_toolbar->add_button(
                ui.make<widget::Button>("重做").treatment(ButtonTreatment::tonal).build()
            );
            secondary_toolbar->add_button(
                ui.make<widget::Button>("重置").treatment(ButtonTreatment::ghost).build()
            );
            secondary_toolbar->add_button(ui.make<widget::Button>("删除")
                                              .tone(ButtonTone::danger)
                                              .treatment(ButtonTreatment::tonal)
                                              .build());

            auto left_panel = ui.column(
                                    section_caption(ui, "横向工具栏（LayoutAxis::horizontal）"),
                                    ui.surface(std::move(primary_toolbar))
                                        .box_style(subtle_card_style())
                                        .padding(NanInsets::all(12.0F)),
                                    section_caption(ui, "紧凑编辑操作（自定义间距 gap = 6）"),
                                    ui.surface(std::move(secondary_toolbar))
                                        .box_style(subtle_card_style())
                                        .padding(NanInsets::all(12.0F))
            )
                                  .gap(12.0F)
                                  .width(fill)
                                  .build();

            auto vertical_group =
                ui.make<widget::ButtonGroup>(widget::LayoutAxis::vertical).gap(8.0F).build();
            vertical_group->add_button(ui.make<widget::Button>("新建工作区")
                                           .tone(ButtonTone::primary)
                                           .treatment(ButtonTreatment::filled)
                                           .width(196.0F)
                                           .build());
            vertical_group->add_button(ui.make<widget::Button>("导入配置文件")
                                           .treatment(ButtonTreatment::outlined)
                                           .width(196.0F)
                                           .build());
            vertical_group->add_button(ui.make<widget::Button>("同步远端变更")
                                           .treatment(ButtonTreatment::outlined)
                                           .width(196.0F)
                                           .build());
            vertical_group->add_button(ui.make<widget::Button>("清理本地缓存")
                                           .tone(ButtonTone::danger)
                                           .treatment(ButtonTreatment::tonal)
                                           .width(196.0F)
                                           .build());

            auto right_panel = ui.column(
                                     section_caption(ui, "纵向面板操作（LayoutAxis::vertical）"),
                                     ui.surface(std::move(vertical_group))
                                         .box_style(subtle_card_style())
                                         .padding(NanInsets::all(12.0F))
            )
                                   .gap(12.0F)
                                   .build();

            auto layout = ui.row(ui.expanded(std::move(left_panel)), std::move(right_panel))
                              .gap(24.0F)
                              .width(fill)
                              .build();

            return make_preview_frame(ui, std::move(layout), 22.0F);
        }

        // ─── 6. RadioButton ─────────────────────────────────────────────────────
        auto build_radio_button_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto group = widget::RadioGroup::create();

            auto opt_auto = ui.make<widget::RadioButton>("自动跟随系统", group).build();
            auto opt_light = ui.make<widget::RadioButton>("始终浅色", group).build();
            auto opt_dark = ui.make<widget::RadioButton>("始终深色", group).build();
            auto opt_contrast =
                ui.make<widget::RadioButton>("高对比度（暂不可用）", group).disabled(true).build();
            group->select(opt_light.get());

            auto options = ui.column(
                                 std::move(opt_auto),
                                 std::move(opt_light),
                                 std::move(opt_dark),
                                 std::move(opt_contrast)
            )
                               .gap(12.0F)
                               .width(fill)
                               .build();

            auto card = ui.surface(std::move(options))
                            .box_style(subtle_card_style())
                            .padding(NanInsets::all(18.0F))
                            .width(fill)
                            .build();

            auto content = ui.column(
                                 section_caption(
                                     ui,
                                     "外观主题偏好（RadioGroup 互斥单选，方向键自动跳过禁用项）"
                                 ),
                                 std::move(card)
            )
                               .gap(12.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 7. Slider ──────────────────────────────────────────────────────────
        auto build_slider_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto volume_slider = ui.make<widget::Slider>("输出音量", 68.0F, 0.0F, 100.0F, 1.0F)
                                     .show_value_label(true)
                                     .value_suffix("%")
                                     .width(fill)
                                     .build();

            auto zoom_slider =
                ui.make<widget::Slider>("界面缩放", 1.5F, 0.5F, 2.0F, 0.1F)
                    .show_value_label(true)
                    .value_formatter([](const float v) {
                        char buffer[24] {};
                        std::snprintf(buffer, sizeof(buffer), "%.1f×", static_cast<double>(v));
                        return std::string(buffer);
                    })
                    .width(fill)
                    .build();

            auto disabled_slider = ui.make<widget::Slider>("策略上限", 40.0F, 0.0F, 100.0F, 1.0F)
                                       .show_value_label(true)
                                       .value_suffix("%")
                                       .disabled(true)
                                       .width(fill)
                                       .build();

            auto content =
                ui.column(
                      field_block(
                          ui,
                          "默认连续滑块（0..100，show_value_label + value_suffix = \"%\"）",
                          std::move(volume_slider)
                      ),
                      field_block(
                          ui,
                          "自定义格式化缩放滑块（0.5..2.0，step = 0.1，value_formatter）",
                          std::move(zoom_slider)
                      ),
                      field_block(ui, "禁用态（disabled = true）", std::move(disabled_slider))
                )
                    .gap(16.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 8. TextArea ────────────────────────────────────────────────────────
        auto
        build_text_area_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto editable_area = ui.make<widget::TextArea>(
                                       "本次迭代完成了组件文档示例预览与高分截图管线：\n"
                                       "1. 统一亮/暗双主题离屏渲染与 2x 缩放输出；\n"
                                       "2. 逐项核对输入控件的键盘导航与语义属性；\n"
                                       "3. 补充多行软换行与只读弱化底色对比。",
                                       "请输入发布说明或审阅备注…"
            )
                                     .configure([](widget::TextArea& area) { area.set_rows(6); })
                                     .width(fill)
                                     .build();

            auto readonly_area = ui.make<widget::TextArea>(
                                       "【只读变更摘要】\n"
                                       "版本：0.1.0-alpha.1\n"
                                       "目标平台：Linux (X11 / Wayland)\n"
                                       "渲染后端：SDL3 GPU SDF + 软件回退\n"
                                       "说明：只读态保留聚焦与复制能力，以 muted 底色区分。",
                                       "只读内容"
            )
                                     .read_only(true)
                                     .configure([](widget::TextArea& area) {
                                         area.set_rows(6);
                                         area.editable_text().set_caret(0);
                                     })
                                     .width(fill)
                                     .build();

            auto columns = ui.row(
                                 ui.expanded(field_block(
                                     ui,
                                     "可编辑多行输入（聚焦态，软换行 + Enter 换行）",
                                     editable_area
                                 )),
                                 ui.expanded(field_block(
                                     ui,
                                     "只读多行展示（read_only = true，muted 底色）",
                                     std::move(readonly_area)
                                 ))
            )
                               .gap(20.0F)
                               .width(fill)
                               .build();

            std::weak_ptr<widget::TextArea> weak_area = editable_area;
            after_mount = [weak_area] {
                if (const auto area = weak_area.lock()) {
                    area->request_focus();
                }
            };

            return make_preview_frame(ui, std::move(columns), 22.0F);
        }

        // ─── 9. Select ──────────────────────────────────────────────────────────
        auto build_select_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto placeholder_select = ui.make<widget::Select>(
                                            std::vector<std::string> {
                                                "GPU SDF（Vulkan / SPIR-V）",
                                                "SDL2D 软件渲染",
                                                "自动选择最佳后端",
                                            },
                                            -1
            )
                                          .placeholder("请选择目标渲染后端…")
                                          .width(fill)
                                          .build();

            auto selected_select = ui.make<widget::Select>(
                                         std::vector<std::string> {
                                             "紧凑（Compact）",
                                             "标准（Comfortable）",
                                             "宽松（Spacious）",
                                         },
                                         1
            )
                                       .width(fill)
                                       .build();

            auto opened_select = ui.make<widget::Select>(
                                       std::vector<std::string> {
                                           "跟随系统外观",
                                           "默认浅色（Default Light）",
                                           "默认深色（Default Dark）",
                                           "奶油粘土（Butter）",
                                           "Fluent 桌面",
                                       },
                                       1
            )
                                     .max_list_height(220.0F)
                                     .width(fill)
                                     .build();

            auto left_col =
                ui.column(
                      field_block(
                          ui,
                          "占位态（无选中，显示 placeholder）",
                          std::move(placeholder_select)
                      ),
                      field_block(ui, "已选态（闭合触发器）", std::move(selected_select))
                )
                    .gap(20.0F)
                    .width(fill)
                    .build();

            auto right_col =
                field_block(ui, "展开态（after_mount 打开浮动下拉列表）", opened_select);

            auto columns =
                ui.row(ui.expanded(std::move(left_col)), ui.expanded(std::move(right_col)))
                    .gap(24.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Select> weak_select = opened_select;
            after_mount = [weak_select] {
                if (const auto select = weak_select.lock()) {
                    select->open();
                }
            };

            return make_preview_frame(ui, std::move(columns), 20.0F);
        }

        // ─── 10. Combobox ───────────────────────────────────────────────────────
        auto
        build_combobox_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            const std::vector<widget::MenuItem> toolchain_items {
                {.id = "cpp26", .label = "C++26 · Meson"},
                {.id = "cmake", .label = "CMake · Ninja"},
                {.id = "clang", .label = "Clang · libc++"},
                {.id = "csharp", .label = "C# · .NET 9"},
                {.id = "rust", .label = "Rust · rustup"},
                {.id = "python", .label = "Python · uv"},
                {.id = "go", .label = "Go · Modules"},
            };

            auto selected_combo =
                ui.make<widget::Combobox>(toolchain_items, "", "搜索语言或构建工具…")
                    .width(fill)
                    .build();
            (void)selected_combo->set_selected_id("cpp26");

            auto placeholder_combo =
                ui.make<widget::Combobox>(toolchain_items, "", "输入关键词实时过滤选项…")
                    .width(fill)
                    .build();

            auto opened_combo = ui.make<widget::Combobox>(toolchain_items, "", "搜索语言或工具链…")
                                    .max_list_height(210.0F)
                                    .width(fill)
                                    .build();
            opened_combo->set_text("C");

            auto left_col =
                ui.column(
                      field_block(ui, "已提交选中态（闭合）", std::move(selected_combo)),
                      field_block(ui, "空值占位态（可输入筛选）", std::move(placeholder_combo))
                )
                    .gap(20.0F)
                    .width(fill)
                    .build();

            auto right_col =
                field_block(ui, "输入筛选展开态（查询 \"C\"，实时过滤 4 项）", opened_combo);

            auto columns =
                ui.row(ui.expanded(std::move(left_col)), ui.expanded(std::move(right_col)))
                    .gap(24.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Combobox> weak_combo = opened_combo;
            after_mount = [weak_combo] {
                if (const auto combo = weak_combo.lock()) {
                    combo->open();
                }
            };

            return make_preview_frame(ui, std::move(columns), 20.0F);
        }

    } // namespace

    void register_input_scenes(std::vector<SnapshotScene>& out) {
        out.push_back(
            SnapshotScene {
                .id = "checkbox",
                .title = "Checkbox",
                .category = "输入与选择",
                .width = 760,
                .height = 260,
                .settle_frames = 4,
                .build = build_checkbox_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "switch",
                .title = "Switch",
                .category = "输入与选择",
                .width = 760,
                .height = 280,
                .settle_frames = 8,
                .build = build_switch_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "toggle",
                .title = "Toggle",
                .category = "输入与选择",
                .width = 780,
                .height = 260,
                .settle_frames = 4,
                .build = build_toggle_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "toggle_group",
                .title = "ToggleGroup",
                .category = "输入与选择",
                .width = 760,
                .height = 260,
                .settle_frames = 4,
                .build = build_toggle_group_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "button_group",
                .title = "ButtonGroup",
                .category = "输入与操作",
                .width = 780,
                .height = 300,
                .settle_frames = 4,
                .build = build_button_group_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "radio_button",
                .title = "RadioButton",
                .category = "输入与选择",
                .width = 740,
                .height = 312,
                .settle_frames = 4,
                .build = build_radio_button_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "slider",
                .title = "Slider",
                .category = "输入与选择",
                .width = 760,
                .height = 336,
                .settle_frames = 4,
                .build = build_slider_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "text_area",
                .title = "TextArea",
                .category = "文本输入",
                .width = 780,
                .height = 312,
                .settle_frames = 4,
                .build = build_text_area_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "select",
                .title = "Select",
                .category = "输入与选择",
                .width = 780,
                .height = 350,
                .settle_frames = 8,
                .build = build_select_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "combobox",
                .title = "Combobox",
                .category = "输入与选择",
                .width = 780,
                .height = 340,
                .settle_frames = 8,
                .build = build_combobox_scene,
            }
        );
    }

} // namespace nandina::doc_snapshots
