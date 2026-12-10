//
// app/detail/desktop_font_preferences — Linux desktop UI/monospace font preference discovery.
//
// Layered query strategy (never uses XDG Portal for font names):
//   0. Explicit env overrides: `NANDINA_FONT_FAMILY` / `NANDINA_MONO_FONT_FAMILY`
//   1. GNOME/GTK desktops: `gsettings` -> `~/.config/gtk-4.0/settings.ini` -> `gtk-3.0/settings.ini`
//   2. KDE Plasma: `kreadconfig6` -> `kreadconfig5` -> `~/.config/kdeglobals` (never `gsettings`)
//   3. Pure WMs (Hyprland/Niri/Sway/i3/...) & unknown: empty -> Fontconfig `sans-serif`/`monospace`
//

#ifndef NANDINA_EXPERIMENT_APP_DETAIL_DESKTOP_FONT_PREFERENCES_HPP
#define NANDINA_EXPERIMENT_APP_DETAIL_DESKTOP_FONT_PREFERENCES_HPP

#if defined(__linux__)

    #include <filesystem>
    #include <functional>
    #include <initializer_list>
    #include <optional>
    #include <string>
    #include <string_view>

namespace nandina::app::detail
{
    enum class LinuxDesktopKind {
        gnome_gtk,
        kde_plasma,
        pure_wm,
        unknown,
    };

    struct DesktopFontPreferences {
        std::optional<std::string> ui_font_raw;
        std::optional<std::string> mono_font_raw;
        std::string ui_source;
        std::string mono_source;
        bool ui_is_qt_format = false;
        bool mono_is_qt_format = false;
        LinuxDesktopKind desktop = LinuxDesktopKind::unknown;
    };

    /// Injectable hooks for deterministic unit testing without spawning real desktop commands or
    /// touching real `$HOME` / `$XDG_CONFIG_HOME` files.
    struct DesktopFontQueryHooks {
        std::function<std::optional<std::string>(std::string_view)> get_env;
        std::function<std::optional<std::string>(std::initializer_list<std::string_view>)>
            run_command;
        std::function<std::optional<std::string>(const std::filesystem::path&)> read_file;
    };

    /// Classifies Linux desktop session from `XDG_CURRENT_DESKTOP` and `DESKTOP_SESSION`
    /// (colon-separated, case-insensitive).
    [[nodiscard]] auto
    classify_linux_desktop(std::string_view xdg_current_desktop, std::string_view desktop_session)
        -> LinuxDesktopKind;

    /// Parses `[Settings] gtk-font-name=` from GTK3/GTK4 `settings.ini` (UTF-8 BOM + last-wins).
    [[nodiscard]] auto parse_gtk_font_name_ini(std::string_view ini_text)
        -> std::optional<std::string>;

    struct KdeGlobalsFonts {
        std::optional<std::string> ui_font;
        std::optional<std::string> mono_font;
    };

    /// Parses `[General] font=` and `[General] fixed=` from KDE `kdeglobals` (UTF-8 BOM +
    /// last-wins).
    [[nodiscard]] auto parse_kde_globals_fonts(std::string_view ini_text) -> KdeGlobalsFonts;

    /// Queries desktop UI & monospace font preference strings using the layered desktop strategy.
    [[nodiscard]] auto query_linux_desktop_font_preferences(const DesktopFontQueryHooks& hooks = {})
        -> DesktopFontPreferences;
} // namespace nandina::app::detail

#endif // __linux__

#endif // NANDINA_EXPERIMENT_APP_DETAIL_DESKTOP_FONT_PREFERENCES_HPP
