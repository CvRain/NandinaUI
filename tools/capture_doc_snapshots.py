#!/usr/bin/env python3
"""批量采集组件文档预览图（调用 nandina_doc_snapshots 并将 BMP 转为紧凑 PNG）。

用法示例：
    python3 tools/capture_doc_snapshots.py --build-dir buildDir
    python3 tools/capture_doc_snapshots.py --build-dir buildDir --scene button --appearance both
    python3 tools/capture_doc_snapshots.py --build-dir buildDir --renderer sdl2d --scale 2

默认输出到 docs/components/images/<id>_light.png 与 <id>_dark.png。
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import golden_image  # noqa: E402


def convert_bmp_to_png(bmp_path: pathlib.Path, png_path: pathlib.Path) -> None:
    """优先使用 Pillow 优化压缩 PNG；未安装时回退到零依赖 golden_image。"""
    png_path.parent.mkdir(parents=True, exist_ok=True)
    try:
        from PIL import Image as PilImage  # type: ignore

        with PilImage.open(bmp_path) as image:
            image.convert("RGB").save(png_path, format="PNG", optimize=True, compress_level=9)
        return
    except ImportError:
        pass
    image = golden_image.read_bmp(str(bmp_path))
    golden_image.write_png(str(png_path), image)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--build-dir",
        type=pathlib.Path,
        default=ROOT / "buildDir",
        help="已启用 -Ddoc_snapshots=true 的 Meson 构建目录",
    )
    parser.add_argument(
        "--binary",
        type=pathlib.Path,
        default=None,
        help="直接指定 nandina_doc_snapshots 可执行文件路径",
    )
    parser.add_argument(
        "--out",
        type=pathlib.Path,
        default=ROOT / "docs/components/images",
        help="PNG 输出目录（默认 docs/components/images）",
    )
    parser.add_argument("--scene", default=None, help="只采集单个场景 ID（默认全量）")
    parser.add_argument(
        "--appearance",
        choices=("light", "dark", "both"),
        default="both",
        help="采集外观（默认 both）",
    )
    parser.add_argument("--scale", type=float, default=2.0, help="像素密度倍率（默认 2.0）")
    parser.add_argument(
        "--renderer",
        choices=("auto", "gpu", "sdl2d"),
        default="auto",
        help="离屏渲染后端（默认 auto：优先 GPU SDF，回落软件 2D）",
    )
    parser.add_argument("--theme-family", default="default", help="主题族（默认 default）")
    parser.add_argument(
        "--font-policy",
        choices=("system", "legacy"),
        default="system",
        help="字体策略（默认 system）",
    )
    args = parser.parse_args()

    binary = args.binary
    if binary is None:
        exe_name = "nandina_doc_snapshots.exe" if sys.platform == "win32" else "nandina_doc_snapshots"
        binary = args.build_dir / "probe/doc_snapshots" / exe_name
    if not binary.is_file():
        print(
            f"ERROR: 未找到可执行文件 {binary}\n"
            f"请先配置并编译：\n"
            f"  meson configure {args.build_dir} -Ddoc_snapshots=true\n"
            f"  meson compile -C {args.build_dir} nandina_doc_snapshots",
            file=sys.stderr,
        )
        return 1

    with tempfile.TemporaryDirectory(prefix="nandina-doc-shots-") as tmp:
        tmp_dir = pathlib.Path(tmp)
        cmd = [
            str(binary),
            "--out",
            str(tmp_dir),
            "--appearance",
            args.appearance,
            "--scale",
            str(args.scale),
            "--renderer",
            args.renderer,
            "--theme-family",
            args.theme_family,
            "--font-policy",
            args.font_policy,
        ]
        if args.scene:
            cmd += ["--capture", args.scene]
        else:
            cmd += ["--capture-all"]

        subprocess.run(cmd, check=True)

        bmps = sorted(tmp_dir.glob("*.bmp"))
        if not bmps:
            print("ERROR: 未生成任何 BMP 文件", file=sys.stderr)
            return 1

        total_bytes = 0
        for bmp in bmps:
            png = args.out / (bmp.stem + ".png")
            convert_bmp_to_png(bmp, png)
            size = png.stat().st_size
            total_bytes += size
            print(f"  -> {png.relative_to(ROOT)} ({size / 1024.0:.1f} KiB)")

        print(f"完成：共导出 {len(bmps)} 张 PNG，总计 {total_bytes / 1024.0:.1f} KiB。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
