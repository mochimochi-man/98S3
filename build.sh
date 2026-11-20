#!/usr/bin/env bash
# Build 98S3 - the PC-98 emulator for the ESP32-S3.
#
# REQUIRES ESP-IDF v5.5. This is a plain ESP-IDF project: no Arduino core, no
# PlatformIO. The target is already set in sdkconfig.defaults, so there is no
# need to run `idf.py set-target`.
#
# Usage:
#   . $HOME/esp/esp-idf-v5.5/export.sh   # (optional; this script auto-sources if needed)
#   ./build.sh            # ESP32-S3 DevKit + ST7789 / ST7796           -> build/
#   ./build.sh jc3248     # Guition JC3248W535 (3.5" touch panel)         -> build_jc3248/
set -e
cd "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Auto-activate ESP-IDF if idf.py is not already on PATH.
if ! command -v idf.py >/dev/null 2>&1; then
  for e in "$IDF_PATH/export.sh" "$HOME/esp/esp-idf-v5.5/export.sh" "$HOME/esp/esp-idf/export.sh"; do
    if [ -f "$e" ]; then . "$e" >/dev/null; break; fi
  done
fi
if ! command -v idf.py >/dev/null 2>&1; then
  echo "ERROR: ESP-IDF not found. Install ESP-IDF v5.5, then run:" >&2
  echo "       . \$HOME/esp/esp-idf-v5.5/export.sh" >&2
  exit 1
fi

# Warn (don't hard-fail) if an incompatible IDF major is active.
ver="$(idf.py --version 2>/dev/null || true)"
case "$ver" in
  *v6.*|*v7.*)
    echo "WARNING: '$ver' active, but this project needs ESP-IDF v5.5." >&2
    echo "         Build will likely fail." >&2 ;;
esac

case "${1:-}" in
  "")      idf.py build ;;
  jc3248)  idf.py -B build_jc3248 -D SDKCONFIG=sdkconfig.jc3248                   -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.jc3248" build ;;
  *)       echo "unknown board: $1 (none for the DevKit, or jc3248)" >&2; exit 1 ;;
esac
