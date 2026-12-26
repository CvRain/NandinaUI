//
// probe/doc_snapshots/scene_registry — 汇总全部 47 个组件与布局文档预览场景。
//

#include "scene_registry.hpp"

namespace nandina::doc_snapshots
{
    auto all_scenes() -> const std::vector<SnapshotScene>& {
        static const std::vector<SnapshotScene> scenes = [] {
            std::vector<SnapshotScene> list;
            list.reserve(48);
            register_pilot_scenes(list);
            register_display_scenes(list);
            register_input_scenes(list);
            register_navigation_scenes(list);
            register_overlay_scenes(list);
            register_container_scenes(list);
            return list;
        }();
        return scenes;
    }

    auto find_scene(const std::string_view id) -> const SnapshotScene* {
        for (const auto& scene: all_scenes()) {
            if (scene.id == id) {
                return &scene;
            }
        }
        return nullptr;
    }
} // namespace nandina::doc_snapshots
