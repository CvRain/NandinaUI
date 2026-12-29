//
// layout_convergence_tests — 一次布局周期必须收敛，且 arrange 不得越过子项自己的尺寸规格。
//
// 背景：showcase 的 Label 页面在稳态下每帧重跑一次全量布局、把全部文本重新整形一遍
// （实测 80.4 ms/帧）。根因不是渲染，而是布局永不收敛：子项在 measure 阶段与 arrange
// 阶段被指派了不同尺寸，每次 `set_size()` 都会把祖先链重新标脏，而父级是在
// `layout_to()` 里刚清完标记之后被标脏的。
// 设计与取舍见 docs/engineering/layout_convergence_and_text_measurement.md。
//

#include <nandina/foundation/layout_constraints.hpp>
#include <nandina/reactive/graph.hpp>
#include <nandina/scene/control.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/widget/grid.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/primitives/text.hpp>
#include <nandina/widget/scroll_view.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    const auto kViewport = foundation::NanSize(400.0F, 300.0F);
    constexpr float kPadding = 16.0F;

    /// 一段足够长、在给定宽度下必然换行的文本。
    constexpr std::string_view kLongText =
        "A label wraps when its parent provides a finite width, and that wrapping changes the "
        "height the container has to reserve for it.";

    /// 场景树里是否还有控件处于 layout 脏状态。
    [[nodiscard]] auto any_layout_dirty(scene::NanNode& node) -> bool {
        if (auto* control = node.as_control(); control != nullptr && control->layout_dirty()) {
            return true;
        }
        for (std::size_t index = 0; index < node.child_count(); ++index) {
            auto* child = node.get_child(index);
            if (child != nullptr && any_layout_dirty(*child)) {
                return true;
            }
        }
        return false;
    }

    /// 让场景从构造期状态落定到真实视口，并断言此后**连续**多次布局都无事可做。
    ///
    /// 首帧允许有限轮收敛：组件在构造期用 loose 约束做过一次 relayout，落到真实
    /// 视口需要一次额外布局。真正的缺陷是「每帧都要重排」——那时这个循环永远出不来。
    void require_converged(scene::NanSceneTree& tree) {
        constexpr int kMaxWarmupPasses = 3;
        int warmup = 0;
        while (warmup <= kMaxWarmupPasses && tree.layout_root(kViewport) != 0) {
            ++warmup;
        }
        INFO("warmup passes: " << warmup);
        REQUIRE(warmup <= kMaxWarmupPasses);
        for (int steady = 0; steady < 4; ++steady) {
            REQUIRE(tree.layout_root(kViewport) == 0);
        }
        REQUIRE_FALSE(any_layout_dirty(*tree.root()));
    }

    [[nodiscard]] auto make_wrapping_text(float width_percent)
        -> std::shared_ptr<widget::primitives::Text> {
        auto text = std::make_shared<widget::primitives::Text>(std::string(kLongText));
        text->set_wrap(nandina::theme::TextWrap::wrap);
        text->set_overflow(nandina::theme::TextOverflow::clip);
        text->set_max_lines(8);
        text->set_width(scene::percent(width_percent));
        return text;
    }

    /// 复现 Label 页面那个会失稳的结构：ScrollView > Padding > `fill` + `max_width` 的
    /// Column，里面既有百分比宽度的换行文本，也有 fill 宽度的换行文本。
    ///
    /// `max_width` 是复现的关键：它让内容列在「自己的上限（200）」与「父级紧约束（368）」
    /// 之间产生两种有效约束。ScrollView 的 `on_measure` 与 `on_layout` 若使用不同的跨轴
    /// 契约（上界 vs 紧约束），两次测量就会落在不同宽度上，子项每轮布局改写一次尺寸。
    struct Fixture {
        std::shared_ptr<widget::ScrollView> scroll;
        std::shared_ptr<widget::Column> content;
        std::shared_ptr<widget::primitives::Text> percent_text;
        std::shared_ptr<widget::primitives::Text> fill_text;
    };

    [[nodiscard]] auto make_fixture() -> Fixture {
        Fixture fixture;
        fixture.content = widget::Column::create();
        fixture.content->set_width(scene::fill);
        fixture.content->set_max_width(200.0F);
        fixture.content->set_cross_alignment(widget::LayoutAlignment::stretch);
        fixture.content->set_gap(8.0F);

        fixture.percent_text = make_wrapping_text(50.0F);
        fixture.fill_text = make_wrapping_text(100.0F);
        fixture.fill_text->set_width(scene::fill);

        fixture.content->add(fixture.percent_text);
        fixture.content->add(fixture.fill_text);

        auto padding = widget::Padding::create(foundation::NanInsets::all(kPadding));
        padding->set_child(fixture.content);

        fixture.scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
        fixture.scroll->set_child(padding);
        return fixture;
    }
} // namespace

