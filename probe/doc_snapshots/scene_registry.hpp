//
// probe/doc_snapshots/scene_registry — 组件文档预览场景注册表。
//
// 每个场景直接对应 docs/components/<id>.md 中的典型示例代码，既可在交互式
// 窗口里逐个切换演示，也可通过 `--capture-all` 批量离屏渲染为文档配图。
//

#ifndef NANDINA_DOC_SNAPSHOTS_SCENE_REGISTRY_HPP
#define NANDINA_DOC_SNAPSHOTS_SCENE_REGISTRY_HPP

#include <nandina/scene/control.hpp>
#include <nandina/widget/build_context.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nandina::doc_snapshots
{
    struct SnapshotScene {
        std::string id;
        std::string title;
        std::string category;
        int width = 760;
        int height = 280;
        /// 捕获前运行的帧数，用于确保布局、过渡与浮层完成收敛。
        int settle_frames = 4;
        /// 构建预览场景根节点；可选写出 `after_mount`，在场景挂树并完成首帧布局后
        /// 执行（例如打开 Dialog、聚焦 TextField、或程序化选中 DataTable 行）。
        std::function<std::shared_ptr<
            scene::NanControl>(const widget::BuildContext& ui, std::function<void()>& after_mount)>
            build;
    };

    void register_pilot_scenes(std::vector<SnapshotScene>& out);
    void register_display_scenes(std::vector<SnapshotScene>& out);
    void register_input_scenes(std::vector<SnapshotScene>& out);
    void register_navigation_scenes(std::vector<SnapshotScene>& out);
    void register_overlay_scenes(std::vector<SnapshotScene>& out);
    void register_container_scenes(std::vector<SnapshotScene>& out);

    [[nodiscard]] auto all_scenes() -> const std::vector<SnapshotScene>&;
    [[nodiscard]] auto find_scene(std::string_view id) -> const SnapshotScene*;

} // namespace nandina::doc_snapshots

#endif // NANDINA_DOC_SNAPSHOTS_SCENE_REGISTRY_HPP
