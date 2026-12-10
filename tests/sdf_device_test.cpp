//
// 生产 SDF 路径的设备级像素测试。
//
// 同一组几何分别走 SFDL（GPU renderer → SdlRenderDevice 的 SDF 路径）与 CPU 几何（软件
// renderer → 三角形扇路径），再与解析预期（straight-alpha over）对照。采样点只取内部、
// 外部与描边带中心，避开 1–2px 的抗锯齿过渡带——AA 质量由探针的解析断言负责。
//
// 无桌面显示、或环境拿不到 GPU renderer 时以 77 退出（Meson 视为 skip）；有显示但像素不符
// 才返回 1。
//

#include <nandina/app/detail/application_font_access.hpp>
#include <nandina/app/nan_application.hpp>
#include <nandina/foundation/composition.hpp>
#include <nandina/foundation/nandina_color.hpp>
#include <nandina/foundation/nandina_color_space.hpp>
#include <nandina/render/backends/sdl_device.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/text/font_pipeline.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
    constexpr int kWidth = 240;
    constexpr int kHeight = 160;
    constexpr int kTolerance = 4;

    struct Rgba {
        int red = 0;
        int green = 0;
        int blue = 0;
        int alpha = 255;
    };

    [[nodiscard]] auto to_rgba(const nandina::foundation::NanColor& color) -> Rgba {
        const auto rgb = color.to<nandina::foundation::NanHexRgb>();
        return {rgb.red, rgb.green, rgb.blue, rgb.alpha};
    }

    /// 8 位采样值还原为作者颜色（编码 sRGB + alpha），作为共享合成器输入。
    [[nodiscard]] auto to_color(Rgba value) -> nandina::foundation::NanColor {
        const auto packed = (static_cast<std::uint32_t>(value.red) << 16U)
            | (static_cast<std::uint32_t>(value.green) << 8U)
            | static_cast<std::uint32_t>(value.blue);
        return nandina::foundation::NanColor::from_hex(
            packed,
            static_cast<float>(value.alpha) / 255.0F
        );
    }

    /// 与设备路径一致：消费 foundation 唯一合成器，再量化为 8 位比较。
    [[nodiscard]] auto over(Rgba background, Rgba foreground) -> Rgba {
        return to_rgba(
            nandina::foundation::nan_composite_over(to_color(foreground), to_color(background))
        );
    }

    /// 负向对照：线性通道合成（错误空间）。只用于证明读回容差能拒绝另一种合成空间。
    [[nodiscard]] auto linear_over(Rgba background, Rgba foreground) -> Rgba {
        const auto decode = [](int channel) {
            const auto value = static_cast<double>(channel) / 255.0;
            return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        const auto encode = [](double value) {
            const auto encoded =
                value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1.0 / 2.4) - 0.055;
            return static_cast<int>(std::lround(std::clamp(encoded, 0.0, 1.0) * 255.0));
        };
        const auto alpha = static_cast<double>(foreground.alpha) / 255.0;
        const auto mix = [&](int source, int destination) {
            return decode(source) * alpha + decode(destination) * (1.0 - alpha);
        };
        return Rgba {
            encode(mix(foreground.red, background.red)),
            encode(mix(foreground.green, background.green)),
            encode(mix(foreground.blue, background.blue)),
            255,
        };
    }

    [[nodiscard]] auto pixel(SDL_Surface* surface, int horizontal, int vertical) -> Rgba {
        Rgba result {};
        if (!SDL_ReadSurfacePixel(
                surface,
                horizontal,
                vertical,
                reinterpret_cast<Uint8*>(&result.red),
                reinterpret_cast<Uint8*>(&result.green),
                reinterpret_cast<Uint8*>(&result.blue),
                reinterpret_cast<Uint8*>(&result.alpha)
            ))
        {
            std::fprintf(
                stderr,
                "read pixel (%d,%d) failed: %s\n",
                horizontal,
                vertical,
                SDL_GetError()
            );
            return {};
        }
        return result;
    }

    /// 两个 8 位读回采样是否超出 §6.8 的合成容差；负向对照与正向断言共用。
    [[nodiscard]] auto differs_beyond_tolerance(Rgba lhs, Rgba rhs) -> bool {
        return std::abs(lhs.red - rhs.red) > kTolerance
            || std::abs(lhs.green - rhs.green) > kTolerance
            || std::abs(lhs.blue - rhs.blue) > kTolerance;
    }

    auto require(bool condition, const char* message) -> bool {
        if (!condition) {
            std::fprintf(stderr, "FAIL: %s\n", message);
        }
        return condition;
    }

    auto expect_pixel(
        SDL_Surface* surface,
        int horizontal,
        int vertical,
        Rgba expected,
        const char* label
    ) -> bool {
        const auto actual = pixel(surface, horizontal, vertical);
        if (std::abs(actual.red - expected.red) <= kTolerance
            && std::abs(actual.green - expected.green) <= kTolerance
            && std::abs(actual.blue - expected.blue) <= kTolerance)
        {
            return true;
        }
        std::fprintf(
            stderr,
            "FAIL: %s at (%d,%d): actual=(%d,%d,%d) expected=(%d,%d,%d)\n",
            label,
            horizontal,
            vertical,
            actual.red,
            actual.green,
            actual.blue,
            expected.red,
            expected.green,
            expected.blue
        );
        return false;
    }

    /// §6.8 步骤 1–3（GPU 路径）：真实 GPU renderer + SdlRenderDevice 绘制已知半透明层，
    /// 读回目标 framebuffer，与 foundation 唯一合成器对同一声明输入的结果比较。
    /// 入口颜色/alpha 先量化到 8 位（设备路径），目标为 SDL_PIXELFORMAT_RGBA32 离屏
    /// render target（8 位/通道）；容差 ±4 覆盖 float→8 位与驱动舍入，且小于编码/线性
    /// 两种合成空间的差异（负向对照证明）。
    auto check_composite_readback(SDL_Renderer* renderer) -> bool {
        const auto background = nandina::foundation::NanColor::from_hex(0x202833U);
        const auto first =
            nandina::foundation::NanColor::from_hex(0x3366CCU, static_cast<float>(0xB0U) / 255.0F);
        const auto second =
            nandina::foundation::NanColor::from_hex(0xC8783CU, static_cast<float>(0x80U) / 255.0F);
        nandina::render::SdlRenderDevice device(*renderer);
        device.begin_frame();
        device.clear(background);
        device.draw_rect(
            nandina::foundation::NanRect::from_ltrb(20.0F, 20.0F, 220.0F, 90.0F),
            first
        );
        device.draw_rect(
            nandina::foundation::NanRect::from_ltrb(60.0F, 40.0F, 180.0F, 110.0F),
            second
        );
        device.end_frame();
        auto* surface = SDL_RenderReadPixels(renderer, nullptr);
        if (!require(surface != nullptr, "read composite frame")) {
            return false;
        }
        const auto first_only = nandina::foundation::nan_composite_over(first, background);
        const auto both = nandina::foundation::nan_composite_over(second, first_only);
        bool ok = true;
        ok &= expect_pixel(surface, 40, 80, to_rgba(first_only), "composite: single layer");
        ok &= expect_pixel(surface, 100, 70, to_rgba(both), "composite: layered");
        // 负向对照：线性空间期望与读回必须超过容差（容差不能大到两种空间都通过）。
        const auto actual = pixel(surface, 100, 70);
        const auto linear =
            linear_over(linear_over(to_rgba(background), to_rgba(first)), to_rgba(second));
        ok &= require(
            differs_beyond_tolerance(actual, linear),
            "composite: linear space must exceed tolerance"
        );
        if (differs_beyond_tolerance(actual, to_rgba(both))) {
            std::fprintf(
                stderr,
                "FAIL: composite readback does not match the shared compositor: "
                "actual=(%d,%d,%d) expected=(%d,%d,%d)\n",
                actual.red,
                actual.green,
                actual.blue,
                to_rgba(both).red,
                to_rgba(both).green,
                to_rgba(both).blue
            );
            ok = false;
        }
        if (ok) {
            std::printf(
                "composite readback matches the shared compositor (encoded sRGB, tolerance %d)\n",
                kTolerance
            );
        }
        SDL_DestroySurface(surface);
        return ok;
    }

    /// §6.8 补充（默认 window swapchain）：真实窗口的默认目标是可呈现的 swapchain 图像，
    /// 不是离屏 render target，颜色空间/像素格式由平台与驱动决定。本实验的期望值使用
    /// 编码 sRGB 8 位；因此：
    /// - 读回不可用（隐藏窗口或后端不支持）打印 SKIP 原因并视为未覆盖，不判失败；
    /// - 目标不是 8 位 sRGB（HDR/浮点）同样 SKIP——本实验不宣称覆盖 HDR 目标；
    /// - 8 位 sRGB 目标必须与共享合成器一致，并拒绝线性空间负向对照。
    auto check_default_target_readback(SDL_Renderer* renderer) -> bool {
        if (!SDL_SetRenderTarget(renderer, nullptr)) {
            std::printf("SKIP: default swapchain target unavailable: %s\n", SDL_GetError());
            return true;
        }
        SDL_SetRenderScale(renderer, 1.0F, 1.0F);
        const auto background = nandina::foundation::NanColor::from_hex(0x202833U);
        const auto first =
            nandina::foundation::NanColor::from_hex(0x3366CCU, static_cast<float>(0xB0U) / 255.0F);
        const auto second =
            nandina::foundation::NanColor::from_hex(0xC8783CU, static_cast<float>(0x80U) / 255.0F);
        nandina::render::SdlRenderDevice device(*renderer);
        device.begin_frame();
        device.clear(background);
        device.draw_rect(
            nandina::foundation::NanRect::from_ltrb(20.0F, 20.0F, 220.0F, 90.0F),
            first
        );
        device.draw_rect(
            nandina::foundation::NanRect::from_ltrb(60.0F, 40.0F, 180.0F, 110.0F),
            second
        );
        device.end_frame();
        auto* surface = SDL_RenderReadPixels(renderer, nullptr);
        if (surface == nullptr) {
            std::printf("SKIP: default swapchain readback unavailable: %s\n", SDL_GetError());
            return true;
        }
        const bool srgb8 = SDL_BITSPERPIXEL(surface->format) == 32
            && SDL_ISPIXELFORMAT_ALPHA(surface->format)
            && SDL_GetSurfaceColorspace(surface) == SDL_COLORSPACE_SRGB;
        if (!srgb8) {
            std::printf(
                "SKIP: default swapchain target is not 8-bit sRGB (%s); the SDR readback "
                "experiment does not cover HDR targets\n",
                SDL_GetPixelFormatName(surface->format)
            );
            SDL_DestroySurface(surface);
            return true;
        }
        const auto first_only = nandina::foundation::nan_composite_over(first, background);
        const auto both = nandina::foundation::nan_composite_over(second, first_only);
        bool ok = true;
        ok &= expect_pixel(surface, 40, 80, to_rgba(first_only), "default target: single layer");
        ok &= expect_pixel(surface, 100, 70, to_rgba(both), "default target: layered");
        const auto actual = pixel(surface, 100, 70);
        const auto linear =
            linear_over(linear_over(to_rgba(background), to_rgba(first)), to_rgba(second));
        ok &= require(
            differs_beyond_tolerance(actual, linear),
            "default target: linear space must exceed tolerance"
        );
        if (differs_beyond_tolerance(actual, to_rgba(both))) {
            std::fprintf(
                stderr,
                "FAIL: default swapchain readback does not match the shared compositor: "
                "actual=(%d,%d,%d) expected=(%d,%d,%d)\n",
                actual.red,
                actual.green,
                actual.blue,
                to_rgba(both).red,
                to_rgba(both).green,
                to_rgba(both).blue
            );
            ok = false;
        }
        if (ok) {
            std::printf(
                "default swapchain readback matches the shared compositor (encoded sRGB, "
                "tolerance %d)\n",
                kTolerance
            );
        }
        SDL_DestroySurface(surface);
        return ok;
    }

    struct Scene {
        nandina::foundation::NanColor background;
        nandina::foundation::NanColor fill;
        nandina::foundation::NanColor outline;
        nandina::foundation::NanColor circle;
        nandina::foundation::NanRect fill_bounds;
        nandina::foundation::NanRect outline_bounds;
        nandina::foundation::NanPoint circle_center;
        float circle_radius = 0.0F;
    };

    auto draw_scene(nandina::render::SdlRenderDevice& device, const Scene& scene) -> void {
        device.begin_frame();
        device.clear(scene.background);
        device.draw_rounded_rect(scene.fill_bounds, 12.0F, scene.fill);
        device.draw_rounded_rect_outline(scene.outline_bounds, 10.0F, 4.0F, scene.outline);
        device.draw_circle(scene.circle_center, scene.circle_radius, scene.circle);
        device.end_frame();
    }

    /// 64×64 子像素的面积积分：几何覆盖率，独立于 shader 的 smoothstep 实现。
    [[nodiscard]] auto
    rect_coverage(float pixel_x, float pixel_y, float left, float top, float right, float bottom)
        -> float {
        constexpr int samples = 64;
        int inside = 0;
        for (int vertical = 0; vertical < samples; ++vertical) {
            for (int horizontal = 0; horizontal < samples; ++horizontal) {
                const float x =
                    pixel_x + (static_cast<float>(horizontal) + 0.5F) / static_cast<float>(samples);
                const float y =
                    pixel_y + (static_cast<float>(vertical) + 0.5F) / static_cast<float>(samples);
                inside += (x >= left && x < right && y >= top && y < bottom) ? 1 : 0;
            }
        }
        return static_cast<float>(inside) / static_cast<float>(samples * samples);
    }

    /// 直线边的覆盖率对照：把渲染像素反解成覆盖率，与几何面积积分逐边缘像素比较。
    /// 只采样边缘 2px 带，避免平坦区域把误差稀释掉。
    auto check_straight_edge_area(SDL_Renderer* renderer) -> bool {
        constexpr float left = 20.5F;
        constexpr float top = 30.25F;
        constexpr float right = 160.75F;
        constexpr float bottom = 90.5F;
        const Rgba background {32, 48, 64, 255};
        const Rgba fill {200, 60, 20, 255};
        bool ok = true;
        auto* previous_target = SDL_GetRenderTarget(renderer);
        auto* scratch =
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 320, 200);
        if (!require(scratch != nullptr, "create AA scratch target")) {
            return false;
        }
        SDL_SetRenderTarget(renderer, scratch);
        for (const float scale: {1.0F, 1.25F, 1.5F}) {
            SDL_SetRenderScale(renderer, scale, scale);
            nandina::render::SdlRenderDevice device(*renderer);
            device.begin_frame();
            device.clear(nandina::foundation::NanColor::from_hex(0x203040));
            device.draw_rect(
                nandina::foundation::NanRect::from_ltrb(left, top, right, bottom),
                nandina::foundation::NanColor::from_hex(0xC83C14)
            );
            device.end_frame();
            // 读回前复位缩放：SDL_RenderReadPixels 的区域按 pixel viewport 计算，
            // 非 1.0 缩放下会读回一个缩放后的子区域（表现为越界像素全黑）。
            SDL_SetRenderScale(renderer, 1, 1);
            auto* surface = SDL_RenderReadPixels(renderer, nullptr);
            if (!require(surface != nullptr, "read straight-edge frame")) {
                SDL_SetRenderScale(renderer, 1, 1);
                SDL_SetRenderTarget(renderer, previous_target);
                SDL_DestroyTexture(scratch);
                return false;
            }
            const auto device_left = static_cast<int>(std::floor(left * scale)) - 2;
            const auto device_top = static_cast<int>(std::floor(top * scale)) - 2;
            const auto device_right = static_cast<int>(std::ceil(right * scale)) + 2;
            const auto device_bottom = static_cast<int>(std::ceil(bottom * scale)) + 2;
            double error_sum = 0.0;
            double error_max = 0.0;
            int edge_pixels = 0;
            for (int y = device_top; y <= device_bottom; ++y) {
                for (int x = device_left; x <= device_right; ++x) {
                    const auto actual = pixel(surface, x, y);
                    const double measured = (static_cast<double>(actual.red) - background.red)
                        / (static_cast<double>(fill.red) - background.red);
                    const double expected = rect_coverage(
                        static_cast<float>(x),
                        static_cast<float>(y),
                        left * scale,
                        top * scale,
                        right * scale,
                        bottom * scale
                    );
                    // 只比较直边过渡带：排除角点附近的像素（SDF 的距离场在直角处与面积
                    // 积分本来就会不同，这里检验的是直线边），预期覆盖率也不能接近 0/1。
                    const bool near_corner = (x < device_left + 6 || x > device_right - 6)
                        && (y < device_top + 6 || y > device_bottom - 6);
                    if (!near_corner && expected > 0.03 && expected < 0.97) {
                        const double error = std::abs(measured - expected);
                        error_max = std::max(error_max, error);
                        error_sum += error;
                        ++edge_pixels;
                    }
                }
            }
            SDL_DestroySurface(surface);
            const double mae = edge_pixels > 0 ? error_sum / edge_pixels : 0.0;
            std::printf(
                "straight edge AA scale=%.2f edge_mae=%.3f max=%.3f edges=%d\n",
                scale,
                mae,
                error_max,
                edge_pixels
            );
            ok &= require(edge_pixels > 50, "edge band has enough pixels");
            ok &= require(mae <= 0.12, "straight edge area integral MAE");
            ok &= require(error_max <= 0.20, "straight edge area integral max");
        }
        SDL_SetRenderScale(renderer, 1, 1);
        SDL_SetRenderTarget(renderer, previous_target);
        SDL_DestroyTexture(scratch);
        return ok;
    }

    auto check_pixels(SDL_Surface* surface, const Scene& scene, const char* path) -> bool {
        const auto background = to_rgba(scene.background);
        const auto fill = over(background, to_rgba(scene.fill));
        const auto outline = over(background, to_rgba(scene.outline));
        const auto circle = over(background, to_rgba(scene.circle));
        bool ok = true;
        // 填充内部、圆角外侧。
        ok &= expect_pixel(surface, 60, 50, fill, path);
        ok &= expect_pixel(surface, 22, 22, background, path);
        // 描边带中心、中空。
        ok &= expect_pixel(surface, 175, 22, outline, path);
        ok &= expect_pixel(surface, 175, 50, background, path);
        // 圆内、圆外。
        ok &= expect_pixel(surface, 70, 120, circle, path);
        ok &= expect_pixel(surface, 70, 90, background, path);
        return ok;
    }

    auto check_coordinates(SDL_Renderer* renderer, bool sdf) -> bool {
        bool ok = true;
        nandina::render::SdlRenderDevice device(*renderer);
        for (const bool letterbox: {false, true}) {
            for (const float scale: {1.0F, 1.25F, 1.5F}) {
                for (int path = 0; path < (sdf ? 3 : 2); ++path) {
                    ok &= require(SDL_SetRenderScale(renderer, 1, 1), "reset scale");
                    ok &= require(SDL_SetRenderViewport(renderer, nullptr), "reset viewport");
                    ok &= require(
                        SDL_SetRenderLogicalPresentation(
                            renderer,
                            letterbox ? 120 : 0,
                            letterbox ? 100 : 0,
                            letterbox ? SDL_LOGICAL_PRESENTATION_LETTERBOX
                                      : SDL_LOGICAL_PRESENTATION_DISABLED
                        ),
                        "set presentation"
                    );
                    ok &= require(SDL_SetRenderScale(renderer, scale, scale), "set scale");
                    const SDL_Rect viewport {13, 9, 60, 40};
                    ok &= require(SDL_SetRenderViewport(renderer, &viewport), "set viewport");
                    SDL_FRect destination {};
                    SDL_GetRenderLogicalPresentationRect(renderer, &destination);
                    const float effective = scale * (letterbox ? destination.w / 120.0F : 1.0F);
                    const int x = static_cast<int>(std::floor(13 * effective + destination.x));
                    const int y = static_cast<int>(std::floor(9 * effective + destination.y));
                    device.begin_frame();
                    device.clear(nandina::foundation::NanColor::from_hex(0x203040));
                    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                    const SDL_FRect rect {3, 3, 6, 6};
                    if (path == 0) {
                        ok &= require(SDL_RenderFillRect(renderer, &rect), "native fill");
                    }
                    else if (path == 1) {
                        const SDL_FColor white {1, 1, 1, 1};
                        const SDL_Vertex vertices[] {
                            {{3, 3}, white, {}},
                            {{9, 3}, white, {}},
                            {{9, 9}, white, {}},
                            {{3, 9}, white, {}}
                        };
                        const int indices[] {0, 1, 2, 0, 2, 3};
                        ok &= require(
                            SDL_RenderGeometry(renderer, nullptr, vertices, 4, indices, 6),
                            "native geometry"
                        );
                    }
                    else {
                        device.draw_rect(
                            nandina::foundation::NanRect::from_ltrb(3, 3, 9, 9),
                            nandina::foundation::NanColor::from_hex(0xFFFFFF)
                        );
                    }
                    device.end_frame();
                    auto* cropped = SDL_RenderReadPixels(renderer, nullptr);
                    ok &= require(cropped != nullptr, "read viewport-cropped frame");
                    if (cropped != nullptr) {
                        ok &= expect_pixel(
                            cropped,
                            static_cast<int>(6 * effective),
                            static_cast<int>(6 * effective),
                            {255, 255, 255},
                            "cropped readback rebases the viewport origin"
                        );
                        SDL_DestroySurface(cropped);
                    }
                    // ReadPixels is viewport-cropped. Flush before changing view, then read
                    // the complete target, so samples are absolute framebuffer coordinates.
                    ok &= require(SDL_FlushRenderer(renderer), "flush coordinate frame");
                    SDL_SetRenderLogicalPresentation(
                        renderer,
                        0,
                        0,
                        SDL_LOGICAL_PRESENTATION_DISABLED
                    );
                    SDL_SetRenderScale(renderer, 1, 1);
                    SDL_SetRenderViewport(renderer, nullptr);
                    auto* pixels = SDL_RenderReadPixels(renderer, nullptr);
                    ok &= require(pixels != nullptr, "read full coordinate frame");
                    if (pixels != nullptr) {
                        std::printf(
                            "coordinates renderer=%s path=%d letterbox=%d scale=%.2f origin=%d,%d read=%dx%d\n",
                            SDL_GetRendererName(renderer),
                            path,
                            letterbox,
                            scale,
                            x,
                            y,
                            pixels->w,
                            pixels->h
                        );
                        ok &= expect_pixel(
                            pixels,
                            x + static_cast<int>(6 * effective),
                            y + static_cast<int>(6 * effective),
                            {255, 255, 255},
                            "shifted small shape"
                        );
                        ok &= expect_pixel(
                            pixels,
                            static_cast<int>(6 * effective),
                            static_cast<int>(6 * effective),
                            {32, 48, 64},
                            "unshifted location empty"
                        );
                        ok &= expect_pixel(
                            pixels,
                            x + static_cast<int>(12 * effective),
                            y + static_cast<int>(6 * effective),
                            {32, 48, 64},
                            "outside small shape"
                        );
                        SDL_DestroySurface(pixels);
                    }
                }
            }
        }
        return ok;
    }
    auto check_font_interleave(SDL_Renderer* renderer) -> bool {
        using nandina::foundation::NanPoint;
        using nandina::foundation::NanRect;
        nandina::render::SdlRenderDevice device(*renderer);
        auto app_config =
            nandina::app::NanApplicationConfig::for_process("com.nandina.test.sdf-font");
        app_config.default_font_policy = nandina::app::DefaultFontPolicy::legacy_builtin;
        auto application = nandina::app::NanApplication(std::move(app_config));
        nandina::text::FontPipelineCache fonts(
            device,
            nandina::app::detail::ApplicationFontAccess::font_loader(application),
            nandina::app::detail::ApplicationFontAccess::font_families(application)
        );
        const auto font = fonts.get({}, {.atlas_width = 32, .atlas_height = 32});
        if (!require(font.has_value(), "load actual font pipeline")) {
            return false;
        }
        const auto layout = (*font)->backend().layout({
            .text = "SDF atlas Ag 012",
            .style = {.font_size = 20.0F},
            .constraints = nandina::foundation::NanLayoutConstraints::loose(),
        });
        const auto white = nandina::foundation::NanColor::from_hex(0xFFFFFF);
        const auto background = nandina::foundation::NanColor::from_hex(0x203040);
        nandina::render::DrawContext context(device);
        const auto draw = [&](bool interleave) {
            device.begin_frame();
            device.clear(background);
            if (interleave) {
                device.draw_circle(NanPoint(20, 110), 8, white);
            }
            (*font)->pipeline().renderer->draw(layout, context, NanPoint(10, 10), white);
            if (interleave) {
                device.draw_rounded_rect(NanRect::from_ltrb(60, 100, 90, 130), 3, white);
            }
            // A second run also exercises an already-uploaded atlas after a fresh SDF bind.
            (*font)->pipeline().renderer->draw(layout, context, NanPoint(10, 50), white);
            if (interleave) {
                device.draw_circle(NanPoint(120, 110), 8, white);
            }
            device.end_frame();
            return SDL_RenderReadPixels(renderer, nullptr);
        };
        const auto uploads_before = device.stats().alpha_uploads;
        auto* actual = draw(true);
        const auto cold_uploads = device.stats().alpha_uploads - uploads_before;
        const auto uploads_after_cold = device.stats().alpha_uploads;
        auto* reference = draw(false);
        bool ok = require(reference != nullptr && actual != nullptr, "read real glyph frames");
        ok &= require(cold_uploads > 0, "cold interleaved run uploads the actual glyph atlas");
        ok &= require(
            device.stats().alpha_uploads == uploads_after_cold,
            "warm glyph run reuses uploaded atlas"
        );
        ok &= require(
            (*font)->atlas_pixel_count() > 2 * 32 * 32,
            "glyph atlas grows from small initial allocation"
        );
        int foreground = 0;
        int mismatches = 0;
        if (reference != nullptr && actual != nullptr) {
            for (int y = 0; y < 90; ++y) {
                for (int x = 0; x < kWidth; ++x) {
                    const auto expected = pixel(reference, x, y);
                    const auto observed = pixel(actual, x, y);
                    foreground += expected.red > 40;
                    mismatches += std::abs(expected.red - observed.red) > 2
                        || std::abs(expected.green - observed.green) > 2
                        || std::abs(expected.blue - observed.blue) > 2;
                }
            }
            ok &= require(foreground > 100, "reference contains rasterized glyphs");
            ok &= require(mismatches == 0, "real glyph atlas unchanged by SDF interleave");
            ok &= expect_pixel(actual, 120, 110, {255, 255, 255}, "SDF after real glyphs");
            ok &= expect_pixel(actual, 20, 110, {255, 255, 255}, "SDF before real glyphs");
        }
        std::printf(
            "font interleave: foreground=%d mismatches=%d atlas_pixels=%zu binds=%llu unbinds=%llu\n",
            foreground,
            mismatches,
            (*font)->atlas_pixel_count(),
            static_cast<unsigned long long>(device.sdf_diagnostics().frame_binds),
            static_cast<unsigned long long>(device.sdf_diagnostics().frame_unbinds)
        );
        SDL_DestroySurface(reference);
        SDL_DestroySurface(actual);
        return ok;
    }

    /// 线段与环形扇区的像素/AA/缓存断言。CPU 渲染器只验证几何与角度约定（圆头与 AA
    /// 由 SDF 路径提供，CPU 折线不保证），SDF 路径额外验证圆头、整环 seam 与缓存。
    /// 图形全部放在 60x60 逻辑区域内：240x160 的 render target 在 1.5 倍缩放下只剩
    /// 160x106 逻辑可视区，越界采样会读不到像素。
    auto check_line_arc(SDL_Renderer* renderer, const bool sdf) -> bool {
        using nandina::foundation::NanColor;
        using nandina::foundation::NanPoint;
        using nandina::render::SdlRenderDevice;
        const auto white = NanColor::from_hex(0xFFFFFF);
        const auto black = NanColor::from_hex(0x000000);
        const auto device_coordinate = [](const float logical, const float scale) {
            return static_cast<int>(std::lround(logical * scale));
        };
        const auto kPi = 3.14159265358979323846F;
        bool ok = true;
        auto device = SdlRenderDevice(*renderer);
        for (const float scale: {1.0F, 1.25F, 1.5F}) {
            SDL_SetRenderScale(renderer, scale, scale);
            device.begin_frame();
            device.clear(black);
            // 水平线段（半宽 2）与斜线（半宽 2.5）。
            device.draw_line(NanPoint(5.0F, 10.0F), NanPoint(30.0F, 10.0F), 4.0F, white);
            device.draw_line(NanPoint(5.0F, 20.0F), NanPoint(20.0F, 30.0F), 5.0F, white);
            // 整环：验证 seam 保护（整环没有角向边界）。
            device.draw_arc(NanPoint(35.0F, 12.0F), 3.0F, 7.0F, 0.0F, 2.0F * kPi, white);
            // 270° 扇区：验证角向切割，缺口落在左下（角度 315°）。
            device.draw_arc(NanPoint(10.0F, 35.0F), 3.0F, 6.0F, 0.0F, kPi * 1.5F, white);
            device.end_frame();
            auto* surface = SDL_RenderReadPixels(renderer, nullptr);
            if (!require(surface != nullptr, "read line/arc frame")) {
                return false;
            }
            const auto sample = [&](const float logical_x,
                                    const float logical_y,
                                    Rgba expected,
                                    const char* label) {
                return expect_pixel(
                    surface,
                    device_coordinate(logical_x, scale),
                    device_coordinate(logical_y, scale),
                    expected,
                    label
                );
            };
            // 线段内部 / 两侧外侧（半宽 2，取 4）。
            ok &= sample(15.0F, 10.0F, {255, 255, 255}, "segment interior");
            ok &= sample(15.0F, 14.0F, {0, 0, 0}, "segment outside below");
            ok &= sample(15.0F, 6.0F, {0, 0, 0}, "segment outside above");
            // 斜线：中点在线上，远离处为背景。
            ok &= sample(12.5F, 25.0F, {255, 255, 255}, "diagonal segment interior");
            ok &= sample(8.0F, 15.0F, {0, 0, 0}, "diagonal segment outside");
            if (sdf) {
                // SDF 线段有圆头：端点沿方向内 1.5px 仍是前景，向外 6px 是背景。
                ok &= sample(28.5F, 10.0F, {255, 255, 255}, "segment round cap");
                ok &= sample(36.0F, 10.0F, {0, 0, 0}, "segment past cap");
                // 整环四个方向（0°=+Y 向下、90°=+X、180°=向上、270°=向左），中半径 5。
                for (const auto& offset:
                     {std::pair {0.0F, 5.0F},
                      std::pair {5.0F, 0.0F},
                      std::pair {0.0F, -5.0F},
                      std::pair {-5.0F, 0.0F}})
                {
                    ok &= sample(
                        35.0F + offset.first,
                        12.0F + offset.second,
                        {255, 255, 255},
                        "ring centerline"
                    );
                }
                ok &= sample(35.0F, 12.0F, {0, 0, 0}, "ring hole");
                ok &= sample(35.0F, 20.0F, {0, 0, 0}, "ring outside");
                // 270° 扇区：45° 在扇区内，315° 落在缺口（中半径 4）。
                ok &= sample(
                    10.0F + 4.0F * std::sin(kPi * 0.25F),
                    35.0F + 4.0F * std::cos(kPi * 0.25F),
                    {255, 255, 255},
                    "sector inside"
                );
                ok &= sample(
                    10.0F + 4.0F * std::sin(kPi * 1.75F),
                    35.0F + 4.0F * std::cos(kPi * 1.75F),
                    {0, 0, 0},
                    "sector cut"
                );
                // 平直边的立方滤波 AA：与 thin outline 用例同一套独立预期。
                for (int y = static_cast<int>(std::floor(7.0F * scale));
                     y <= static_cast<int>(std::ceil(13.0F * scale));
                     ++y)
                {
                    const double center = 10.0 * scale;
                    const double distance = std::abs(y + 0.5 - center) - 2.0 * scale;
                    const double t = std::clamp(0.5 - distance, 0.0, 1.0);
                    const int expected = static_cast<int>(std::lround(255 * t * t * (3 - 2 * t)));
                    ok &= expect_pixel(
                        surface,
                        device_coordinate(15.0F, scale),
                        y,
                        {expected, expected, expected},
                        "segment cubic AA"
                    );
                }
            }
            else {
                // CPU 折线回落不保证精确边缘（契约只要求默认实现退化绘制），
                // 因此只验证"画到了"与角度约定，不验证 AA/圆头/整环 seam。
                ok &= sample(15.0F, 10.0F, {255, 255, 255}, "cpu segment interior");
                ok &= sample(15.0F, 14.0F, {0, 0, 0}, "cpu segment outside");
                ok &= sample(12.5F, 25.0F, {255, 255, 255}, "cpu diagonal interior");
                ok &= sample(8.0F, 15.0F, {0, 0, 0}, "cpu diagonal outside");
                // 扇区内部：45° 中径处（避开多边形弦逼近的内外边缘）；缺口：315°。
                ok &= sample(
                    10.0F + 4.5F * std::sin(kPi * 0.25F),
                    35.0F + 4.5F * std::cos(kPi * 0.25F),
                    {255, 255, 255},
                    "cpu sector inside"
                );
                ok &= sample(
                    10.0F + 4.5F * std::sin(kPi * 1.75F),
                    35.0F + 4.5F * std::cos(kPi * 1.75F),
                    {0, 0, 0},
                    "cpu sector cut"
                );
            }
            SDL_DestroySurface(surface);
        }
        SDL_SetRenderScale(renderer, 1, 1);
        if (sdf) {
            // 缓存：两个新参数块各建一次 state；重画必须命中且不重复上传。
            auto cache_device = SdlRenderDevice(*renderer);
            const auto draw_two = [&] {
                cache_device.begin_frame();
                cache_device.clear(black);
                cache_device.draw_line(NanPoint(5.0F, 10.0F), NanPoint(30.0F, 10.0F), 4.0F, white);
                cache_device.draw_arc(NanPoint(10.0F, 35.0F), 3.0F, 6.0F, 0.0F, kPi, white);
                cache_device.end_frame();
            };
            draw_two();
            const auto first = cache_device.sdf_diagnostics();
            ok &= require(first.misses == 2, "line and arc create two parameter states");
            ok &= require(first.binds == 2, "line and arc bind once each");
            draw_two();
            const auto second = cache_device.sdf_diagnostics();
            ok &= require(second.misses == 2, "redraw creates no new states");
            ok &= require(second.hits == 2, "redraw hits both cached states");
            ok &= require(second.binds == 4, "redraw binds once per primitive");
        }
        return ok;
    }

    /// 软阴影与「圆 ∩ 圆角矩形」裁剪。SDF 路径验证解析覆盖率与圆角裁剪；CPU 路径验证
    /// 能力回退（方角裁剪 / 硬边阴影）以及两个 capability 查询与渲染路径一致。
    auto check_shadow_clip(SDL_Renderer* renderer, const bool sdf) -> bool {
        using nandina::foundation::NanColor;
        using nandina::foundation::NanPoint;
        using nandina::foundation::NanRect;
        using nandina::render::SdlRenderDevice;
        const auto white = NanColor::from_hex(0xFFFFFF);
        const auto black = NanColor::from_hex(0x000000);
        const auto device_coordinate = [](const float logical, const float scale) {
            return static_cast<int>(std::lround(logical * scale));
        };
        const auto smoothstep = [](const double edge0, const double edge1, const double value) {
            const double t = std::clamp((value - edge0) / (edge1 - edge0), 0.0, 1.0);
            return t * t * (3.0 - 2.0 * t);
        };
        const auto shadow_rect = NanRect::from_ltrb(10.0F, 10.0F, 30.0F, 30.0F);
        const auto clip_rect = NanRect::from_ltrb(10.0F, 10.0F, 40.0F, 40.0F);
        bool ok = true;
        auto device = SdlRenderDevice(*renderer);
        ok &= require(
            device.supports_soft_shadows() == sdf,
            "soft shadow capability reports the active path"
        );
        ok &= require(
            device.supports_rounded_clip() == sdf,
            "rounded clip capability reports the active path"
        );
        const auto read_frame = [&](SdlRenderDevice& target, const auto& draw) -> SDL_Surface* {
            target.begin_frame();
            target.clear(black);
            draw(target);
            target.end_frame();
            return SDL_RenderReadPixels(renderer, nullptr);
        };
        for (const float scale: {1.0F, 1.25F, 1.5F}) {
            SDL_SetRenderScale(renderer, scale, scale);
            const auto sample = [&](SDL_Surface* surface,
                                    const float logical_x,
                                    const float logical_y,
                                    Rgba expected,
                                    const char* label) {
                return expect_pixel(
                    surface,
                    device_coordinate(logical_x, scale),
                    device_coordinate(logical_y, scale),
                    expected,
                    label
                );
            };
            // 帧 A：只有软阴影 —— 内部不透明，spread 之外回到背景，中间按解析覆盖率衰减。
            if (auto* surface = read_frame(
                    device,
                    [&](SdlRenderDevice& target) {
                        target.draw_rounded_rect_shadow(shadow_rect, 6.0F, 8.0F, white);
                    }
                );
                require(surface != nullptr, "read shadow frame"))
            {
                ok &= sample(surface, 20.0F, 20.0F, {255, 255, 255}, "shadow interior");
                ok &= sample(surface, 20.0F, 42.0F, {0, 0, 0}, "shadow past spread");
                if (sdf) {
                    for (const float logical_y: {32.0F, 34.0F, 36.0F}) {
                        const int row = device_coordinate(logical_y, scale);
                        const double distance =
                            (static_cast<double>(row) + 0.5) - 30.0 * static_cast<double>(scale);
                        const double coverage = 1.0 - smoothstep(0.0, 8.0 * scale, distance);
                        const auto value = static_cast<int>(std::lround(255.0 * coverage));
                        ok &= sample(
                            surface,
                            20.0F,
                            logical_y,
                            {value, value, value},
                            "shadow soft band"
                        );
                    }
                }
                SDL_DestroySurface(surface);
            }
            // 帧 B：大圆 ∩ 圆角矩形 —— 矩形外与圆角外都应被裁掉。
            if (auto* surface = read_frame(
                    device,
                    [&](SdlRenderDevice& target) {
                        target.draw_circle_clipped_rounded_rect(
                            NanPoint(25.0F, 25.0F),
                            30.0F,
                            clip_rect,
                            8.0F,
                            white
                        );
                    }
                );
                require(surface != nullptr, "read clipped circle frame"))
            {
                ok &= sample(surface, 25.0F, 25.0F, {255, 255, 255}, "clip interior");
                ok &= sample(surface, 25.0F, 12.0F, {255, 255, 255}, "clip rect edge interior");
                ok &= sample(surface, 25.0F, 44.0F, {0, 0, 0}, "rect clip cuts circle");
                if (sdf) {
                    ok &= sample(surface, 38.0F, 38.0F, {0, 0, 0}, "rounded corner cuts circle");
                }
                else {
                    // CPU 回退：矩形裁剪 + 圆，圆角处退化为方角（能力差异，非等价实现）。
                    ok &=
                        sample(surface, 38.0F, 38.0F, {255, 255, 255}, "cpu square clip fallback");
                }
                SDL_DestroySurface(surface);
            }
            // 帧 C：小圆在矩形内部 —— 验证圆本身被裁剪（而非只裁矩形）。
            if (auto* surface = read_frame(
                    device,
                    [&](SdlRenderDevice& target) {
                        target.draw_circle_clipped_rounded_rect(
                            NanPoint(12.0F, 12.0F),
                            10.0F,
                            NanRect::from_ltrb(5.0F, 5.0F, 45.0F, 45.0F),
                            6.0F,
                            white
                        );
                    }
                );
                require(surface != nullptr, "read small clipped circle frame"))
            {
                ok &= sample(surface, 12.0F, 12.0F, {255, 255, 255}, "small circle interior");
                ok &= sample(surface, 25.0F, 25.0F, {0, 0, 0}, "circle edge cuts fill");
                SDL_DestroySurface(surface);
            }
        }
        SDL_SetRenderScale(renderer, 1, 1);
        if (sdf) {
            // 两个新参数块各建一次 state；重画必须命中且不重复上传。
            auto cache_device = SdlRenderDevice(*renderer);
            const auto draw_pair = [&] {
                cache_device.begin_frame();
                cache_device.clear(black);
                cache_device.draw_rounded_rect_shadow(shadow_rect, 6.0F, 8.0F, white);
                cache_device.draw_circle_clipped_rounded_rect(
                    NanPoint(25.0F, 25.0F),
                    30.0F,
                    clip_rect,
                    8.0F,
                    white
                );
                cache_device.end_frame();
            };
            draw_pair();
            const auto first = cache_device.sdf_diagnostics();
            ok &= require(first.misses == 2, "shadow and clip create two parameter states");
            ok &= require(first.binds == 2, "shadow and clip bind once each");
            draw_pair();
            const auto second = cache_device.sdf_diagnostics();
            ok &= require(second.misses == 2, "redraw creates no new states");
            ok &= require(second.hits == 2, "redraw hits both cached states");
            ok &= require(second.binds == 4, "redraw binds once per primitive");
        }
        return ok;
    }

    auto check_antialiasing(SDL_Renderer* renderer) -> bool {
        using nandina::foundation::NanPoint;
        using nandina::foundation::NanRect;
        nandina::render::SdlRenderDevice device(*renderer);
        const auto white = nandina::foundation::NanColor::from_hex(0xFFFFFF);
        const auto black = nandina::foundation::NanColor::from_hex(0x000000);
        bool ok = true;
        for (const float scale: {1.0F, 1.25F, 1.5F}) {
            SDL_SetRenderScale(renderer, scale, scale);
            for (const float thickness: {0.75F, 1.0F, 1.25F}) {
                device.begin_frame();
                device.clear(black);
                device.draw_rounded_rect_outline(
                    NanRect::from_ltrb(20.25F, 20.25F, 60.25F, 50.25F),
                    2,
                    thickness,
                    white
                );
                device.end_frame();
                auto* surface = SDL_RenderReadPixels(renderer, nullptr);
                ok &= require(surface != nullptr, "read thin outline AA");
                if (surface != nullptr) {
                    // At the middle of a horizontal edge the signed-distance derivative is 1.
                    // The contract's cubic filter is independently evaluated at pixel centers.
                    for (int y = static_cast<int>(19 * scale); y < static_cast<int>(24 * scale);
                         ++y)
                    {
                        // Outline outer bounds snap to logical integer pixels by contract.
                        const double center = (20.0 + thickness / 2.0) * scale;
                        const double distance =
                            std::abs(y + 0.5 - center) - thickness * scale / 2.0;
                        const double t = std::clamp(0.5 - distance, 0.0, 1.0);
                        const int expected =
                            static_cast<int>(std::lround(255 * t * t * (3 - 2 * t)));
                        ok &= expect_pixel(
                            surface,
                            static_cast<int>(40 * scale),
                            y,
                            {expected, expected, expected},
                            "thin outline cubic AA"
                        );
                    }
                    SDL_DestroySurface(surface);
                }
            }
            for (const float radius: {2.0F, 4.0F}) {
                device.begin_frame();
                device.clear(black);
                device.draw_circle(NanPoint(30.25F, 30.25F), radius, white);
                device.end_frame();
                auto* surface = SDL_RenderReadPixels(renderer, nullptr);
                ok &= require(surface != nullptr, "read small circle AA");
                int maximum = 0;
                double sum = 0;
                int edge_count = 0;
                if (surface != nullptr) {
                    const double center = 30.25 * scale;
                    const double physical_radius = radius * scale;
                    for (int y = static_cast<int>(center - physical_radius - 2);
                         y <= center + physical_radius + 2;
                         ++y)
                    {
                        for (int x = static_cast<int>(center - physical_radius - 2);
                             x <= center + physical_radius + 2;
                             ++x)
                        {
                            int inside = 0;
                            // Independent 64x64 area integration, not shader distance/fwidth.
                            for (int sy = 0; sy < 64; ++sy) {
                                for (int sx = 0; sx < 64; ++sx) {
                                    const double dx = x + (sx + 0.5) / 64 - center;
                                    const double dy = y + (sy + 0.5) / 64 - center;
                                    inside +=
                                        dx * dx + dy * dy <= physical_radius * physical_radius;
                                }
                            }
                            const int expected =
                                static_cast<int>(std::lround(255.0 * inside / 4096));
                            const auto observed = pixel(surface, x, y);
                            const int error = std::max(
                                {std::abs(observed.red - expected),
                                 std::abs(observed.green - expected),
                                 std::abs(observed.blue - expected)}
                            );
                            maximum = std::max(maximum, error);
                            if ((expected > 0 && expected < 255)
                                || (observed.red > 0 && observed.red < 255))
                            {
                                sum += error;
                                ++edge_count;
                            }
                        }
                    }
                    // Cubic L1 derivative AA is not exact box coverage. Bound local errors,
                    // never dilute them by averaging the full background image.
                    ok &= require(edge_count > 0, "small circle contains AA edge pixels");
                    ok &=
                        require(maximum <= 64, "circle area-reference maximum error <= 25 percent");
                    ok &= require(
                        edge_count > 0 && sum / edge_count <= 24,
                        "circle area-reference edge MAE <= 9.5 percent"
                    );
                    std::printf(
                        "circle AA scale=%.2f radius=%.1f max=%d edge_mae=%.3f edges=%d\n",
                        scale,
                        radius,
                        maximum,
                        edge_count ? sum / edge_count : 0,
                        edge_count
                    );
                    SDL_DestroySurface(surface);
                }
            }
        }
        SDL_SetRenderScale(renderer, 1, 1);
        return ok;
    }
} // namespace