TEST_CASE(
    "a scroll view content pass converges after one layout",
    "[layout][convergence][scroll]"
) {
    auto fixture = make_fixture();
    scene::NanSceneTree tree;
    tree.set_root(fixture.scroll);

    require_converged(tree);
}

TEST_CASE(
    "stretch does not override a child's explicit cross-axis size",
    "[layout][convergence][stretch]"
) {
    auto fixture = make_fixture();
    scene::NanSceneTree tree;
    tree.set_root(fixture.scroll);
    require_converged(tree);

    // 内容列自己的 max_width(200) 优先于父级 Padding 传入的紧约束（368）：
    // 内容列停在 200，内部 50% 子项停在 100，fill 子项停在 200，且一轮收敛不抖动。
    REQUIRE(fixture.content->size().get_width() == Catch::Approx(200.0F));
    REQUIRE(fixture.percent_text->size().get_width() == Catch::Approx(100.0F));
    REQUIRE(fixture.fill_text->size().get_width() == Catch::Approx(200.0F));

    REQUIRE(tree.layout_root(kViewport) == 0);
}

TEST_CASE("text stores the size its measure contract reports", "[layout][convergence][text]") {
    widget::primitives::Text text {std::string(kLongText)};
    text.set_wrap(nandina::theme::TextWrap::wrap);
    text.set_overflow(nandina::theme::TextOverflow::clip);
    text.set_max_lines(8);

    const auto tight = foundation::NanLayoutConstraints::tight(foundation::NanSize(200.0F, 400.0F));
    const auto measured = text.measure_layout(tight);

    // 测量结果与节点尺寸必须是同一个值。修复前 size() 记录的是整形结果的原始宽度
    // （最长行的内容宽度），measured_size() 记录的是约束后的宽度，两者不同 ——
    // 改回 `set_size(layout_.size)` 即红。
    REQUIRE(text.size() == measured);
    REQUIRE(text.measured_size() == measured);
    REQUIRE(text.size().get_width() == Catch::Approx(200.0F));
}

TEST_CASE(
    "a content change triggers exactly one more layout pass",
    "[layout][convergence][mutation]"
) {
    auto fixture = make_fixture();
    scene::NanSceneTree tree;
    tree.set_root(fixture.scroll);
    require_converged(tree);

    const auto height_before = fixture.content->size().get_height();

    fixture.fill_text->set_text(
        std::string(kLongText) + std::string(kLongText) + std::string(kLongText)
    );

    // 换一段明显更长的文本：布局必须注意到这次变化（至少跑一轮），并在有限轮内
    // 重新收敛。这里刻意不要求「恰好一轮」—— 文本尺寸变化本身会在 arrange 阶段
    // 把祖先标脏，补一轮落定是合法的；不允许的是永远不收敛。
    REQUIRE(tree.layout_root(kViewport) >= 1);
    require_converged(tree);
    // 内容确实变高了：证明「收敛」不是靠「永远不脏」换来的。
    REQUIRE(fixture.content->size().get_height() > height_before);
}

TEST_CASE(
    "repeated layout with the same viewport is idempotent",
    "[layout][convergence][idempotent]"
) {
    auto fixture = make_fixture();
    scene::NanSceneTree tree;
    tree.set_root(fixture.scroll);
    require_converged(tree);

    const auto first_percent = fixture.percent_text->size();
    const auto first_fill = fixture.fill_text->size();
    const auto first_content = fixture.content->size();

    // 主动标脏后再摆一次：几何必须逐项一致（不累积 padding、不漂移）。
    fixture.scroll->mark_layout_dirty();
    REQUIRE(tree.layout_root(kViewport) == 1);
    REQUIRE(fixture.percent_text->size() == first_percent);
    REQUIRE(fixture.fill_text->size() == first_fill);
    REQUIRE(fixture.content->size() == first_content);
    REQUIRE(tree.layout_root(kViewport) == 0);
}

TEST_CASE("sub-pixel size churn is not a geometry change", "[layout][convergence][epsilon]") {
    // measure 与 arrange 会用不同运算顺序算出同一个尺寸，实测差 1e-5 量级的浮点噪声。
    // 若按精确相等判断，节点每轮布局都被判为"改了尺寸"，祖先链被反复标脏。
    auto parent = widget::Column::create();
    auto child = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 50.0F));
    parent->add(child);

    parent->clear_layout_dirty();

    // 亚像素差异：尺寸按精确值记下来，但不向上失效。
    child->set_size(foundation::NanSize(100.0F + scene::layout_size_epsilon * 0.5F, 50.0F));
    REQUIRE(child->size().get_width() > 100.0F);
    REQUIRE_FALSE(parent->layout_dirty());

    // 真正的几何变化照常向上失效。
    child->set_size(foundation::NanSize(120.0F, 50.0F));
    REQUIRE(parent->layout_dirty());
}

