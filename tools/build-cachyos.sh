#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
set -euo pipefail

repo=$(cd -- "$(dirname -- "$0")/.." && pwd)
if (($# != 3)); then
    echo "Usage: $0 wine-11.23.tar.xz windows-storage-0029.patch new-build-directory" >&2
    exit 2
fi
archive=$(realpath -e -- "$1")
streams=$(realpath -e -- "$2")
root=$(realpath -m -- "$3")
[[ ! -e "$root" ]] || { echo "Choose a new build directory." >&2; exit 2; }
[[ "$(wine --version)" == wine-11.23 ]] || { echo "Expected system Wine 11.23." >&2; exit 2; }
[[ "$(git hash-object "$streams")" == 9d9e3778a2b1da8fa40247f3f28de265cdbb70c7 ]] || {
    echo "Windows.Storage patch does not match the tested upstream blob." >&2
    exit 2
}

mkdir -p -- "$root/src" "$root/build" "$root/output"
tar -xf "$archive" -C "$root/src" --strip-components=1
grep -qx 'Wine version 11.23' "$root/src/VERSION"
(
    cd -- "$root/src"
    git apply --check "$repo"/patches/*.patch "$streams"
    git apply "$repo"/patches/*.patch "$streams"
)
(
    cd -- "$root/build"
    "$root/src/configure" --enable-archs=x86_64 --disable-tests
    make -j"${JOBS:-6}" \
        dlls/d2d1/x86_64-windows/d2d1.dll \
        dlls/dwmapi/x86_64-windows/dwmapi.dll \
        dlls/windows.ui/x86_64-windows/windows.ui.dll \
        dlls/windows.storage/x86_64-windows/windows.storage.dll
)
for dll in d2d1 dwmapi windows.ui windows.storage; do
    cp -- "$root/build/dlls/$dll/x86_64-windows/$dll.dll" "$root/output/$dll.dll"
done

wine_include=${WINE_INCLUDE_DIR:-/usr/include/wine}
wine_lib=${WINE_PE_LIB_DIR:-/usr/lib/wine/x86_64-windows}
x86_64-w64-mingw32-gcc -shared -O2 -o "$root/output/dxcore.dll" \
    -idirafter "$root/src/include" -I"$wine_include" "$repo/dxcore/dxcore-query-only.c" "$repo/dxcore/dxcore.def" \
    -L"$wine_lib" -lwined3d -ldxgi -ld3d11 -ld3d12 -lole32 -luuid
(cd -- "$root/output" && sha256sum ./*.dll)
