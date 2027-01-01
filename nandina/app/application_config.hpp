#ifndef NANDINA_EXPERIMENT_APP_APPLICATION_CONFIG_HPP
#define NANDINA_EXPERIMENT_APP_APPLICATION_CONFIG_HPP

#include <filesystem>
#include <map>
#include <string>

namespace nandina::app
{
    /// 启动默认字体策略。
    enum class DefaultFontPolicy {
        /// 沿用历史内嵌 `families/default-ui` 与目录扫描 CJK 回退（确定性，不读取桌面字体设置；
        /// 适用于单元测试、无头探针与页面 golden 基线）。
        legacy_builtin,
        /// 发现并事务性注册系统/桌面默认 UI 与等宽字体及受控回退链，内嵌字体保留在链尾兜底
        /// （`NanApplication{}` 与 `NanApplicationConfig` 的默认值）。
        system,
    };

    struct NanApplicationConfig {
        std::string application_id;
        std::filesystem::path executable_path;
        std::map<std::string, std::string, std::less<>> environment;
        /// 资源包文件名（相对于定位到的资源根）。**默认为空：启动不自动发现/打开包**；
        /// 需要自动开包时显式设为 "resources.db"，或使用 NanApplication::mount_resource_backend()
        /// 注入自定义后端。空值不是"回退到默认 resources.db"。
        std::string resource_package;
        /// 默认字体解析策略：默认 `system`（真实应用开箱即用桌面字体）；
        /// 确定性测试、无头探针与 golden 基线应显式设为 `legacy_builtin`。
        DefaultFontPolicy default_font_policy = DefaultFontPolicy::system;
        /// 是否在 `NanApplication` 构造时自动注册框架内置主题族（`butter` / `fluent` / `material`）。
        /// 默认 `true` 让应用开箱即可 `select_family(BuiltInFamily::butter)`；最小化目录测试可设为 `false`。
        bool register_builtin_themes = true;

        [[nodiscard]] static auto for_process(std::string application_id) -> NanApplicationConfig;
    };
} // namespace nandina::app

#endif