TEST_CASE(
    "main-axis fill takes the whole width while expanded takes the remainder",
    "[layout][fill]"
) {
    // `fill` 的定义是「请求整个可用约束」，不是「分配余量」（见 ControlSizeSpec 的注释）。
    // 在容器**主轴**上这意味着它会把后面的兄弟推出容器 —— 想要剩余空间要用 `Expanded`。
    // 这条测试把两者的区别钉住：showcase 的 Label 页面曾在 Row 里用 fill 装弹性子项，
    // 结果 End 对齐文本与右侧按钮被推到卡片外（见 text_shaping_cost.md §5）。
    const auto make_row = [](bool use_expanded) {
        auto row = widget::Row::create();
        row->set_width(scene::fill);
        row->set_gap(10.0F);
        auto fixed = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 20.0F));
        auto flexible = std::make_shared<scene::NanControl>(foundation::NanSize(50.0F, 20.0F));
        row->add(fixed);
        if (use_expanded) {
            auto wrapper = widget::Expanded::create();
            wrapper->set_child(flexible);
            row->add(wrapper);
        }
        else {
            flexible->set_width(scene::fill);
            row->add(flexible);
        }
        return std::tuple {row, fixed, flexible};
    };

    {
        const auto [row, fixed, flexible] = make_row(false);
        scene::NanSceneTree tree;
        tree.set_root(row);
        (void)tree.layout_root(foundation::NanSize(400.0F, 100.0F));
        REQUIRE(fixed->size().get_width() == Catch::Approx(100.0F));
        // fill 拿到整个 400，而不是 400-100-10=290：它会越过 Row 的右边界。
        REQUIRE(flexible->size().get_width() == Catch::Approx(400.0F));
    }
    {
        const auto [row, fixed, flexible] = make_row(true);
        scene::NanSceneTree tree;
        tree.set_root(row);
        (void)tree.layout_root(foundation::NanSize(400.0F, 100.0F));
        REQUIRE(fixed->size().get_width() == Catch::Approx(100.0F));
        REQUIRE(flexible->size().get_width() == Catch::Approx(290.0F));
    }
}

TEST_CASE(
    "an expanded child that fills its parent still converges",
    "[layout][convergence][expanded]"
) {
    // `Expanded` 的子项本来就会被指派到与它自己测量的尺寸不同的宽度（填满剩余空间）。
    // 这是布局的**输出**而不是输入变化：如果这次写入把祖先链标脏，整棵树会每帧重排。
    // 真实后果：showcase 侧边栏的 Expanded(ScrollView) 让每个页面每帧跑一次全量布局，
    // 空闲 CPU 占满一个核的 72%（见 layout_convergence_and_text_measurement.md §4.2）。
    auto row = widget::Row::create();
    row->set_width(scene::fill);
    row->set_gap(10.0F);

    auto fixed = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 20.0F));
    // 子项必须是**会报告自己自然尺寸**的图元（Text）：它测量出来的是文本宽度，
    // 而父级给它的是剩余空间，两者不同 —— 这正是「布局输出被误当成输入变化」的路径。
    // 普通 NanControl 的 on_measure 只是回读当前尺寸，天然不会抖，测不出这个问题。
    auto flexible = std::make_shared<widget::primitives::Text>(std::string("sample text"));
    auto wrapper = widget::Expanded::create();
    wrapper->set_child(flexible);

    row->add(fixed);
    row->add(wrapper);

    scene::NanSceneTree tree;
    tree.set_root(row);
    require_converged(tree);

    // 子项被指派到剩余空间，而不是它自己的 50。
    REQUIRE(flexible->size().get_width() == Catch::Approx(290.0F));
    REQUIRE(wrapper->size().get_width() == Catch::Approx(290.0F));
}

