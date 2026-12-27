#pragma once

#include <chrono>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

namespace nandina::app::detail
{
    inline constexpr auto kDefaultClipboardTimeout = std::chrono::milliseconds(500);
    inline constexpr std::size_t kDefaultMaxClipboardBytes = 16U * 1024U * 1024U;

    [[nodiscard]] auto is_wayland_session(const char* wayland_display) noexcept -> bool;

    [[nodiscard]] auto read_command_output(
        std::initializer_list<std::string_view> command,
        std::chrono::milliseconds timeout = kDefaultClipboardTimeout,
        std::size_t max_bytes = kDefaultMaxClipboardBytes
    ) -> std::optional<std::string>;
    auto write_command_input(
        std::initializer_list<std::string_view> command,
        std::string_view text,
        std::chrono::milliseconds timeout = kDefaultClipboardTimeout,
        std::size_t max_bytes = kDefaultMaxClipboardBytes
    ) -> bool;

    [[nodiscard]] auto read_wayland_clipboard() -> std::optional<std::string>;
    auto write_wayland_clipboard(std::string_view text) -> bool;
} // namespace nandina::app::detail
