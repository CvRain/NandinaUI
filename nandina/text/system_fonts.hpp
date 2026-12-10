//
// text/system_fonts - cross-platform system font discovery + CJK fallback.
//
// 发现系统字体目录中的 CJK 字体（思源黑体 / Noto Sans CJK / Sarasa / 苹方 /
// 微软雅黑 / 文泉驿等），按已知文件名优先级挑选，挂载为资源并注册成默认
// 回退字体。这样内置的拉丁默认字体遇到 CJK 码位时自动落到系统 CJK 字体，
// 避免「豆腐块」。找不到时静默降级（返回 false）。
//

#ifndef NANDINA_EXPERIMENT_TEXT_SYSTEM_FONTS_HPP
#define NANDINA_EXPERIMENT_TEXT_SYSTEM_FONTS_HPP

#include "font_family.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nandina::text
{
    /// 按平台返回系统字体目录（供发现扫描）。
    [[nodiscard]] auto system_font_directories() -> std::vector<std::filesystem::path>;

    /// 在给定目录中按已知 CJK 字体文件名优先级查找，返回首个匹配的字体文件。
    [[nodiscard]] auto find_cjk_font_in(const std::vector<std::filesystem::path>& directories)
        -> std::optional<std::filesystem::path>;

    /// 在给定目录中按文件名子串（大小写不敏感）查找首个字体文件。
    [[nodiscard]] auto find_system_font_in(
        const std::vector<std::filesystem::path>& directories,
        std::string_view file_hint
    ) -> std::optional<std::filesystem::path>;

    /// 便捷入口：在系统字体目录中查找 CJK 字体。
    [[nodiscard]] auto find_system_cjk_font() -> std::optional<std::filesystem::path>;

    /// 便捷入口：在系统字体目录中按文件名子串查找首个字体文件。
    [[nodiscard]] auto find_system_font(std::string_view file_hint)
        -> std::optional<std::filesystem::path>;

    /// 把系统 CJK 字体挂载为资源并注册为默认回退。无 CJK 字体时返回 false。
    [[nodiscard]] auto
    register_system_cjk_fallback(resource::ResourceManager& resources, FontFamilyRegistry& registry)
        -> FontResult<bool>;

    /// 桌面字体偏好线索（由应用层从桌面环境或显式环境变量提取，不改变默认字号或默认字重）。
    struct SystemFontHint {
        std::optional<std::string> ui_raw;
        std::optional<std::string> mono_raw;
        bool ui_is_qt_format = false;
        bool mono_is_qt_format = false;
        std::string ui_source;
        std::string mono_source;
    };

    /// 系统默认字体注册结果（供诊断与日志记录）。
    struct RegisteredSystemFonts {
        bool installed_ui_family = false;
        bool installed_mono_family = false;
        bool has_cjk_coverage = false;
        std::string resolved_ui_family;
        std::string resolved_mono_family;
        std::size_t ui_face_count = 0;
        std::size_t fallback_face_count = 0;
    };

    /// 解析并事务性注册系统默认 UI 字体族（`families/system-ui`）、可选等宽族
    /// （`families/system-mono`）及受控回退链（末尾保留 `families/default-ui`）。
    /// 任一步无法建立可用主族时返回 `installed_ui_family = false` 且不修改 `registry`。
    [[nodiscard]] auto register_system_default_fonts(
        resource::ResourceManager& resources,
        FontFamilyRegistry& registry,
        FontLoader& loader,
        const SystemFontHint& hint = {}
    ) -> FontResult<RegisteredSystemFonts>;
} // namespace nandina::text

#endif // NANDINA_EXPERIMENT_TEXT_SYSTEM_FONTS_HPP
