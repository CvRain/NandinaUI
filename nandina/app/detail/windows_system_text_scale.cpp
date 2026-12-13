// app/detail/windows_system_text_scale — Windows 无障碍文字缩放的注册表读取。
#include "windows_system_text_scale.hpp"

#if defined(_WIN32)

    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>

    #include <chrono>
    #include <cstdint>
    #include <optional>

namespace nandina::app::detail
{
    namespace
    {
        constexpr wchar_t kAccessibilityKey[] = L"Software\\Microsoft\\Accessibility";
        constexpr wchar_t kTextScaleValue[] = L"TextScaleFactor";

        /// 读取百分数；键不存在/类型不符/长度不符都返回 nullopt。
        [[nodiscard]] auto read_text_scale_percent() -> std::optional<std::uint32_t> {
            HKEY key = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, kAccessibilityKey, 0, KEY_QUERY_VALUE, &key)
                != ERROR_SUCCESS)
            {
                return std::nullopt;
            }
            DWORD type = 0;
            DWORD value = 0;
            DWORD size = sizeof(value);
            const auto status = RegQueryValueExW(
                key,
                kTextScaleValue,
                nullptr,
                &type,
                reinterpret_cast<LPBYTE>(&value),
                &size
            );
            RegCloseKey(key);
            if (status != ERROR_SUCCESS || type != REG_DWORD || size != sizeof(value)) {
                return std::nullopt;
            }
            return value;
        }

        /// 读取 Windows 辅助功能「动画效果」（SPI_GETCLIENTAREAANIMATION）：关闭时返回 true。
        [[nodiscard]] auto read_reduced_motion() -> std::optional<bool> {
            BOOL animations_enabled = TRUE;
            if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations_enabled, 0) == 0) {
                return std::nullopt;
            }
            return animations_enabled == FALSE;
        }

        [[nodiscard]] auto query_windows_preferences() -> SystemPreferencesSnapshot {
            const auto percent = read_text_scale_percent();
            return {
                .text_scale = percent.has_value() ? text_scale_from_percent(*percent)
                                                  : std::nullopt,
                .reduced_motion = read_reduced_motion(),
            };
        }
    } // namespace

    auto WindowsSystemTextScaleSource::snapshot() const -> SystemPreferencesSnapshot {
        const auto current = query_windows_preferences();
        last_snapshot_ = current;
        has_baseline_ = true;
        return current;
    }

    auto WindowsSystemTextScaleSource::poll_changes() -> std::optional<SystemPreferencesSnapshot> {
        const auto now = std::chrono::steady_clock::now();
        if (has_polled_ && now < next_poll_) {
            return std::nullopt;
        }
        has_polled_ = true;
        next_poll_ = now + poll_interval_;

        const auto current = query_windows_preferences();
        if (!has_baseline_) {
            last_snapshot_ = current;
            has_baseline_ = true;
            return current == SystemPreferencesSnapshot {} ? std::nullopt : std::optional(current);
        }
        if (current == last_snapshot_) {
            return std::nullopt;
        }
        last_snapshot_ = current;
        return current;
    }

} // namespace nandina::app::detail

#endif // _WIN32
