/// showcase/components/lab_shell.hpp — Stage 2 组件实验室外壳（与旧 Sidebar 并行，零影响旧 golden）。
#pragma once

#include <nandina/app/shell_context.hpp>

namespace nandina::showcase
{
    class LabShell {
    public:
        explicit LabShell(const app::ShellContext& context);

        [[nodiscard]] auto build_shell() const -> widget::View;

    private:
        app::ShellContext context_;
    };
} // namespace nandina::showcase
