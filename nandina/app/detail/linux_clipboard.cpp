#include "linux_clipboard.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <spawn.h>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace nandina::app::detail
{
    namespace
    {
        class Pipe {
        public:
            Pipe() {
                std::array<int, 2> descriptors {};
                if (pipe2(descriptors.data(), O_CLOEXEC) != 0) {
                    return;
                }
                read_ = move_above_standard(descriptors[0]);
                write_ = move_above_standard(descriptors[1]);
                if (read_ < 0 || write_ < 0) {
                    close_all();
                }
            }

            ~Pipe() {
                close_all();
            }

            Pipe(const Pipe&) = delete;
            auto operator=(const Pipe&) -> Pipe& = delete;

            [[nodiscard]] auto valid() const noexcept -> bool {
                return read_ >= 0 && write_ >= 0;
            }

            [[nodiscard]] auto read_descriptor() const noexcept -> int {
                return read_;
            }

            [[nodiscard]] auto write_descriptor() const noexcept -> int {
                return write_;
            }

            void close_read() noexcept {
                close_descriptor(read_);
            }

            void close_write() noexcept {
                close_descriptor(write_);
            }

        private:
            [[nodiscard]] static auto move_above_standard(const int descriptor) noexcept -> int {
                if (descriptor > STDERR_FILENO) {
                    return descriptor;
                }
                const auto moved = fcntl(descriptor, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
                (void)close(descriptor);
                return moved;
            }

            static void close_descriptor(int& descriptor) noexcept {
                if (descriptor >= 0) {
                    (void)close(descriptor);
                    descriptor = -1;
                }
            }

            void close_all() noexcept {
                close_read();
                close_write();
            }

            int read_ = -1;
            int write_ = -1;
        };

        class BlockedSigpipe {
        public:
            BlockedSigpipe() {
                sigemptyset(&mask_);
                sigaddset(&mask_, SIGPIPE);
                blocked_ = pthread_sigmask(SIG_BLOCK, &mask_, &previous_mask_) == 0;
                if (blocked_) {
                    sigset_t pending {};
                    if (sigpending(&pending) == 0) {
                        was_pending_ = sigismember(&pending, SIGPIPE) == 1;
                    }
                }
            }

            ~BlockedSigpipe() {
                if (!blocked_) {
                    return;
                }
                if (!was_pending_) {
                    timespec timeout {};
                    (void)sigtimedwait(&mask_, nullptr, &timeout);
                }
                (void)pthread_sigmask(SIG_SETMASK, &previous_mask_, nullptr);
            }

            BlockedSigpipe(const BlockedSigpipe&) = delete;
            auto operator=(const BlockedSigpipe&) -> BlockedSigpipe& = delete;

        private:
            sigset_t mask_ {};
            sigset_t previous_mask_ {};
            bool blocked_ = false;
            bool was_pending_ = false;
        };

        [[nodiscard]] auto make_arguments(
            const std::initializer_list<std::string_view> command,
            std::vector<std::string>& owned
        ) -> std::vector<char*> {
            owned.reserve(command.size());
            for (const auto argument: command) {
                owned.emplace_back(argument);
            }

            std::vector<char*> arguments;
            arguments.reserve(owned.size() + 1);
            for (auto& argument: owned) {
                arguments.push_back(argument.data());
            }
            arguments.push_back(nullptr);
            return arguments;
        }

        [[nodiscard]] auto spawn_command(
            const std::initializer_list<std::string_view> command,
            posix_spawn_file_actions_t& actions
        ) -> std::optional<pid_t> {
            if (command.size() == 0 || command.begin()->empty()) {
                return std::nullopt;
            }

            std::vector<std::string> owned;
            auto arguments = make_arguments(command, owned);
            pid_t process = -1;
            const auto result = posix_spawnp(
                &process,
                arguments.front(),
                &actions,
                nullptr,
                arguments.data(),
                environ
            );
            return result == 0 ? std::optional<pid_t>(process) : std::nullopt;
        }

        void kill_and_reap(const pid_t process) noexcept {
            (void)kill(process, SIGKILL);
            int status = 0;
            while (waitpid(process, &status, 0) == -1) {
                if (errno != EINTR) {
                    break;
                }
            }
        }

        [[nodiscard]] auto set_nonblocking(const int descriptor) noexcept -> bool {
            const int flags = fcntl(descriptor, F_GETFL, 0);
            if (flags < 0) {
                return false;
            }
            return fcntl(descriptor, F_SETFL, flags | O_NONBLOCK) == 0;
        }

        [[nodiscard]] auto wait_until_deadline(
            const pid_t process,
            const std::chrono::steady_clock::time_point deadline
        ) noexcept -> bool {
            int status = 0;
            while (true) {
                const pid_t result = waitpid(process, &status, WNOHANG);
                if (result == process) {
                    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
                }
                if (result == -1) {
                    if (errno == EINTR) {
                        continue;
                    }
                    return false;
                }
                const auto now = std::chrono::steady_clock::now();
                if (now >= deadline) {
                    kill_and_reap(process);
                    return false;
                }
                const auto remaining =
                    std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
                const int wait_ms =
                    static_cast<int>(std::clamp<std::int64_t>(remaining.count(), 1, 5));
                (void)poll(nullptr, 0, wait_ms);
            }
        }

        [[nodiscard]] auto
        configure_read_actions(posix_spawn_file_actions_t& actions, const Pipe& pipe) noexcept
            -> bool {
            return posix_spawn_file_actions_adddup2(
                       &actions,
                       pipe.write_descriptor(),
                       STDOUT_FILENO
                   )
                == 0
                && posix_spawn_file_actions_addopen(
                       &actions,
                       STDIN_FILENO,
                       "/dev/null",
                       O_RDONLY,
                       0
                   )
                == 0
                && posix_spawn_file_actions_addopen(
                       &actions,
                       STDERR_FILENO,
                       "/dev/null",
                       O_WRONLY,
                       0
                   )
                == 0
                && posix_spawn_file_actions_addclose(&actions, pipe.read_descriptor()) == 0
                && posix_spawn_file_actions_addclose(&actions, pipe.write_descriptor()) == 0;
        }

        [[nodiscard]] auto
        configure_write_actions(posix_spawn_file_actions_t& actions, const Pipe& pipe) noexcept
            -> bool {
            return posix_spawn_file_actions_adddup2(&actions, pipe.read_descriptor(), STDIN_FILENO)
                == 0
                && posix_spawn_file_actions_addopen(
                       &actions,
                       STDOUT_FILENO,
                       "/dev/null",
                       O_WRONLY,
                       0
                   )
                == 0
                && posix_spawn_file_actions_addopen(
                       &actions,
                       STDERR_FILENO,
                       "/dev/null",
                       O_WRONLY,
                       0
                   )
                == 0
                && posix_spawn_file_actions_addclose(&actions, pipe.read_descriptor()) == 0
                && posix_spawn_file_actions_addclose(&actions, pipe.write_descriptor()) == 0;
        }
    } // namespace

    auto is_wayland_session(const char* wayland_display) noexcept -> bool {
        return wayland_display != nullptr && wayland_display[0] != '\0';
    }

    auto read_command_output(
        const std::initializer_list<std::string_view> command,
        const std::chrono::milliseconds timeout,
        const std::size_t max_bytes
    ) -> std::optional<std::string> {
        if (timeout <= std::chrono::milliseconds::zero()) {
            return std::nullopt;
        }
        Pipe pipe;
        if (!pipe.valid() || !set_nonblocking(pipe.read_descriptor())) {
            return std::nullopt;
        }

        posix_spawn_file_actions_t actions {};
        if (posix_spawn_file_actions_init(&actions) != 0) {
            return std::nullopt;
        }
        const auto process =
            configure_read_actions(actions, pipe) ? spawn_command(command, actions) : std::nullopt;
        (void)posix_spawn_file_actions_destroy(&actions);
        if (!process) {
            return std::nullopt;
        }

        pipe.close_write();
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        std::string output;
        std::array<char, 4096> buffer {};
        bool read_succeeded = true;
        bool reached_eof = false;
        while (read_succeeded && !reached_eof) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                read_succeeded = false;
                break;
            }
            const auto remaining =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
            const int wait_ms =
                static_cast<int>(std::clamp<std::int64_t>(remaining.count(), 1, 50));
            pollfd descriptor {
                .fd = pipe.read_descriptor(),
                .events = POLLIN,
                .revents = 0,
            };
            const int ready = poll(&descriptor, 1, wait_ms);
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                read_succeeded = false;
                break;
            }
            if (ready == 0) {
                continue;
            }
            while (true) {
                const auto count = read(pipe.read_descriptor(), buffer.data(), buffer.size());
                if (count > 0) {
                    const auto chunk = static_cast<std::size_t>(count);
                    if (chunk > max_bytes || output.size() > max_bytes - chunk) {
                        read_succeeded = false;
                        break;
                    }
                    output.append(buffer.data(), chunk);
                    continue;
                }
                if (count == 0) {
                    reached_eof = true;
                    break;
                }
                if (errno == EINTR) {
                    continue;
                }
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }
                read_succeeded = false;
                break;
            }
        }
        pipe.close_read();
        if (!read_succeeded || !reached_eof) {
            kill_and_reap(*process);
            return std::nullopt;
        }
        return wait_until_deadline(*process, deadline)
            ? std::optional<std::string>(std::move(output))
            : std::nullopt;
    }

    auto write_command_input(
        const std::initializer_list<std::string_view> command,
        const std::string_view text,
        const std::chrono::milliseconds timeout,
        const std::size_t max_bytes
    ) -> bool {
        if (timeout <= std::chrono::milliseconds::zero() || text.size() > max_bytes) {
            return false;
        }
        Pipe pipe;
        if (!pipe.valid() || !set_nonblocking(pipe.write_descriptor())) {
            return false;
        }

        posix_spawn_file_actions_t actions {};
        if (posix_spawn_file_actions_init(&actions) != 0) {
            return false;
        }
        const auto process =
            configure_write_actions(actions, pipe) ? spawn_command(command, actions) : std::nullopt;
        (void)posix_spawn_file_actions_destroy(&actions);
        if (!process) {
            return false;
        }

        pipe.close_read();
        BlockedSigpipe blocked_sigpipe;
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        std::size_t offset = 0;
        bool write_failed = false;
        while (offset < text.size() && !write_failed) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                write_failed = true;
                break;
            }
            const auto remaining =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
            const int wait_ms =
                static_cast<int>(std::clamp<std::int64_t>(remaining.count(), 1, 50));
            pollfd descriptor {
                .fd = pipe.write_descriptor(),
                .events = POLLOUT,
                .revents = 0,
            };
            const int ready = poll(&descriptor, 1, wait_ms);
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                write_failed = true;
                break;
            }
            if (ready == 0) {
                continue;
            }
            if ((descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
                write_failed = true;
                break;
            }
            while (offset < text.size()) {
                const auto count =
                    write(pipe.write_descriptor(), text.data() + offset, text.size() - offset);
                if (count > 0) {
                    offset += static_cast<std::size_t>(count);
                    continue;
                }
                if (count < 0 && errno == EINTR) {
                    continue;
                }
                if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                    break;
                }
                write_failed = true;
                break;
            }
        }
        pipe.close_write();
        if (write_failed || offset != text.size()) {
            kill_and_reap(*process);
            return false;
        }
        return wait_until_deadline(*process, deadline);
    }

    auto read_wayland_clipboard() -> std::optional<std::string> {
        return read_command_output({"wl-paste", "--no-newline"});
    }

    auto write_wayland_clipboard(const std::string_view text) -> bool {
        return write_command_input({"wl-copy", "--type", "text/plain;charset=utf-8"}, text);
    }
} // namespace nandina::app::detail
