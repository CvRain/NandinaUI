//
// Created by cvrain on 2026/7/3.
//
// reactive/batch — 批量更新 (移植自 v2 Zig 版)
//
// batch(g, fn) 在一个批处理作用域内执行 fn(): 作用域内对 signal 的多次 set 只标记
// 失效、不立即触发 effect; 作用域退出 (最外层) 时统一 flush 一次, 把每个受影响的
// effect 合并为单次执行。支持嵌套; 若外层还有应用 tick 延迟域, 则留到其 reactive phase。
// 即使 fn 抛异常, end_batch 也保证被调用, 不会卡在批量模式。
//

#ifndef NANDINA_EXPERIMENT_REACTIVE_BATCH_HPP
#define NANDINA_EXPERIMENT_REACTIVE_BATCH_HPP

#include "graph.hpp"

#include <utility>

namespace nandina::reactive
{

    /// 在批处理作用域内执行 fn。fn 签名为 void()。
    /// std::invocable 约束 Fn 可无参数调用。
    template<typename Fn>
        requires std::invocable<Fn>
    void batch(Graph& graph, Fn&& fn) {
        graph.begin_batch();
        try {
            std::forward<Fn>(fn)();
        }
        catch (...) {
            try {
                graph.end_batch();
            }
            catch (...) {
                // 异常退出仍提交已写入的值；刷新也失败时优先报告批体异常。
            }
            throw;
        }
        graph.end_batch();
    }

} // namespace nandina::reactive

#endif // NANDINA_EXPERIMENT_REACTIVE_BATCH_HPP
