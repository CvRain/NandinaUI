# 「真实页面走 SDL 设备」探测的构建。
#
# 与 CMake 那份（../CMakeLists.txt）的区别：这里**链接 libnandina**、并复用 showcase_lib
# （统一页面注册表与全部页面源码），所以它测的是真实页面（真实主题、HarfBuzz 整形、
# GlyphAtlasTexture 图集）在 SDL3 设备上的表现，而不是手写图元。CMake 那份刻意只依赖头文件
# + 三个 foundation TU，用来回答「设备契约能不能独立实现」；两份并存的理由见 README。

# 这个探测现在直接使用**库里**的 SDL 设备（render/backends/sdl_device.*），所以它要求
# `-Dsdl_backend=enabled`：探测不该自己再实现一份生产后端。
if not sdl3_dep.found()
    error('nandina_sdl_page_probe requires -Dsdl_backend=enabled (SDL3 >= 3.4.0)')
endif

sdl_page_probe = executable(
    'nandina_sdl_page_probe',
    files('page_probe.cpp'),
    include_directories : include_directories('../../..'),
    dependencies : [nandina_dep, sdl3_dep, showcase_dep],
    install : false,
)