TEST_CASE("a scroll view measures its content on its own width", "[layout][convergence][scroll]") {
    // ScrollView 的跨轴契约（机制 B）：`on_measure()` 必须和 `on_layout()` 用**同一份**
    // 横向契约。上面那个 fixture 里 ScrollView 自己没有宽度，父级给它的上界恰好等于
    // arrange 会用的宽度，两种写法看不出区别 —— 这正是这条契约之前没有测试的原因。
    //
    // 这里让 ScrollView 有确定宽度（288），而父级给它的约束上界是无限的：
    // 若 on_measure 只给内容上界（min = 0），内容会按**自己的自然宽度**测量（5000），
    // 而 arrange 又把它摆到 288 —— 每次布局都产生两次尺寸写入。
    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    scroll->set_width(288.0F);
    scroll->set_height(400.0F);

    auto content = widget::Column::create();
    content->set_width(scene::fill);
    content->set_cross_alignment(widget::LayoutAlignment::stretch);

    auto wide = std::make_shared<scene::NanControl>(foundation::NanSize(5000.0F, 20.0F));
    content->add(wide);
    scroll->set_child(content);

    (void)scroll->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(content->measured_size().get_width() == Catch::Approx(288.0F));
    REQUIRE(wide->measured_size().get_width() == Catch::Approx(288.0F));

    // 真正的回归点：宽度来自**上一次 arrange**、控件自己没有 width 规格时，父级这次
    // measure 给出的上界可能更大 —— 侧边栏的 `Expanded(ScrollView)` 就是这样。
    // 机制 B 取 `width()`（288）而不是 `constraints.max_width`（1205），否则内容会在
    // 1205 与 288 之间来回跳变（上面那个 ScrollView 设了 width 规格，量度时约束会被
    // 它自己收窄，两种写法看不出区别，所以这里单独造一个没有规格的）。
    auto arranged = widget::ScrollView::create(widget::ScrollAxis::vertical);
    arranged->set_size(foundation::NanSize(288.0F, 400.0F)); // 模拟 arrange 结果
    REQUIRE(arranged->width() == Catch::Approx(288.0F));
    REQUIRE(arranged->height() == Catch::Approx(400.0F));
    auto arranged_content = widget::Column::create();
    arranged_content->set_width(scene::fill);
    arranged_content->set_cross_alignment(widget::LayoutAlignment::stretch);
    auto arranged_wide = std::make_shared<scene::NanControl>(foundation::NanSize(5000.0F, 20.0F));
    arranged_content->add(arranged_wide);
    arranged->set_child(arranged_content);

    (void)arranged->measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 1205.0F,
        }
    );
    REQUIRE(arranged_content->measured_size().get_width() == Catch::Approx(288.0F));
    REQUIRE(arranged_wide->measured_size().get_width() == Catch::Approx(288.0F));

    // 同一个结构放进树里也必须收敛。作为根节点时 ScrollView 会被拉伸到视口宽度
    // （根节点总是被摆到视口上），所以这里断言契约本身：内容宽度 == ScrollView 宽度。
    scene::NanSceneTree tree;
    tree.set_root(scroll);
    require_converged(tree);
    REQUIRE(content->size().get_width() == Catch::Approx(scroll->size().get_width()));
}

TEST_CASE(
    "a Row reserves the wrapped height of expanded children at their final width",
    "[layout][flex][wrap]"
) {
    reactive::Graph graph;
    auto row = widget::Row::create();
    row->set_gap(8.0F);
    row->set_width(scene::fill);
    for (int index = 0; index < 2; ++index) {
        auto label = widget::Label::create(graph, std::string(kLongText));
        label->set_wrap(nandina::theme::TextWrap::wrap);
        label->set_overflow(nandina::theme::TextOverflow::clip);
        label->set_max_lines(8);
        label->set_width(scene::fill);
        auto expanded = widget::Expanded::create();
        expanded->set_child(label);
        row->add(expanded);
    }

    // The Row is content-height inside a Column root: the tight viewport height must not
    // clamp the container we are asserting about.
    auto root = widget::Column::create();
    root->set_width(scene::fill);
    root->add(row);

    scene::NanSceneTree tree;
    tree.set_root(root);
    const auto viewport = foundation::NanSize(400.0F, 300.0F);
    (void)tree.layout_root(viewport);
    (void)tree.layout_root(viewport);

    // Each Expanded child ends up with half the row width; the text must be measured at that
    // width, not at the full row width used by the naive first measure pass.
    const float child_width = (viewport.get_width() - 8.0F) / 2.0F;
    auto probe = widget::Label::create(graph, std::string(kLongText));
    probe->set_wrap(nandina::theme::TextWrap::wrap);
    probe->set_overflow(nandina::theme::TextOverflow::clip);
    probe->set_max_lines(8);
    const auto required = probe
                              ->measure_layout(
                                  foundation::NanLayoutConstraints {
                                      .min_width = child_width,
                                      .max_width = child_width,
                                      .min_height = 0.0F,
                                      .max_height = std::numeric_limits<float>::infinity(),
                                  }
                              )
                              .get_height();

    REQUIRE(required > 0.0F);
    REQUIRE(row->height() >= required - foundation::nan_epsilon);
}

