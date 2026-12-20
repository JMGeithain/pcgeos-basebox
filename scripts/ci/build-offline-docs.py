#!/usr/bin/env python3
# pylint: disable=invalid-name
"""Build offline MkDocs documentation with a network-independent fallback."""

import os
import subprocess
import sys


def main():
    """Run the full offline build, then retry without fetching external assets."""
    if len(sys.argv) < 2:
        print(
            "Usage: build-offline-docs.py <mkdocs-command> [arguments...]",
            file=sys.stderr,
        )
        return 2

    command = sys.argv[1:]
    env = os.environ.copy()
    env["OFFLINE"] = "true"
    env.pop("OFFLINE_ASSETS_FETCH", None)

    print("Building offline documentation with external assets enabled...")
    result = subprocess.run(command, env=env, check=False)
    if result.returncode == 0:
        return 0

    print(
        "\nWARNING: The full offline documentation build failed, most likely "
        "because an external asset could not be downloaded. Retrying without "
        "external asset downloads. External assets in this fallback build will "
        "remain remote and therefore require an internet connection.",
        file=sys.stderr,
        flush=True,
    )

    fallback_env = env.copy()
    fallback_env["OFFLINE_ASSETS_FETCH"] = "false"
    fallback = subprocess.run(command, env=fallback_env, check=False)
    if fallback.returncode == 0:
        print(
            "WARNING: Documentation built in fallback mode; some external "
            "assets are not bundled.",
            file=sys.stderr,
            flush=True,
        )
    return fallback.returncode


if __name__ == "__main__":
    sys.exit(main())
