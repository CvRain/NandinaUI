"""golden 清单与 Stage 2 showcase 页面注册表完整性检查。

验证四件事：
1. manifest 自身可信（文件存在、sha256 与尺寸匹配、状态合法、无重复条目）；
2. manifest 中每个 `entry.page` 必须登记在 `showcase/pages.toml` 中，杜绝指向已删页面的幽灵条目；
3. `showcase/pages.toml` 与 C++ `showcase/page_registry.cpp` 的页面顺序/键、标题、路由、导航分组、legacy/golden/deterministic/needs_assets 标志与 components 映射逐项一致；
4. `showcase/component_catalog.hpp` 中的全部公开组件都被至少一个非 legacy 页面覆盖，且无未知组件名。
"""

import hashlib
import pathlib
import re
import struct
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "tests/golden/backend/manifest.toml"
PAGES_MANIFEST = ROOT / "showcase/pages.toml"
CATALOG_HEADER = ROOT / "showcase/component_catalog.hpp"
PAGE_REGISTRY_CPP = ROOT / "showcase/page_registry.cpp"
VALID_STATUS = {"candidate", "approved"}
VALID_PLATFORMS = {"linux", "windows", "macos"}


def parse_catalog_component_ids(path: pathlib.Path) -> list[str]:
    text = path.read_text(encoding="utf-8")
    match = re.search(r"enum\s+class\s+ComponentId\s*\{([^}]*)\};", text, re.S)
    if not match:
        raise RuntimeError(f"cannot locate ComponentId enum in {path}")
    ids: list[str] = []
    for raw_line in match.group(1).splitlines():
        line = raw_line.split("//", 1)[0].strip().rstrip(",")
        if not line or line == "count":
            continue
        ids.append(line)
    return ids


def parse_registry_descriptors(path: pathlib.Path) -> list[tuple[str, dict[str, object]]]:
    """Parse the hand-written C++ descriptor table for metadata parity.

    `pages.toml` is the machine-readable manifest; `page_registry.cpp` is the
    runtime table.  Both are hand-written in S2-B, so validating only the key
    set is not enough: titles, routes, navigation groups, golden flags and the
    component mapping can drift independently while key/coverage checks still
    pass.  Keep this parser deliberately narrow and fail loudly if the registry
    shape changes; that is preferable to silently losing the parity gate.
    """
    text = path.read_text(encoding="utf-8")

    arrays: dict[str, list[str]] = {}
    for match in re.finditer(
        r"constexpr\s+std::array\s+(k\w+)\s*=\s*\{(.*?)\n\s*\};", text, re.S
    ):
        arrays[match.group(1)] = re.findall(r"ComponentId::([a-z_]+)", match.group(2))

    starts = [match.start() for match in re.finditer(r"\.id = PageId::", text)]
    descriptors: list[tuple[str, dict[str, object]]] = []
    for index, start in enumerate(starts):
        end = starts[index + 1] if index + 1 < len(starts) else text.index("\n        }};", start)
        body = text[start:end]
        key_match = re.search(r'\.key = "([^"]+)"', body)
        if key_match is None:
            raise RuntimeError(f"cannot parse page key in {path}")
        fields: dict[str, object] = {}
        for name in ("route_address", "title", "english_title", "nav_group"):
            match = re.search(r'\.' + name + r' = "([^"]*)"', body)
            if match is None:
                raise RuntimeError(f"cannot parse {name} for page '{key_match.group(1)}'")
            fields[name] = match.group(1)
        for name in ("legacy", "golden", "deterministic", "needs_assets"):
            fields[name] = re.search(r"\.(" + name + r") = true", body) is not None
        components_match = re.search(r"\.components = (k\w+|\{\})", body)
        if components_match is None:
            raise RuntimeError(f"cannot parse components for page '{key_match.group(1)}'")
        components_name = components_match.group(1)
        fields["components"] = (
            [] if components_name == "{}" else arrays.get(components_name, [])
        )
        if components_name != "{}" and components_name not in arrays:
            raise RuntimeError(
                f"unknown component array '{components_name}' for page '{key_match.group(1)}'"
            )
        descriptors.append((key_match.group(1), fields))
    return descriptors