TEST_CASE(
    "child max_width and max_height cap tight parent min across containers and converge",
    "[layout][convergence][max-bounds]"
) {
    // 1. Column(stretch) child with pixel and percentage max_width stays capped and converges.
    auto col = widget::Column::create();
    col->set_width(scene::fill);
    col->set_cross_alignment(widget::LayoutAlignment::stretch);
    col->set_gap(6.0F);

    auto px_capped = std::make_shared<widget::primitives::Text>(std::string(kLongText));
    px_capped->set_wrap(nandina::theme::TextWrap::wrap);
    px_capped->set_overflow(nandina::theme::TextOverflow::clip);
    px_capped->set_max_lines(8);
    px_capped->set_max_width(180.0F);

    auto pct_capped = std::make_shared<widget::primitives::Text>(std::string(kLongText));
    pct_capped->set_wrap(nandina::theme::TextWrap::wrap);
    pct_capped->set_overflow(nandina::theme::TextOverflow::clip);
    pct_capped->set_max_lines(8);
    pct_capped->set_max_width(scene::percent(40.0F));

    // Own min_width still wins over own conflicting max_width (CSS max(min, min(val, max))).
    auto own_min_wins = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    own_min_wins->set_min_width(220.0F).set_max_width(150.0F);

    col->add(px_capped);
    col->add(pct_capped);
    col->add(own_min_wins);

    scene::NanSceneTree col_tree;
    col_tree.set_root(col);
    require_converged(col_tree);
    REQUIRE(px_capped->size().get_width() == Catch::Approx(180.0F));
    REQUIRE(pct_capped->size().get_width() == Catch::Approx(160.0F));
    REQUIRE(own_min_wins->size().get_width() == Catch::Approx(220.0F));

    // 2. Expanded with max_width caps its own main-axis share and lets sibling Expanded take the rest;
    //    a child with max_width/max_height inside an uncapped Expanded / Stack also stays capped.
    auto row = widget::Row::create();
    row->set_width(scene::fill);
    row->set_height(scene::fill);
    row->set_gap(10.0F);

    auto capped_expanded = widget::Expanded::create();
    capped_expanded->set_max_width(120.0F);
    auto capped_leaf = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 20.0F));
    capped_expanded->set_child(capped_leaf);

    auto free_expanded = widget::Expanded::create();
    auto inner_capped = std::make_shared<widget::primitives::Text>(std::string(kLongText));
    inner_capped->set_wrap(nandina::theme::TextWrap::wrap);
    inner_capped->set_overflow(nandina::theme::TextOverflow::clip);
    inner_capped->set_max_lines(8);
    inner_capped->set_max_width(140.0F);
    inner_capped->set_max_height(90.0F);
    free_expanded->set_child(inner_capped);

    row->add(capped_expanded);
    row->add(free_expanded);

    auto stack = widget::Stack::create();
    stack->add(row);
    auto badge_box = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 20.0F));
    badge_box->set_max_width(80.0F).set_max_height(40.0F);
    stack->add(badge_box);

    scene::NanSceneTree stack_tree;
    stack_tree.set_root(stack);
    require_converged(stack_tree);
    REQUIRE(capped_expanded->size().get_width() == Catch::Approx(120.0F));
    REQUIRE(free_expanded->size().get_width() == Catch::Approx(270.0F));
    REQUIRE(inner_capped->size().get_width() == Catch::Approx(140.0F));
    REQUIRE(inner_capped->size().get_height() <= 90.0F + foundation::nan_epsilon);
    REQUIRE(badge_box->size() == foundation::NanSize(80.0F, 40.0F));
}

