#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
git submodule update --init circle-stdlib
git -C circle-stdlib submodule update --init libs/circle libs/circle-newlib
git -C circle-stdlib/libs/circle submodule update --init addon/wlan/hostap
printf '\nPinned Circle dependency revisions:\n'
git submodule status
git -C circle-stdlib submodule status
