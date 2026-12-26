#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
set -euo pipefail

repo=$(cd -- "$(dirname -- "$0")/.." && pwd)
if (($# != 4)); then
    echo "Usage: $0 build-output-dir dxvk-x64-dir vkd3d-x64-dir new-test-dir" >&2
    exit 2
fi
build=$(realpath -e -- "$1")
dxvk=$(realpath -e -- "$2")
vkd3d=$(realpath -e -- "$3")
root=$(realpath -m -- "$4")
[[ ! -e "$root" ]] || { echo "Choose a new test directory." >&2; exit 2; }
[[ "$(wine --version)" == wine-11.23 ]] || { echo "Expected Wine 11.23." >&2; exit 2; }
mkdir -p "$root/runner"/{bin,lib,share}
cp -- /usr/bin/wine /usr/bin/wineserver "$root/runner/bin/"
cp -a --reflink=auto /usr/lib/wine "$root/runner/lib/"
ln -s /usr/share/wine "$root/runner/share/wine"
for dll in d2d1 windows.storage; do
    install -m 0644 "$build/$dll.dll" "$root/runner/lib/wine/x86_64-windows/$dll.dll"
done
x86_64-w64-mingw32-g++ -O2 -o "$root/direct2d-probe.exe" \
    "$repo/tests/direct2d-probe.cpp" -ld2d1 -ld3d11 -ldxgi -lole32 -luuid
x86_64-w64-mingw32-gcc -O2 -o "$root/dxcore-probe.exe" \
    "$repo/tests/dxcore-probe.c" -ldxgi -lole32 -luuid

export WINEPREFIX="$root/prefix" WINESERVER="$root/runner/bin/wineserver" WINEDEBUG=-all
export WINEDLLOVERRIDES='winemenubuilder.exe=;mscoree=;mshtml='
trap '[[ "$WINEPREFIX" == "$root/prefix" ]] && "$WINESERVER" -k 2>/dev/null || true' EXIT
timeout 75s "$root/runner/bin/wine" wineboot -u > "$root/wineboot.log" 2>&1
timeout 45s "$root/runner/bin/wine" "$root/direct2d-probe.exe" > "$root/direct2d.log" 2>&1
grep -F 'center red=255 green=0 blue=0; outside red=0' "$root/direct2d.log"

system32="$WINEPREFIX/drive_c/windows/system32"
for dll in dxgi d3d10core d3d11; do install -m 0644 "$dxvk/$dll.dll" "$system32/$dll.dll"; done
for dll in d3d12 d3d12core; do install -m 0644 "$vkd3d/$dll.dll" "$system32/$dll.dll"; done
install -m 0644 "$build/dxcore.dll" "$system32/dxcore.dll"
export WINEDLLOVERRIDES='dxgi=n;d3d10core=n;d3d11=n;d3d12=n;d3d12core=n;dxcore=n;winemenubuilder.exe='
export DXVK_LOG_PATH="$root" DXVK_CONFIG='dxvk.enableDescriptorHeap = False' VKD3D_CONFIG=no_descriptor_heap

timeout 45s "$root/runner/bin/wine" "$root/dxcore-probe.exe" > "$root/dxcore.log" 2>&1
grep -E '^(DXGI|DXCore) 1002:73a5' "$root/dxcore.log"
printf 'Clean-prefix probe logs: %s\n' "$root"