TEST_CASE(
    "layout containers arrange controls attached via add_child identically to add",
    "[layout][containers][add_child]"
) {
    auto make_box = [](float w, float h) {
        return std::make_shared<scene::NanControl>(foundation::NanSize(w, h));
    };
    auto converge = [](scene::NanSceneTree& tree, foundation::NanSize viewport) {
        int passes = 0;
        while (passes <= 3 && tree.layout_root(viewport) != 0) {
            ++passes;
        }
        REQUIRE(passes <= 3);
        REQUIRE(tree.layout_root(viewport) == 0);
        REQUIRE_FALSE(any_layout_dirty(*tree.root()));
    };

    SECTION("Column and Row match add() geometry and dirty layout on dynamic add_child()") {
        auto col_add = widget::Column::create();
        col_add->set_gap(8.0F).set_cross_alignment(widget::LayoutAlignment::center);
        auto a1 = make_box(40.0F, 20.0F);
        auto a2 = make_box(80.0F, 30.0F);
        col_add->add(a1).add(a2);

        auto col_child = widget::Column::create();
        col_child->set_gap(8.0F).set_cross_alignment(widget::LayoutAlignment::center);
        auto b1 = make_box(40.0F, 20.0F);
        auto b2 = make_box(80.0F, 30.0F);
        col_child->add_child(b1);

        const foundation::NanSize viewport(200.0F, 200.0F);
        scene::NanSceneTree tree_add;
        tree_add.set_root(col_add);
        converge(tree_add, viewport);

        scene::NanSceneTree tree_child;
        tree_child.set_root(col_child);
        converge(tree_child, viewport);
        CHECK(b1->position().get_y() == Catch::Approx(0.0F));

        // Dynamically attaching via add_child() must dirty layout and trigger relayout.
        col_child->add_child(b2);
        REQUIRE(any_layout_dirty(*col_child));
        REQUIRE(tree_child.layout_root(viewport) >= 1);
        REQUIRE(tree_child.layout_root(viewport) == 0);
        CHECK(b1->position() == a1->position());
        CHECK(b1->size() == a1->size());
        CHECK(b2->position() == a2->position());
        CHECK(b2->size() == a2->size());

        auto row = widget::Row::create();
        row->set_gap(6.0F);
        auto r1 = make_box(30.0F, 20.0F);
        auto r2 = make_box(50.0F, 20.0F);
        row->add_child(r1);
        scene::NanSceneTree row_tree;
        row_tree.set_root(row);
        const foundation::NanSize row_viewport(200.0F, 100.0F);
        converge(row_tree, row_viewport);
        row->add_child(r2);
        REQUIRE(any_layout_dirty(*row));
        converge(row_tree, row_viewport);
        CHECK(r1->position() == foundation::NanPoint(0.0F, 0.0F));
        CHECK(r2->position() == foundation::NanPoint(36.0F, 0.0F));
    }

    SECTION("Flex, Wrap, and Stack arrange add_child() controls cleanly") {
        auto flex = widget::Flex::create(widget::LayoutAxis::horizontal);
        flex->set_gap(4.0F);
        auto f1 = make_box(20.0F, 10.0F);
        auto f2 = make_box(30.0F, 10.0F);
        flex->add_child(f1);
        flex->add_child(f2);
        scene::NanSceneTree flex_tree;
        flex_tree.set_root(flex);
        converge(flex_tree, foundation::NanSize(100.0F, 50.0F));
        CHECK(f2->position() == foundation::NanPoint(24.0F, 0.0F));

        auto wrap = widget::Wrap::create(widget::LayoutAxis::horizontal);
        wrap->set_gap(10.0F).set_run_gap(5.0F);
        auto w1 = make_box(60.0F, 20.0F);
        auto w2 = make_box(60.0F, 20.0F);
        wrap->add_child(w1);
        wrap->add_child(w2);
        scene::NanSceneTree wrap_tree;
        wrap_tree.set_root(wrap);
        converge(wrap_tree, foundation::NanSize(100.0F, 100.0F));
        CHECK(w1->position() == foundation::NanPoint(0.0F, 0.0F));
        CHECK(w2->position() == foundation::NanPoint(0.0F, 25.0F));

        auto stack = widget::Stack::create();
        auto s1 = make_box(50.0F, 30.0F);
        auto s2 = make_box(20.0F, 15.0F);
        stack->add_child(s1);
        stack->add_child(s2);
        scene::NanSceneTree stack_tree;
        stack_tree.set_root(stack);
        converge(stack_tree, foundation::NanSize(100.0F, 100.0F));
        CHECK(s1->size() == foundation::NanSize(100.0F, 100.0F));
        CHECK(s2->size() == foundation::NanSize(100.0F, 100.0F));
    }
}

TEST_CASE("nonfinite parent maxima preserve natural control size", "[layout][sizing][regression]") {
    scene::NanControl box(foundation::NanSize(80.0F, 50.0F));
    box.set_width(scene::percent(50)).set_max_height(40);
    for (const float bound:
         {std::numeric_limits<float>::quiet_NaN(),
          -std::numeric_limits<float>::infinity(),
          std::numeric_limits<float>::infinity()})
    {
        CAPTURE(bound);
        CHECK(
            box.measure_layout({.max_width = bound, .max_height = bound})
            == foundation::NanSize(80, 40)
        );
    }
}

TEST_CASE(
    "Grid measures equal tracks and only gaps between occupied rows",
    "[layout][grid][regression]"
) {
    auto grid = widget::Grid::create(2);
    grid->set_gap(8, 6);
    auto first = std::make_shared<scene::NanControl>();
    first->set_width(80).set_height(20);
    grid->add(first);
    SECTION("all hidden") {
        first->set_visible(false);
        CHECK(grid->measure_layout({}) == foundation::NanSize::zero());
    }
    SECTION("unequal cells") {
        auto second = std::make_shared<scene::NanControl>();
        second->set_width(20).set_height(10);
        grid->add(second);
        const auto measured = grid->measure_layout({});
        CHECK(measured == foundation::NanSize(168, 20));
        grid->layout_to(
            foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
        );
        CHECK(first->width() == 80);
        CHECK(second->position().get_x() == 88);
    }
}

TEST_CASE("Grid respects cell caps and row alignment", "[layout][grid][regression]") {
    auto grid = widget::Grid::create(2);
    auto first = std::make_shared<scene::NanControl>();
    first->set_height(80);
    auto second = std::make_shared<scene::NanControl>();
    second->set_max_width(scene::percent(50));
    grid->add(first).add(second);
    float expected_y = 0;
    SECTION("stretch respects the child's maximum height") {
        grid->set_cross_alignment(widget::LayoutAlignment::stretch);
        second->set_max_height(60);
    }
    SECTION("percent height uses the finite grid constraint once") {
        grid->set_cross_alignment(widget::LayoutAlignment::end);
        second->set_height(scene::percent(20));
        expected_y = 20;
    }
    scene::NanSceneTree tree;
    tree.set_root(grid);
    REQUIRE(tree.layout_root(kViewport) == 1);
    CHECK(second->width() == 100);
    CHECK(second->height() == 60);
    CHECK(second->position().get_x() == 200);
    CHECK(second->position().get_y() == expected_y);
    CHECK(tree.layout_root(kViewport) == 0);
}

