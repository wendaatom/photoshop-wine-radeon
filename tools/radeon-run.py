#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Source-only runner: needs a legally installed app and user-supplied DLLs."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import sys
import tempfile

ALLOWED = frozenset({
    "dxgi.dll", "d3d11.dll", "d3d10core.dll", "d3d12.dll", "d3d12core.dll",
    "dxcore.dll", "d3dcompiler_47.dll", "windows.ui.dll", "dwmapi.dll",
})
REQUIRED = {"dxgi.dll", "d3d11.dll", "d3d12.dll", "d3d12core.dll"}


def parse_native_report(text):
    """Return records from Adobe's Direct3D section; never count OpenCL."""
    section = text.partition("Start platform native")[2].partition("End platform native")[0]
    out = []
    for block in re.split(r"^\s*Device \d+\s*$", section, flags=re.MULTILINE)[1:]:
        def value(key):
            m = re.search(rf"^[ \t]*{re.escape(key)}:[ \t]*(.+)$", block, re.MULTILINE)
            return m[1].strip() if m else None
        name, ram, level = value("Name"), value("VRAM"), value("Device version")
        if name and ram and level:
            digits = re.fullmatch(r"([0-9, \u00a0]+)\s+MB", ram)
            if digits:
                out.append((name, int(re.sub(r"\D", "", digits[1])), level))
    return out


def require(value, message):
    if not value:
        raise RuntimeError(message)


def absolute_path(raw, *, exists=True):
    path = Path(raw).expanduser()
    require(path.is_absolute(), f"Configure an absolute path: {raw}")
    return path.resolve(strict=exists)


def photoshop_already_running():
    for process in Path("/proc").glob("[0-9]*"):
        try:
            if process.stat().st_uid != os.getuid():
                continue
            args = (process / "cmdline").read_bytes().lower().replace(b"\\", b"/").split(b"\0")
        except OSError:
            continue
        if any(a.endswith(b"/photoshop.exe") or a == b"photoshop.exe" for a in args):
            return True
    return False


def inside(prefix, original_inode, token, wine, wineserver, program, args):
    require(prefix.stat().st_ino != original_inode, "Refusing to use the original prefix.")
    require((prefix / ".wcr-radeon-scope").read_text() == token, "Overlay marker not found.")
    mounted = any(
        l.split()[4] == str(prefix).replace(" ", r"\040")
        and l.partition(" - ")[2].startswith("overlay ")
        for l in Path("/proc/self/mountinfo").read_text().splitlines()
    )
    require(mounted, "Expected a distinct overlay mount.")
    try:
        return subprocess.call([wine, program, *args])
    finally:
        # Only the Wine server selected by this checked temporary mount.
        for operation in ("-k", "-w"):
            subprocess.run(
                [wineserver, operation], timeout=10,
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False,
            )


