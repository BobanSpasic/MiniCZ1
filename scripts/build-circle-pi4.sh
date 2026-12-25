#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
PREFIX="${TOOLCHAIN_PREFIX:-aarch64-none-elf-}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
for tool in "${PREFIX}gcc" "${PREFIX}g++" "${PREFIX}ar"; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing $tool (Arm GNU bare-metal AArch64 toolchain)" >&2; exit 2; }
done
if [[ ! -f circle-stdlib/libs/circle/Rules.mk || ! -f circle-stdlib/libs/circle-newlib/configure ]]; then
  echo "Circle submodules are not initialized; run scripts/init-circle-submodules.sh" >&2
  exit 2
fi
./circle-stdlib/configure -r 4 -p "$PREFIX" \
  -o USE_PWM_AUDIO_ON_ZERO -o SAVE_VFP_REGS_ON_IRQ -o REALTIME \
  -o SCREEN_DMA_BURST_LENGTH=1 -o ARM_ALLOW_MULTI_CORE
make -C circle-stdlib -j"$JOBS"
make -C circle-stdlib/libs/circle/addon/display -j"$JOBS"
make -C platform/circle -j"$JOBS"
find platform/circle -maxdepth 1 -type f \( -name '*.img' -o -name '*.elf' \) -print