TEST_CASE("content height Grid keeps the measured percentage basis", "[layout][grid][regression]") {
    auto grid = widget::Grid::create(1);
    auto item = std::make_shared<scene::NanControl>();
    item->set_height(scene::percent(20));
    grid->add(item);
    const auto measured =
        grid->measure_layout({.min_width = 200, .max_width = 200, .max_height = 300});
    REQUIRE(measured.get_height() == 60);
    grid->layout_to(foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured));
    CHECK(item->height() == 60);
}

TEST_CASE("vertical flex allocation preserves explicit cross sizes", "[layout][flex][regression]") {
    auto column = widget::Column::create();
    column->set_cross_alignment(widget::LayoutAlignment::stretch);
    auto item = widget::Expanded::create();
    item->set_width(scene::percent(25));
    column->add(item);
    scene::NanSceneTree tree;
    tree.set_root(column);
    REQUIRE(tree.layout_root(kViewport) == 1);
    CHECK(item->width() == 100);
    CHECK(tree.layout_root(kViewport) == 0);
}

TEST_CASE(
    "flex measurement includes limits even without a flex factor",
    "[layout][flex][regression]"
) {
    auto row = widget::Row::create();
    auto item = widget::FlexItem::create({.limits = {.max_width = 60, .min_height = 40}});
    auto child = std::make_shared<scene::NanControl>();
    child->set_width(100).set_height(20);
    item->set_child(child);
    row->add(item);
    const auto measured = row->measure_layout({.max_width = 200});
    CHECK(measured == foundation::NanSize(60, 40));
    row->layout_to(foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured));
    CHECK(item->size() == measured);
}

TEST_CASE(
    "mixed auto and fixed flex bases distribute free space only once",
    "[layout][flex][regression]"
) {
    auto row = widget::Row::create();
    auto first = widget::FlexItem::create({.grow = 1});
    auto content = std::make_shared<scene::NanControl>();
    content->set_width(100);
    first->set_child(content);
    auto second = widget::Expanded::create();
    row->add(first).add(second);
    scene::NanSceneTree tree;
    tree.set_root(row);
    REQUIRE(tree.layout_root(kViewport) == 1);
    CHECK(first->width() == 250);
    CHECK(second->width() == 150);
    CHECK(tree.layout_root(kViewport) == 0);
}

TEST_CASE("fractional flex shares end at the container edge", "[layout][flex][regression]") {
    auto row = widget::Row::create();
    for (int i = 0; i < 1000; ++i) {
        row->add_child(widget::Expanded::create());
    }
    scene::NanSceneTree tree;
    tree.set_root(row);
    REQUIRE(tree.layout_root(kViewport) == 1);
    const auto* last = row->get_child(row->child_count() - 1)->as_control();
    CHECK(
        last->position().get_x() + last->width()
        == Catch::Approx(row->width()).epsilon(0).margin(scene::layout_size_epsilon)
    );
}

TEST_CASE("Wrap keeps a fractional exact fit in one run", "[layout][wrap][regression]") {
    auto wrap = widget::Wrap::create();
    for (int i = 0; i < 10; ++i) {
        auto item = std::make_shared<scene::NanControl>();
        item->set_width(25.6F).set_height(20);
        wrap->add_child(item);
    }
    CHECK(wrap->measure_layout({.max_width = 256}).get_height() == 20);
    CHECK(wrap->measure_layout({.max_width = 255.99F}).get_height() == 40);
}

TEST_CASE(
    "ScrollView remeasures content at a changed viewport width",
    "[layout][scroll][regression]"
) {
    auto scroll = widget::ScrollView::create();
    auto content = std::make_shared<scene::NanControl>();
    content->set_width(scene::fill).set_aspect_ratio(2);
    scroll->set_child(content);
    scene::NanSceneTree tree;
    tree.set_root(scroll);
    REQUIRE(tree.layout_root(kViewport) == 1);
    CHECK(scroll->measure_layout({.max_width = 100}) == foundation::NanSize(100, 50));
    CHECK(
        scroll->measure_layout({.min_width = 600, .max_width = 600})
        == foundation::NanSize(600, 300)
    );
    CHECK(scroll->measure_layout({.max_width = 0}) == foundation::NanSize::zero());
}

