#!/usr/bin/env bash
# Flash the firmware.
# Usage: ./flash.sh [PORT]            the DevKit          (default port: /dev/ttyUSB0)
#        ./flash.sh PORT jc3248       the JC3248W535
#
# The port is the one of the board's serial (UART) USB socket on the DevKit, the
# USB-C socket on the JC3248W535. idf.py takes the flash mode and the offsets from
# sdkconfig, so this writes the bootloader, the partition table and the app together.
set -e
cd "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORT="${1:-/dev/ttyUSB0}"

if ! command -v idf.py >/dev/null 2>&1; then
  for e in "$IDF_PATH/export.sh" "$HOME/esp/esp-idf-v5.5/export.sh" "$HOME/esp/esp-idf/export.sh"; do
    if [ -f "$e" ]; then . "$e" >/dev/null; break; fi
  done
fi
if ! command -v idf.py >/dev/null 2>&1; then
  echo "ERROR: ESP-IDF not found. Run: . \$HOME/esp/esp-idf-v5.5/export.sh" >&2
  exit 1
fi

case "${2:-}" in
  "")      idf.py -p "$PORT" flash ;;
  jc3248)  idf.py -B build_jc3248 -D SDKCONFIG=sdkconfig.jc3248                   -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.jc3248" -p "$PORT" flash ;;
  *)       echo "unknown board: $2 (none for the DevKit, or jc3248)" >&2; exit 1 ;;
esac