def validate_pages_manifest(problems: list[str]) -> set[str]:
    if not PAGES_MANIFEST.is_file():
        problems.append(f"missing showcase page manifest: {PAGES_MANIFEST}")
        return set()
    data = tomllib.loads(PAGES_MANIFEST.read_text(encoding="utf-8"))
    pages = data.get("pages", [])
    if not pages:
        problems.append("showcase/pages.toml has no [[pages]] entries")
        return set()

    catalog_ids = parse_catalog_component_ids(CATALOG_HEADER)
    catalog_set = set(catalog_ids)
    covered_components: set[str] = set()
    page_keys: set[str] = set()
    toml_key_list: list[str] = []

    for page in pages:
        key = str(page.get("key", ""))
        if not key:
            problems.append("showcase/pages.toml has page with empty key")
            continue
        if key in page_keys:
            problems.append(f"showcase/pages.toml duplicate page key: {key}")
        page_keys.add(key)
        toml_key_list.append(key)

        is_legacy = bool(page.get("legacy", False))
        for comp in page.get("components", []):
            if comp not in catalog_set:
                problems.append(
                    f"showcase/pages.toml page '{key}' references unknown ComponentId '{comp}'"
                )
            elif not is_legacy:
                covered_components.add(comp)

    missing_components = [comp for comp in catalog_ids if comp not in covered_components]
    if missing_components:
        problems.append(
            "showcase/pages.toml non-legacy pages do not cover all ComponentId entries: "
            + ", ".join(missing_components)
        )

    if PAGE_REGISTRY_CPP.is_file():
        try:
            descriptors = parse_registry_descriptors(PAGE_REGISTRY_CPP)
        except (RuntimeError, ValueError) as error:
            problems.append(str(error))
            descriptors = []
        cpp_keys = [key for key, _fields in descriptors]
        if cpp_keys != toml_key_list:
            problems.append(
                "showcase/pages.toml page order/keys diverge from showcase/page_registry.cpp: "
                f"toml={toml_key_list} vs cpp={cpp_keys}"
            )
        by_key = {key: fields for key, fields in descriptors}
        for page in pages:
            key = str(page.get("key", ""))
            fields = by_key.get(key)
            if fields is None:
                continue
            for name in ("route_address", "title", "english_title", "nav_group"):
                if fields[name] != page.get(name):
                    problems.append(
                        f"showcase/pages.toml page '{key}' {name} differs from "
                        f"page_registry.cpp: toml={page.get(name)!r} cpp={fields[name]!r}"
                    )
            for name in ("legacy", "golden", "deterministic", "needs_assets"):
                if bool(fields[name]) != bool(page.get(name, False)):
                    problems.append(
                        f"showcase/pages.toml page '{key}' {name} differs from "
                        f"page_registry.cpp: toml={bool(page.get(name, False))} cpp={bool(fields[name])}"
                    )
            if list(fields["components"]) != list(page.get("components", [])):
                problems.append(
                    f"showcase/pages.toml page '{key}' components differ from "
                    f"page_registry.cpp: toml={page.get('components', [])} cpp={fields['components']}"
                )
    else:
        problems.append(f"missing C++ page registry: {PAGE_REGISTRY_CPP}")

    return page_keys


def main() -> int:
    if not MANIFEST.is_file():
        raise SystemExit(f"missing manifest: {MANIFEST}")
    data = tomllib.loads(MANIFEST.read_text(encoding="utf-8"))
    entries = data.get("entries", [])
    if not entries:
        raise SystemExit("manifest has no entries")
    problems: list[str] = []
    known_pages = validate_pages_manifest(problems)
    seen = set()
    for entry in entries:
        platform = entry.get("platform")
        page = entry.get("page")
        if platform not in VALID_PLATFORMS:
            problems.append(f"{page}/{entry.get('backend')}: invalid platform {platform}")
        if known_pages and page not in known_pages:
            problems.append(
                f"{page}/{entry.get('backend')}/{platform}: page is not registered in showcase/pages.toml"
            )
        key = (page, entry.get("backend"), platform)
        if key in seen:
            problems.append(f"duplicate entry: {key}")
        seen.add(key)
        if entry.get("status") not in VALID_STATUS:
            problems.append(f"{key}: invalid status {entry.get('status')}")
        if entry.get("status") == "approved":
            if not entry.get("reviewed_by") or not entry.get("reviewed_on"):
                problems.append(f"{key}: approved entry lacks reviewed_by/reviewed_on")
        image = MANIFEST.parent / str(entry.get("image", ""))
        if not image.is_file():
            problems.append(f"{key}: missing image {entry.get('image')}")
            continue

        digest = hashlib.sha256(image.read_bytes()).hexdigest()
        if digest != entry.get("sha256"):
            problems.append(f"{key}: sha256 mismatch (file changed without updating manifest)")

        header = image.read_bytes()[:24]
        width, height = struct.unpack(">II", header[16:24])
        if (width, height) != (entry.get("width"), entry.get("height")):
            problems.append(f"{key}: dimensions {width}x{height} != manifest")
    if problems:
        print("golden manifest check failed:", file=sys.stderr)
        for problem in problems:
            print(f"  - {problem}", file=sys.stderr)
        return 1
    approved = sum(1 for entry in entries if entry["status"] == "approved")
    print(
        f"golden manifest ok: {len(entries)} entries ({approved} approved, "
        f"{len(entries) - approved} candidates), {len(known_pages)} registered showcase pages"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
