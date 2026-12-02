#!/bin/sh
# Build the test disc and boot it in a local Holly build with this ROM,
# printing the serial output. Usage: tests/run.sh path/to/holly [seconds]
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
holly=$1; secs=${2:-10}
t=$(mktemp -d)
CC=sh4-linux-gnu-gcc; OC=sh4-linux-gnu-objcopy
for p in hello ipboot; do
  $CC -ml -m4-nofpu -nostdlib -nostartfiles -static -Wl,--build-id=none \
      -Wl,-Ttext=$( [ $p = hello ] && echo 0x8C010000 || echo 0x8C008300 ) \
      "$here/tests/$p.S" -o "$t/$p.elf"
  $OC -O binary "$t/$p.elf" "$t/$p.bin"
done
python3 "$here/tests/mkdisc.py" "$t/disc" "$t/ipboot.bin" "$t/hello.bin"
mkdir -p "$t/cfg/data"
cp "$here/build/holly-bootrom.bin" "$t/cfg/data/dc_boot.bin"
timeout "$secs" "$holly" -config_path "$t/cfg" -logs_path "$t/logs" \
  -config config:Debug.SerialConsoleEnabled=yes "$t/disc/disc.gdi" 2>/dev/null || true
echo "--- log: $t/logs/holly.log"
