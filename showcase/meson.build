legacy_page_files = [
    'pages/home_page.hpp',
    'pages/home_page.cpp',
    'pages/anchors_page.hpp',
    'pages/anchors_page.cpp',
    'pages/label_page.hpp',
    'pages/label_page.cpp',
    'pages/typography_page.hpp',
    'pages/typography_page.cpp',
    'pages/image_page.hpp',
    'pages/image_page.cpp',
    'pages/input_focus_page.hpp',
    'pages/input_focus_page.cpp',
    'pages/table_page.hpp',
    'pages/table_page.cpp',
    'pages/collapsible_page.hpp',
    'pages/collapsible_page.cpp',
    'pages/surface_page.hpp',
    'pages/surface_page.cpp',
]

v2_page_files = [
    'pages/v2/lab_pages.hpp',
    'pages/v2/overview_page.cpp',
    'pages/v2/foundations_page.cpp',
    'pages/v2/actions_page.cpp',
    'pages/v2/inputs_page.cpp',
    'pages/v2/display_page.cpp',
    'pages/v2/feedback_page.cpp',
    'pages/v2/data_views_page.cpp',
    'pages/v2/navigation_page.cpp',
    'pages/v2/overlays_page.cpp',
    'pages/v2/dialogs_page.cpp',
    'pages/v2/layout_page.cpp',
    'pages/v2/interaction_page.cpp',
    'pages/v2/theme_motion_page.cpp',
]

components = [
    'components/sidebar.hpp',
    'components/sidebar.cpp',
    'components/lab_shell.hpp',
    'components/lab_shell.cpp',
    'components/page_chrome.hpp',
    'components/lab_chrome.hpp',
    'components/component_info_table.hpp',
    'components/component_info_table.cpp',
]

showcase_lib_sources = files(
    'component_catalog.hpp',
    'page_registry.hpp',
    'page_registry.cpp',
) + files(legacy_page_files) + files(v2_page_files) + files(components)

showcase_assets_dir = (meson.project_source_root() / 'showcase' / 'assets').replace('\\', '/')

# 共享静态库：showcase 可执行程序、nandina_sdl_page_probe 与 tests/*_showcase_tests
# 全部统一链接此库，避免多处复制粘贴页面源文件列表，且不依赖 SDL3 或 nanres 工具链。
showcase_lib = static_library(
    'nandina_showcase_lib',
    showcase_lib_sources,
    cpp_args : ['-DNANDINA_SHOWCASE_ASSETS_DIR="' + showcase_assets_dir + '"'],
    dependencies : nandina_dep,
    install : false,
)

showcase_dep = declare_dependency(
    link_with : showcase_lib,
    dependencies : nandina_dep,
    include_directories : include_directories('..'),
    compile_args : ['-DNANDINA_SHOWCASE_ASSETS_DIR="' + showcase_assets_dir + '"'],
)

if get_option('showcase')
    if not sdl3_dep.found()
        error('showcase requires SDL3; use -Dshowcase=false for a build without a window backend')
    endif
    showcase_resource_depends = []
    if not is_variable('nandina_resource_toolchain')
        error(
            'showcase requires the resource toolchain: configure with -Dshowcase=false or provide '
            + '-Dexternal_nanres=/path/to/nanres'
        )
    endif
    if resource_tools
        showcase_resource_depends += [nanres]
    endif

    showcase_resources = custom_target(
        'nandina-showcase-resources',
        input: files('resources/resources.toml'),
        output: 'resources',
        command: [nanres_build_helper, 'build', toolchain_nanres, '@INPUT@', '@OUTPUT@'],
        depends: showcase_resource_depends,
        build_by_default: true,
        build_always_stale: true,
    )

    playground_exe = executable(
        'nandina_showcase',
        files('application.cpp', 'main_window.hpp', 'main_window.cpp'),
        dependencies : [nandina_dep, showcase_dep],
        # 资源目录是运行期输入：自定义目标先构建，目录内容变化时重链接（pack 无变化时不动）。
        link_depends : showcase_resources,
        install : false,
    )
endif
