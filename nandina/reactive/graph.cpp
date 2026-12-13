//
// Created by cvrain on 2026/7/3.
//

#include "graph.hpp"

#include <algorithm>
#include <cassert>
#include <stdexcept>
#include <utility>

namespace nandina::reactive
{

    Graph::DeferredEffects::DeferredEffects(Graph& graph): graph_(&graph) {
        graph_->begin_deferred_effects();
    }

    Graph::DeferredEffects::~DeferredEffects() {
        if (graph_ != nullptr) {
            graph_->end_deferred_effects(false);
        }
    }

    Graph::DeferredEffects::DeferredEffects(DeferredEffects&& other) noexcept:
        graph_(std::exchange(other.graph_, nullptr)) {}

    auto Graph::DeferredEffects::operator=(DeferredEffects&& other) noexcept -> DeferredEffects& {
        if (this != &other) {
            if (graph_ != nullptr) {
                graph_->end_deferred_effects(false);
            }
            graph_ = std::exchange(other.graph_, nullptr);
        }
        return *this;
    }

    void Graph::DeferredEffects::commit() {
        if (graph_ == nullptr) {
            return;
        }
        auto* graph = std::exchange(graph_, nullptr);
        graph->end_deferred_effects(true);
    }

    Graph::~Graph() {
        // 整体析构: 各 reactor 的 teardown 跳过跨节点解绑 (都将被释放, 解绑既无必要
        // 又有 use-after-free 风险)。逐个释放。
        tearing_down_ = true;
        reactors_.clear();
    }

    auto Graph::next_id() -> std::uint64_t {
        return next_id_++;
    }

    auto Graph::adopt(std::unique_ptr<Reactor> reactor) -> Reactor* {
        auto* raw = reactor.get();
        reactors_.emplace_back(std::move(reactor));
        raw->self_ = reactors_.back();
        return raw;
    }

    void Graph::dispose_reactor(Reactor* reactor) {
        if (tearing_down_ || reactor == nullptr || reactor->disposed) {
            return;
        }
        reactor->disposed = true;
        if (reactor->scope_) {
            std::erase(*reactor->scope_, reactor);
            reactor->scope_ = nullptr;
        }
        clear_reactor_deps(*reactor);
        // 从 pending 移除, 避免 flush 时执行已释放对象。
        std::erase(pending_, reactor);
        std::erase(next_pending_, reactor);
        ran_in_flush_.erase(reactor);
        // 从容器摘除后才释放捕获，析构回调可能重入图。
        auto owned = reactor->self_.lock();
        std::erase(reactors_, owned);
    }

    // ── 依赖追踪 ────────────────────────────────────────────────────────────────

    void Graph::track(Source& source) const {
        auto* reader = current_reader_;
        if (reader == nullptr || reader->disposed) {
            return;
        }
        // 去重: 同一 reader 一次执行内重复读同一 source 只建一条边。
        for (const auto* s: reader->sources) {
            if (s == &source) {
                return;
            }
        }
        reader->sources.push_back(&source);
        source.subs.push_back(reader);
    }

    auto Graph::begin_read(Reactor* reactor) -> Reactor* {
        auto* prev = current_reader_;
        current_reader_ = reactor;
        if (reactor) {
            reactor->propagated_ = false;
        }
        return prev;
    }

    void Graph::end_read(Reactor* previous) {
        current_reader_ = previous;
    }

    void Graph::clear_reactor_deps(Reactor& reactor) {
        for (auto* source: reactor.sources) {
            std::erase(source->subs, &reactor);
        }
        reactor.sources.clear();
    }

    void Graph::detach_source(Source& source) {
        for (auto* reactor: source.subs) {
            std::erase(reactor->sources, &source);
        }
        source.subs.clear();
    }

    // ── 失效与调度 ──────────────────────────────────────────────────────────────

    void Graph::notify_source(Source& source) {
        ++source.version;
        // 订阅者在传播中可能修改 source.subs (动态依赖), 先按当前快照逐个失效。
        // invalidate 不会向 source.subs 追加元素, 故索引遍历安全; 但可能移除,
        // 因此拷贝一份快照避免迭代器失效。
        const auto snapshot = source.subs;
        for (auto* reactor: snapshot) {
            invalidate_reactor(*reactor);
        }
        if (batch_depth_ == 0 && deferred_effect_depth_ == 0 && !flushing_) {
            flush();
        }
    }