auto main(int argc, char** argv) -> int {
    const bool require_gpu = argc > 1 && std::string(argv[1]) == "--require-gpu";
    std::string expect_format;
    for (int index = 1; index < argc; ++index) {
        if (std::string(argv[index]) == "--expect-format" && index + 1 < argc) {
            expect_format = argv[index + 1];
        }
    }
    // 外部环境变量若禁用 SDF，整套 SDF 断言都会红；这通常是上一项人工检查
    // （NANDINA_SDL_SDF=off，用于对照 CPU 路径）遗留在同一个终端里。
    // 直接给出可操作原因，而不是几十条难以定位的像素失败。
    if (const char* override = SDL_getenv("NANDINA_SDL_SDF"); override != nullptr) {
        const std::string_view value {override};
        if (value == "off" || value == "0" || value == "false") {
            std::fprintf(
                stderr,
                "FAIL: NANDINA_SDL_SDF=%s disables the SDF path; unset it before running the "
                "device acceptance test\n",
                override
            );
            return 1;
        }
    }
    // 环境变量存在不等于显示可用：工具会话可能残留失效的 DISPLAY，或未把
    // compositor socket 暴露给本进程。以 SDL_Init 的实际结果为准；无可用显示
    // 服务器时按平台契约记录为跳过（77），只有 --require-gpu 才视为错误。
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(
            stderr,
            "SKIP: no usable desktop display (SDL_Init(SDL_INIT_VIDEO): %s)\n",
            SDL_GetError()
        );
        return require_gpu ? 1 : 77;
    }
    // 每个平台用驱动对应的着色器产物：Windows/D3D12→DXIL，macOS/Metal→MSL，Linux→SPIR-V。