def run(config, photo, verify):
    prefix = absolute_path(config["wine_prefix"])
    require(prefix.is_dir(), "Wine prefix is missing.")
    require(not (prefix / ".wcr-radeon-scope").exists(), "Scope marker already exists in base Wine.")
    state = absolute_path(config["state_dir"], exists=False)
    require(not (state == prefix or state.is_relative_to(prefix) or prefix.is_relative_to(state)),
            "State must be outside and separate from the Wine prefix.")
    state.mkdir(parents=True, exist_ok=True)
    require(shutil.which("bwrap"), "Install bubblewrap with overlay support.")
    wine, server = map(absolute_path, (config["wine"], config["wineserver"]))
    require(all(p.is_file() and os.access(p, os.X_OK) for p in (wine, server)), "Invalid private Wine executables.")
    requested = Path(config["photoshop"])
    require(not requested.is_absolute() and ".." not in requested.parts, "Use a PE path relative to drive_c.")
    app = (prefix / "drive_c" / requested).resolve(strict=True)
    require(app.is_relative_to(prefix / "drive_c") and app.name.lower() == "photoshop.exe", "Invalid Photoshop path.")
    dlls = config["dlls"]
    require(REQUIRED <= dlls.keys() <= ALLOWED, "Missing or unexpected DLL names in local.json.")
    dlls = {name: absolute_path(src) for name, src in dlls.items()}
    for name, src in dlls.items():
        dest = prefix / "drive_c/windows/system32" / name
        require(src.is_file() and not src.is_relative_to(prefix), f"Invalid source DLL: {name}")
        require(dest.is_file() and not dest.is_symlink(), f"Missing or unexpected base DLL: {name}")
    win_args = []
    if photo:
        require(not verify, "Do not provide a photo with --verify-gpu.")
        f = absolute_path(photo)
        require(f.is_file() and not f.is_relative_to(prefix), "Use a photo outside the ordinary Wine prefix.")
        z = prefix / "dosdevices/z:"
        require(z.is_symlink() and z.resolve() == Path("/"), "The Wine Z: mapping is not the Linux root.")
        win_args = ["Z:" + str(f).replace("/", "\\")]
    env = dict(os.environ, WINEPREFIX=str(prefix), WINESERVER=str(server),
               WINEDLLOVERRIDES=";".join(f"{n[:-4]}=n" for n in dlls),
               WINEDEBUG="-all", VKD3D_CONFIG="no_descriptor_heap",
               DXVK_CONFIG="dxvk.enableDescriptorHeap = False")

    def isolated(root, binary, capture):
        require(binary.is_file(), f"Executable unavailable: {binary.name}")
        upper, work = root / "upper", root / "work"
        for path in (root, upper, work):
            require(not path.is_symlink(), "State must not be a symlink.")
            path.mkdir(parents=True, exist_ok=True)
        token = secrets.token_hex(16)
        marker = upper / ".wcr-radeon-scope"
        require(not marker.is_symlink(), "Invalid state marker.")
        marker.write_text(token)
        cmd = ["bwrap", "--bind", "/", "/", "--dev-bind", "/dev", "/dev",
               "--overlay-src", str(prefix), "--overlay", str(upper), str(work), str(prefix),
               "--chdir", str(app.parent)]
        for name, src in dlls.items():
            cmd += ["--ro-bind", str(src), str(prefix / "drive_c/windows/system32" / name)]
        cmd += ["--", sys.executable, str(Path(__file__).resolve()), "--inside",
                str(prefix), str(prefix.stat().st_ino), token, str(wine), str(server),
                str(binary), *win_args]
        if capture:
            return subprocess.run(cmd, env=env, capture_output=True, text=True, errors="replace", timeout=65)
        return subprocess.run(cmd, env=env)

    if verify:
        with tempfile.TemporaryDirectory(prefix="wcr-check-", dir=state) as d:
            result = isolated(Path(d), app.with_name("sniffer.exe"), True)
            devices = parse_native_report(result.stdout)
            require(result.returncode == 0 and devices, "No native Direct3D device reported by Adobe sniffer.")
            for name, size, level in devices:
                print(f"{name}: {size} MB; Direct3D feature level {level}")
            return 0
    with (state / "launcher.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        require(not photoshop_already_running(), "Save your work and close Photoshop before switching modes.")
        return isolated(state / "prefix-layer", app, False).returncode


def main():
    if len(sys.argv) >= 8 and sys.argv[1] == "--inside":
        _, _, prefix, inode, token, wine, server, program, *args = sys.argv
        return inside(Path(prefix), int(inode), token, wine, server, program, args)
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--config", type=Path, default=Path("local.json"))
    p.add_argument("--verify-gpu", action="store_true")
    p.add_argument("photo", nargs="?")
    a = p.parse_args()
    return run(json.loads(a.config.read_text()), a.photo, a.verify_gpu)


if __name__ == "__main__":
    os.umask(0o077)
    try:
        sys.exit(main())
    except (RuntimeError, ValueError, KeyError, OSError, subprocess.SubprocessError) as exc:
        print(f"Radeon mode: {exc}", file=sys.stderr)
        sys.exit(1)