    void Graph::invalidate_reactor(Reactor& reactor) {
        if (reactor.disposed) {
            return;
        }
        // 脏缓存和下游是否已收到失效通知是两个独立状态。
        if (reactor.propagated_) {
            return;
        }
        reactor.propagated_ = true;
        reactor.state = ReactorState::dirty;
        reactor.on_invalidate(*this);
    }

    void Graph::enqueue(Reactor& reactor) {
        if (reactor.in_queue || reactor.disposed) {
            return;
        }
        if (flushing_ && ran_in_flush_.contains(&reactor)) {
            next_pending_.push_back(&reactor);
            reactor.in_queue = true;
            return;
        }
        pending_.push_back(&reactor);
        reactor.in_queue = true;
    }

    void Graph::rearm_after_failure() {
        // 丢弃波次时，所有已传播过的中间节点也必须允许重新通知。
        for (const auto& reactor: reactors_) {
            reactor->propagated_ = false;
        }
    }

    void Graph::flush() {
        if (flushing_ || batch_depth_ > 0 || deferred_effect_depth_ > 0) {
            return;
        }
        if (current_reader_) {
            flush_requested_ = true;
            return;
        }
        flush_requested_ = false;
        flushing_ = true;
        ran_in_flush_.clear();

        try {
            // 先出队再执行，回调中 dispose 任意节点都不会跳过下一项。
            std::size_t runs = 0;
            constexpr std::size_t max_effects_per_flush = 10'000;
            while (!pending_.empty()) {
                if (runs++ >= max_effects_per_flush) {
                    throw std::runtime_error("reactive effect cascade exceeded flush limit");
                }
                auto* reactor = pending_.front();
                pending_.pop_front();
                reactor->in_queue = false;
                if (reactor->disposed) {
                    continue;
                }
                ran_in_flush_.insert(reactor);
                reactor->run(*this);
            }
            pending_.swap(next_pending_);
        }
        catch (...) {
            for (auto* reactor: pending_) {
                reactor->in_queue = false;
            }
            for (auto* reactor: next_pending_) {
                reactor->in_queue = false;
            }
            pending_.clear();
            next_pending_.clear();
            rearm_after_failure();
            ran_in_flush_.clear();
            flushing_ = false;
            throw;
        }
        ran_in_flush_.clear();
        flushing_ = false;
    }

    void Graph::run_effect_once(Reactor& reactor) {
        const bool outer_flush = flushing_;
        if (!outer_flush) {
            flushing_ = true;
            ran_in_flush_.clear();
        }
        ran_in_flush_.insert(&reactor);
        try {
            reactor.run(*this);
        }
        catch (...) {
            if (!outer_flush) {
                for (auto* pending: next_pending_) {
                    pending->in_queue = false;
                }
                next_pending_.clear();
                rearm_after_failure();
                ran_in_flush_.clear();
                flushing_ = false;
            }
            throw;
        }
        if (!outer_flush) {
            // A new effect is created while the application tick's deferred batch may
            // already hold queued effects (for example a page build after a signal
            // write). Keep that queue and append only what this run invalidated:
            // replacing it dropped effects whose in_queue flag stayed set, so the
            // binding never ran again.
            pending_.insert(pending_.end(), next_pending_.begin(), next_pending_.end());
            next_pending_.clear();
            ran_in_flush_.clear();
            flushing_ = false;
        }
    }

    auto Graph::has_pending_effects() const -> bool {
        return !pending_.empty() || !next_pending_.empty();
    }

    void Graph::begin_deferred_effects() {
        ++deferred_effect_depth_;
    }

    void Graph::end_deferred_effects(const bool flush_pending) {
        assert(deferred_effect_depth_ > 0);
        --deferred_effect_depth_;
        if (flush_pending && deferred_effect_depth_ == 0 && batch_depth_ == 0) {
            flush();
        }
    }

    // ── batch ───────────────────────────────────────────────────────────────────

    void Graph::begin_batch() {
        ++batch_depth_;
    }

    void Graph::end_batch() {
        assert(batch_depth_ > 0);
        --batch_depth_;
        if (batch_depth_ == 0 && deferred_effect_depth_ == 0) {
            flush();
        }
    }

} // namespace nandina::reactive
