#!/usr/bin/env python3

import pathlib
import re
import sys
import tomllib


SEMVER = re.compile(r"^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$")
GIT_SHA40 = re.compile(r"^[0-9a-f]{40}$")
ALLOWED_CHANNELS = {"alpha", "beta", "rc", "stable"}


def check_channel_matches_version(version: str, channel: str) -> None:
    assert channel in ALLOWED_CHANNELS, f"unsupported release_channel: {channel}"
    if channel == "stable":
        assert "-" not in version, f"stable channel must not use prerelease version: {version}"
    else:
        assert f"-{channel}." in version, (
            f"release_channel={channel!r} expects '-{channel}.' in sdk_version={version!r}"
        )


def main() -> int:
    root = pathlib.Path(sys.argv[1]).resolve()
    metadata = tomllib.loads((root / "release-metadata.toml").read_text(encoding="utf-8"))
    meson = (root / "meson.build").read_text(encoding="utf-8")
    bundle = (root / "tools/sdk_bundle.py").read_text(encoding="utf-8")

    assert metadata["schema"] == 1
    assert metadata["name"] == "NandinaUI"
    assert SEMVER.fullmatch(metadata["sdk_version"])
    assert SEMVER.fullmatch(metadata["minimum_cli"])
    check_channel_matches_version(metadata["sdk_version"], metadata["release_channel"])
    assert metadata["support_profile"] == "linux-desktop-source"
    revision = metadata["revision"]
    assert revision == "unreleased" or GIT_SHA40.fullmatch(revision), (
        f"revision must be 'unreleased' or a 40-char lowercase git sha, got: {revision!r}"
    )
    assert metadata["license"] == "MIT"
    assert metadata["license_status"] == "confirmed"
    assert metadata["known_limitations"]

    project_version = re.search(r"version:\s*'([^']+)'", meson)
    assert project_version and project_version.group(1) == metadata["sdk_version"]
    assert 'parser.add_argument("--minimum-cli")' in bundle
    assert 'metadata.get("minimum_cli"' in bundle
    assert 'metadata.get("sdk_version"' in bundle

    changelog_path = root / "CHANGELOG.md"
    assert changelog_path.is_file(), "CHANGELOG.md must exist at repository root"
    changelog = changelog_path.read_text(encoding="utf-8")
    version_heading = f"## [{metadata['sdk_version']}]"
    assert "## [Unreleased]" in changelog or version_heading in changelog, (
        f"CHANGELOG.md must document [Unreleased] or [{metadata['sdk_version']}]"
    )

    license_text = (root / "LICENSE").read_text(encoding="utf-8")
    assert license_text.startswith("MIT License\n")
    assert "Copyright (c) 2026 ClaudeRainer" in license_text
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
