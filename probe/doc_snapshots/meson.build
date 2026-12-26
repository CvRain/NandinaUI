# 组件文档交互演示与批量离屏截图工具。
# 默认关闭，通过 `-Ddoc_snapshots=true` 开启；要求 `-Dsdl_backend=enabled`。

if not sdl3_dep.found()
    error('nandina_doc_snapshots requires -Dsdl_backend=enabled (SDL3 >= 3.4.0)')
endif

doc_snapshots_assets_dir = meson.project_source_root() / 'showcase/assets'

doc_snapshots_exe = executable(
    'nandina_doc_snapshots',
    files(
        'main.cpp',
        'scene_registry.cpp',
        'pilot_scenes.cpp',
        'scenes_display.cpp',
        'scenes_inputs.cpp',
        'scenes_navigation.cpp',
        'scenes_overlays.cpp',
        'scenes_containers.cpp',
    ),
    include_directories : include_directories('../..'),
    cpp_args : [
        '-DNANDINA_DOC_SNAPSHOTS_ASSETS_DIR="' + doc_snapshots_assets_dir + '"',
    ],
    dependencies : [nandina_dep, sdl3_dep],
    install : false,
)