#if defined(_WIN32)
    constexpr auto kGpuShaderFormat = SDL_GPU_SHADERFORMAT_DXIL;
    constexpr const char* kGpuDriver = nullptr; // 由 shader format 决定后端（DXIL→direct3d12）
    constexpr const char* kExpectedArtifact = "dxil";
#elif defined(__APPLE__)
    constexpr auto kGpuShaderFormat = SDL_GPU_SHADERFORMAT_METAL;
    constexpr const char* kGpuDriver = nullptr;
    constexpr const char* kExpectedArtifact = "msl";
#else
    constexpr auto kGpuShaderFormat = SDL_GPU_SHADERFORMAT_SPIRV;
    constexpr const char* kGpuDriver = nullptr;
    constexpr const char* kExpectedArtifact = "spirv";
#endif
    auto* gpu = SDL_CreateGPUDevice(kGpuShaderFormat, false, kGpuDriver);
    if (gpu == nullptr) {
        std::printf("SKIP: no GPU device (%s)\n", SDL_GetError());
    }
    auto* window = SDL_CreateWindow("nandina sdf device", kWidth, kHeight, SDL_WINDOW_HIDDEN);
    if (window == nullptr && gpu != nullptr) {
        std::printf("SKIP: cannot create window (%s)\n", SDL_GetError());
    }
    auto* renderer =
        gpu != nullptr && window != nullptr ? SDL_CreateGPURenderer(gpu, window) : nullptr;
    if (renderer == nullptr) {
        std::printf(
            "SKIP: no GPU renderer available (driver=%s, %s)\n",
            gpu != nullptr ? SDL_GetGPUDeviceDriver(gpu) : "none",
            SDL_GetError()
        );
        if (window != nullptr) {
            SDL_DestroyWindow(window);
        }
        if (gpu != nullptr) {
            SDL_DestroyGPUDevice(gpu);
        }
        SDL_Quit();
        return require_gpu ? 1 : 77;
    }

    const Scene scene {
        .background = nandina::foundation::NanColor::from_hex(0x203040),
        .fill = nandina::foundation::NanColor::from_hex(0xCC3319, 0.6F),
        .outline = nandina::foundation::NanColor::from_hex(0x1ACC33),
        .circle = nandina::foundation::NanColor::from_hex(0x334DE6, 0.7F),
        .fill_bounds = nandina::foundation::NanRect::from_ltrb(20.0F, 20.0F, 120.0F, 90.0F),
        .outline_bounds = nandina::foundation::NanRect::from_ltrb(140.0F, 20.0F, 210.0F, 80.0F),
        .circle_center = nandina::foundation::NanPoint(70.0F, 120.0F),
        .circle_radius = 24.0F,
    };

    bool ok = true;
    ok &= check_coordinates(renderer, true);
    auto* software_window = SDL_CreateWindow("nandina software coordinates", kWidth, kHeight, 0);
    ok &= require(software_window != nullptr, "create software window");
    if (software_window != nullptr) {
        auto* software_renderer = SDL_CreateRenderer(software_window, "software");
        ok &= require(software_renderer != nullptr, "create window software renderer");
        if (software_renderer != nullptr) {
            ok &= check_coordinates(software_renderer, false);
            SDL_DestroyRenderer(software_renderer);
        }
        SDL_DestroyWindow(software_window);
    }
    auto* target = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_TARGET,
        kWidth,
        kHeight
    );
    ok &= require(target != nullptr, "create render target");
    if (target != nullptr) {
        SDL_SetRenderTarget(renderer, target);
        ok &= check_coordinates(renderer, true);
        ok &= check_font_interleave(renderer);
        ok &= check_antialiasing(renderer);
        ok &= check_line_arc(renderer, true);
        ok &= check_shadow_clip(renderer, true);
        {
            nandina::render::SdlRenderDevice device(*renderer);
            if (!require(device.analytic_antialiasing(), "GPU renderer must use the SDF path")) {
                std::fprintf(
                    stderr,
                    "reason: %s\n",
                    std::string(device.sdf_unavailable_reason()).c_str()
                );
                return 1;
            }
            draw_scene(device, scene);
            ok &= check_straight_edge_area(renderer);
            const auto first = device.sdf_diagnostics();
            ok &= require(
                device.sdf_shader_format() == kExpectedArtifact,
                "the device selects the artifact for this platform's GPU driver"
            );
            if (!expect_format.empty()) {
                ok &= require(
                    device.sdf_shader_format() == expect_format,
                    "--expect-format must match the artifact selected for this GPU driver"
                );
            }
            ok &= require(first.misses == 3, "frame 1 creates three parameter states");
            ok &= require(first.hits == 0, "frame 1 has no cache hits");
            ok &= require(first.cached == 3, "cache keeps the three states");
            ok &= require(first.binds == 3, "frame 1 binds once per parameter block");
            auto* surface = SDL_RenderReadPixels(renderer, nullptr);
            if (require(surface != nullptr, "read SDF frame")) {
                ok &= check_pixels(surface, scene, "sdf");
                SDL_DestroySurface(surface);
            }
            // §6.8：真实 GPU framebuffer 读回与共享合成器的对应核对。
            ok &= check_composite_readback(renderer);
            // 第二帧：同样的几何必须全部命中缓存，只有绑定次数增长。
            draw_scene(device, scene);
            const auto second = device.sdf_diagnostics();
            ok &= require(second.misses == first.misses, "frame 2 must not create new states");
            ok &= require(second.hits == 3, "frame 2 hits the cache three times");
            ok &= require(second.binds == 6, "frame 2 binds once per block");
            // 契约要的是"每帧状态切换次数"：逐帧绑定 + 解绑，不能只看累计值。
            ok &= require(second.frame_binds == 3, "frame 2 reports three binds");
            ok &= require(second.frame_unbinds == 1, "frame 2 reports the end-frame unbind");

            // viewport shifts fragment coordinates, including fractional render scales.
            for (const float scale: {1.0F, 1.25F, 1.5F}) {
                device.begin_frame();
                device.clear(scene.background);
                SDL_SetRenderScale(renderer, scale, scale);
                const SDL_Rect viewport {13, 9, 120, 90};
                SDL_SetRenderViewport(renderer, &viewport);
                device.draw_rect(nandina::foundation::NanRect(10, 10, 40, 40), scene.outline);
                device.end_frame();
                SDL_SetRenderViewport(renderer, nullptr);
                auto* shifted = SDL_RenderReadPixels(renderer, nullptr);
                ok &= require(shifted != nullptr, "read viewport frame");
                if (shifted != nullptr) {
                    ok &= expect_pixel(
                        shifted,
                        static_cast<int>(48 * scale),
                        static_cast<int>(44 * scale),
                        to_rgba(scene.outline),
                        "viewport offset"
                    );
                    SDL_DestroySurface(shifted);
                }
            }
            SDL_SetRenderScale(renderer, 1, 1);
            SDL_SetRenderLogicalPresentation(
                renderer,
                120,
                100,
                SDL_LOGICAL_PRESENTATION_LETTERBOX
            );
            device.begin_frame();
            device.clear(scene.background);
            device.draw_rect(nandina::foundation::NanRect(10, 10, 40, 40), scene.outline);
            device.end_frame();
            SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
            auto* logical = SDL_RenderReadPixels(renderer, nullptr);
            ok &= require(logical != nullptr, "read logical presentation");
            if (logical != nullptr) {
                ok &= expect_pixel(
                    logical,
                    80,
                    55,
                    to_rgba(scene.outline),
                    "logical scale and letterbox"
                );
                SDL_DestroySurface(logical);
            }
            SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
            device.begin_frame();
            device.clear(scene.background);
            device.draw_rect(nandina::foundation::NanRect(10, 10, 20, 20), scene.fill);
            SDL_SetRenderScale(renderer, 2, 1);
            ok &= require(!device.analytic_antialiasing(), "nonuniform scale reports CPU quality");
            device.draw_rect(nandina::foundation::NanRect(60, 60, 80, 80), scene.outline);
            device.end_frame();
            SDL_SetRenderScale(renderer, 1, 1);
            auto* fallback = SDL_RenderReadPixels(renderer, nullptr);
            ok &= require(fallback != nullptr, "read nonuniform fallback");
            if (fallback != nullptr) {
                ok &= expect_pixel(
                    fallback,
                    130,
                    70,
                    to_rgba(scene.outline),
                    "fallback restores state"
                );
                SDL_DestroySurface(fallback);
            }

            device.begin_frame();
            device.clear(scene.background);
            for (int index = 0; index < 300; ++index) {
                device.draw_rect(
                    nandina::foundation::NanRect(10, 10, 20 + index * 0.01F, 20),
                    scene.outline
                );
            }
            device.end_frame();
            ok &= require(device.sdf_diagnostics().cached == 256, "GPU cache remains bounded");
            SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
            const SDL_FRect native_rect {120, 100, 30, 30};
            SDL_RenderFillRect(renderer, &native_rect);
            auto* native = SDL_RenderReadPixels(renderer, nullptr);
            ok &= require(native != nullptr, "read native draw after frame");
            if (native != nullptr) {
                ok &= expect_pixel(native, 130, 110, {255, 0, 0, 255}, "end frame restores state");
                ok &= expect_pixel(native, 15, 15, to_rgba(scene.outline), "evicted queued states");
                SDL_DestroySurface(native);
            }
        }
        // 纹理（字形图集与图片都走 draw_texture_region）与 SDF 交错：纹理之后再画 SDF，
        // 必须重新绑定自定义 state，且纹理本身不能被污染。
        {
            static constexpr std::array<std::uint8_t, 16> alpha {
                255,
                255,
                255,
                255,
                255,
                255,
                255,
                255,
                0,
                0,
                0,
                0,
                0,
                0,
                0,
                0,
            };
            nandina::render::SdlRenderDevice device(*renderer);
            device.begin_frame();
            device.clear(scene.background);
            device.draw_rect(
                nandina::foundation::NanRect::from_ltrb(10, 10, 40, 40),
                scene.outline
            );
            const auto texture = device.create_alpha_texture(4, 4, alpha);
            ok &= require(texture.value != 0, "create alpha texture");
            device.draw_texture_region(
                texture,
                nandina::foundation::NanRect(0, 0, 4, 4),
                nandina::foundation::NanRect::from_ltrb(80, 20, 88, 28),
                nandina::foundation::NanColor::from_hex(0xFFFFFF)
            );
            device.draw_rounded_rect(
                nandina::foundation::NanRect::from_ltrb(120, 60, 160, 100),
                8,
                scene.fill
            );
            device.end_frame();
            auto* surface = SDL_RenderReadPixels(renderer, nullptr);
            ok &= require(surface != nullptr, "read texture interleave");
            if (surface != nullptr) {
                // 8px 的目标对应 4 个 texel（每 texel 2px）：row 0/1 = 255，row 2/3 = 0。
                ok &= expect_pixel(surface, 84, 21, {255, 255, 255, 255}, "texture after SDF");
                ok &= expect_pixel(surface, 84, 27, to_rgba(scene.background), "texture mask zero");
                ok &= expect_pixel(surface, 25, 20, to_rgba(scene.outline), "SDF before texture");
                ok &= expect_pixel(
                    surface,
                    140,
                    80,
                    over(to_rgba(scene.background), to_rgba(scene.fill)),
                    "SDF after texture"
                );
                SDL_DestroySurface(surface);
            }
            device.destroy_texture(texture);
        }

        // 驱动逃生舱：显式禁用 SDF 后能力查询如实为 false，CPU 几何仍然正确。
        {
            SDL_setenv_unsafe("NANDINA_SDL_SDF", "off", 1);
            nandina::render::SdlRenderDevice device(*renderer);
            ok &= require(!device.analytic_antialiasing(), "escape switch disables SDF");
            ok &= require(device.sdf_shader_format().empty(), "escape switch has no shader format");
            ok &=
                require(!device.sdf_unavailable_reason().empty(), "escape switch reports a reason");
            device.begin_frame();
            device.clear(scene.background);
            device.draw_rect(
                nandina::foundation::NanRect::from_ltrb(30, 30, 70, 60),
                scene.outline
            );
            device.end_frame();
            auto* surface = SDL_RenderReadPixels(renderer, nullptr);
            ok &= require(surface != nullptr, "read escape frame");
            if (surface != nullptr) {
                ok &= expect_pixel(surface, 50, 45, to_rgba(scene.outline), "escape CPU pixels");
                SDL_DestroySurface(surface);
            }
            SDL_setenv_unsafe("NANDINA_SDL_SDF", "", 1);
        }

        // 运行期失败注入：第三次 state 创建失败后，本设备的 SDF 路径停用，该图元由 CPU 画出。
        {
            SDL_setenv_unsafe("NANDINA_SDL_SDF_TEST_FAIL_AFTER", "2", 1);
            nandina::render::SdlRenderDevice device(*renderer);
            device.begin_frame();
            device.clear(scene.background);
            device.draw_rect(nandina::foundation::NanRect(10, 10, 20, 20), scene.outline);
            device.draw_rect(
                nandina::foundation::NanRect::from_ltrb(40, 10, 60, 30),
                scene.outline
            );
            device.draw_rect(
                nandina::foundation::NanRect::from_ltrb(70, 10, 90, 30),
                scene.outline
            );
            device.end_frame();
            ok &= require(!device.analytic_antialiasing(), "injected failure disables SDF");
            ok &= require(
                device.sdf_shader_format().empty(),
                "injected failure has no shader format"
            );
            ok &= require(
                device.sdf_unavailable_reason().find("injected") != std::string_view::npos,
                "injected failure is reported"
            );
            auto* surface = SDL_RenderReadPixels(renderer, nullptr);
            ok &= require(surface != nullptr, "read injected failure frame");
            if (surface != nullptr) {
                ok &= expect_pixel(
                    surface,
                    80,
                    20,
                    to_rgba(scene.outline),
                    "failed draw falls back to CPU"
                );
                SDL_DestroySurface(surface);
            }
            SDL_setenv_unsafe("NANDINA_SDL_SDF_TEST_FAIL_AFTER", "0", 1);
        }

        SDL_SetRenderTarget(renderer, nullptr);
        ok &= check_default_target_readback(renderer);
        SDL_DestroyTexture(target);
    }

    // CPU 几何路径：同一几何在软件 renderer 上渲染，作为 SDF 路径的对照。
    auto* cpu_surface = SDL_CreateSurface(kWidth, kHeight, SDL_PIXELFORMAT_RGBA32);
    ok &= require(cpu_surface != nullptr, "create CPU surface");
    if (cpu_surface != nullptr) {
        auto* cpu_renderer = SDL_CreateSoftwareRenderer(cpu_surface);
        ok &= require(cpu_renderer != nullptr, "create software renderer");
        if (cpu_renderer != nullptr) {
            ok &= check_coordinates(cpu_renderer, false);
            ok &= check_line_arc(cpu_renderer, false);
            ok &= check_shadow_clip(cpu_renderer, false);
            nandina::render::SdlRenderDevice device(*cpu_renderer);
            ok &=
                require(!device.analytic_antialiasing(), "software renderer must fall back to CPU");
            ok &= require(!device.sdf_unavailable_reason().empty(), "fallback reason reported");
            draw_scene(device, scene);
            // 软件 renderer 绘入内部 backbuffer：用 RenderReadPixels 读回，而不是直接读传入的 surface
            // （实测：未 present 前 surface 仍是全零）。
            auto* cpu_read = SDL_RenderReadPixels(cpu_renderer, nullptr);
            ok &= require(cpu_read != nullptr, "read CPU frame");
            if (cpu_read != nullptr) {
                ok &= check_pixels(cpu_read, scene, "cpu");
                SDL_DestroySurface(cpu_read);
            }
            SDL_DestroyRenderer(cpu_renderer);
        }
        SDL_DestroySurface(cpu_surface);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_DestroyGPUDevice(gpu);
    SDL_Quit();
    if (!ok) {
        return 1;
    }
    std::printf(
        "SDF device pixels, viewport scales, fallback, frame restore and eviction passed\n"
    );
    return 0;
}
