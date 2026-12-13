#ifndef NANDINA_EXPERIMENT_REACTIVE_EVENT_HPP
#define NANDINA_EXPERIMENT_REACTIVE_EVENT_HPP

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace nandina::reactive
{

    class Subscription {
    public:
        Subscription() = default;
        explicit Subscription(std::function<void()> disconnect):
            disconnect_(std::move(disconnect)) {}

        ~Subscription() {
            disconnect();
        }

        Subscription(const Subscription&) = delete;
        auto operator=(const Subscription&) -> Subscription& = delete;

        Subscription(Subscription&& other) noexcept:
            disconnect_(std::exchange(other.disconnect_, {})),
            owner_(std::move(other.owner_)) {}

        auto operator=(Subscription&& other) noexcept -> Subscription& {
            if (this != &other) {
                disconnect();
                disconnect_ = std::exchange(other.disconnect_, {});
                owner_ = std::move(other.owner_);
            }
            return *this;
        }

        void disconnect() {
            if (disconnect_) {
                auto callback = std::exchange(disconnect_, {});
                callback();
            }
        }

        [[nodiscard]] auto connected() const -> bool {
            return disconnect_ && (!owner_ || !owner_->expired());
        }

    private:
        template<typename...>
        friend class Event;

        std::function<void()> disconnect_;
        std::optional<std::weak_ptr<void>> owner_;
    };

    template<typename... Args>
    class Event {
    public:
        using Handler = std::function<void(Args...)>;

        [[nodiscard]] auto subscribe(Handler handler) const -> Subscription {
            auto entry = std::make_shared<Entry>(std::move(handler));
            state_->handlers.push_back(entry);
            std::weak_ptr<State> state = state_;
            Subscription token {[state, weak = std::weak_ptr(entry)] {
                if (auto locked = state.lock()) {
                    if (auto current = weak.lock()) {
                        current->connected = false;
                        std::erase(locked->handlers, current);
                    }
                }
            }};
            token.owner_ = state;
            return token;
        }

        void emit(Args... args) const {
            // 保活同一个可变回调，但不延长事件所有者的寿命。
            std::weak_ptr<State> state = state_;
            const auto snapshot = state_->handlers;
            for (const auto& entry: snapshot) {
                if (state.expired()) {
                    break;
                }
                if (entry->connected) {
                    entry->handler(args...);
                }
            }
        }

        [[nodiscard]] auto subscriber_count() const -> std::size_t {
            return state_->handlers.size();
        }

    private:
        struct Entry {
            Handler handler;
            bool connected = true;
        };

        struct State {
            std::vector<std::shared_ptr<Entry>> handlers;
        };

        std::shared_ptr<State> state_ = std::make_shared<State>();
    };

} // namespace nandina::reactive

#endif // NANDINA_EXPERIMENT_REACTIVE_EVENT_HPP