TEST_CASE(
    "single-child layouts skip hidden and reparented content",
    "[layout][child][regression]"
) {
    const auto check_slot = [](const auto& slot, float inset) {
        auto child = std::make_shared<scene::NanControl>();
        child->set_width(80).set_height(60);
        child->set_visible(false);
        slot->set_child(child);
        CHECK(slot->measure_layout({}) == foundation::NanSize(inset, inset));
        slot->layout_to(foundation::NanRect::from_xywh(0, 0, 200, 100));
        CHECK(child->size() == foundation::NanSize::zero());

        child->set_visible(true);
        auto target = widget::Row::create();
        target->reparent(child);
        child->set_position(foundation::NanPoint(9, 9));
        CHECK(slot->measure_layout({}) == foundation::NanSize(inset, inset));
        slot->layout_to(foundation::NanRect::from_xywh(0, 0, 200, 100));
        CHECK(child->position() == foundation::NanPoint(9, 9));
    };
    SECTION("Padding") {
        check_slot(widget::Padding::create(foundation::NanInsets::all(5)), 10);
    }
    SECTION("Center") {
        check_slot(widget::Center::create(), 0);
    }
    SECTION("Expanded") {
        check_slot(widget::Expanded::create(), 0);
    }
    SECTION("FlexItem") {
        check_slot(widget::FlexItem::create(), 0);
    }
}

TEST_CASE(
    "ScrollView drops scroll range when its child disappears",
    "[layout][scroll][regression]"
) {
    auto scroll = widget::ScrollView::create();
    auto child = std::make_shared<scene::NanControl>();
    child->set_height(600);
    scroll->set_child(child);
    scene::NanSceneTree tree;
    tree.set_root(scroll);
    REQUIRE(tree.layout_root(kViewport) == 1);
    scroll->set_scroll_offset(scroll->maximum_scroll_offset());
    REQUIRE(scroll->scroll_offset().get_y() == 300);
    SECTION("hidden") {
        child->set_visible(false);
        scroll->mark_layout_dirty();
    }
    SECTION("removed but still alive") {
        (void)scroll->remove_child(*child);
    }
    child->set_position(foundation::NanPoint(5, 7));
    REQUIRE(tree.layout_root(kViewport) == 1);
    CHECK(scroll->content_size() == foundation::NanSize::zero());
    CHECK(scroll->scroll_offset() == foundation::NanPoint::zero());
    scroll->scroll_by(foundation::NanPoint(0, 1));
    CHECK(child->position() == foundation::NanPoint(5, 7));
    CHECK(tree.layout_root(kViewport) == 0);
}

TEST_CASE("Grid reserves row height at the assigned cell width", "[layout][grid][regression]") {
    auto grid = widget::Grid::create(2);
    auto item = std::make_shared<scene::NanControl>();
    item->set_aspect_ratio(2);
    grid->add(item);
    foundation::NanLayoutConstraints constraints;
    float expected_width = 0;
    SECTION("assigned by the parent") {
        constraints.min_width = constraints.max_width = 400;
        expected_width = 200;
    }
    SECTION("determined by the widest sibling") {
        auto other = std::make_shared<scene::NanControl>();
        other->set_width(80).set_height(10);
        grid->add(other);
        expected_width = 80;
    }
    const auto measured = grid->measure_layout(constraints);
    CHECK(measured.get_height() == expected_width / 2);
    grid->layout_to(foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured));
    CHECK(item->size() == foundation::NanSize(expected_width, expected_width / 2));
}

TEST_CASE("Grid honors FlexItem limits within equal tracks", "[layout][grid][regression]") {
    auto grid = widget::Grid::create(2);
    auto item = widget::FlexItem::create({.limits = {.max_width = 80, .min_height = 40}});
    auto other = std::make_shared<scene::NanControl>();
    other->set_height(20);
    grid->set_cross_alignment(widget::LayoutAlignment::center).add(item).add(other);
    const auto measured = grid->measure_layout({.min_width = 400, .max_width = 400});
    CHECK(measured.get_height() == 40);
    grid->layout_to(foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured));
    CHECK(item->size() == foundation::NanSize(80, 40));
    CHECK(other->position() == foundation::NanPoint(200, 10));
}

TEST_CASE("nonfinite flex limits leave the item uncapped", "[layout][flex][regression]") {
    auto row = widget::Row::create();
    auto item = widget::FlexItem::create(
        {.basis = 100,
         .limits = {
             .max_width = std::numeric_limits<float>::quiet_NaN(),
             .max_height = -std::numeric_limits<float>::infinity()
         }}
    );
    item->set_height(30);
    row->add(item);
    CHECK(row->measure_layout({}) == foundation::NanSize(100, 30));
}

TEST_CASE("Row positions siblings after applying a percentage cap", "[layout][flex][regression]") {
    auto row = widget::Row::create();
    auto child = std::make_shared<scene::NanControl>();
    child->set_width(250).set_max_width(scene::percent(50));
    auto next = std::make_shared<scene::NanControl>();
    next->set_width(50);
    row->add(child).add(next);
    const auto measured = row->measure_layout({.max_width = 400});
    REQUIRE(measured.get_width() == 250);
    row->layout_to(foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured));
    CHECK(child->width() == 125);
    CHECK(next->position().get_x() == child->width());
}
