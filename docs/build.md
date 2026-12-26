# Build and launch

For copy-and-paste commands and a clean-prefix check on CachyOS, start with the [Czech reproducible guide](cachyos.md).

This is a recipe for a private Wine build, not an Adobe installer. Keep a
known-working Wine prefix and avoid modifying the system Wine or its DLLs.

## Build inputs

1. Start from official [Wine 11.23](https://github.com/wine-mirror/wine/tree/wine-11.23).
   In that source tree run `git apply --check /path/to/this/repo/patches/*.patch`,
   then apply the local patches in numeric order. Set up a private build and
   install destination following the Windows-target build instructions for your
   distribution. Do not mix Wine DLLs and a wineserver from different builds.
2. For the Camera Raw sky-mask repair, use the public Windows.Storage patch
   linked in [licenses.md](licenses.md). The tested blob ID was
   `9d9e3778a2b1da8fa40247f3f28de265cdbb70c7`. Check with
   `git hash-object /path/to/0029.patch`; if the upstream blob has changed, obtain
   the tested blob through the upstream Git repository or re-test the new one.
   Check the patch with `git apply --check` before applying it.
3. Obtain matching 64-bit DXVK and VKD3D-Proton components through the official
   projects. The tested builds were the components shipped with GE-Proton 11-12:
   DXVK `f86377680682448` and VKD3D-Proton `8293130ebe370b1`. No particular
   external release is installed or downloaded by this repo.
4. `dxcore/` contains the experimental Wine-derived device query module, not a
   generic drop-in DLL. It needs Wine's PE headers and WineD3D import library
   for the same Wine build, MinGW x86-64, Direct3D 11/12 and DXGI import libraries.
   Adjust the Wine include path for your build and use the provided export
   definition. The source matches the real adapter by LUID and the tested PCI
   device ID; unsupported adapter types are not advertised. Do not use a binary
   from a different Wine stack without testing.
5. Provide any proprietary prerequisites from your own authorized installation
   or an applicable official redistributable. Do not commit any of those files.
   Do not copy native Windows core DLLs over Wine's built-ins.

## Configure and run

Copy `local.example.json` to `local.json` and replace all placeholder paths.
Use absolute paths to a working private Wine and explicitly selected DLLs.
The launcher requires bubblewrap with overlay support; the state directory must
be outside the ordinary Wine prefix, on a filesystem that supports overlayfs.

```sh
python3 tools/radeon-run.py --config local.json --verify-gpu
python3 tools/radeon-run.py --config local.json
python3 tools/radeon-run.py --config local.json /absolute/path/to/own-photo.CR3
```

Close other Photoshop sessions first. The launcher will not modify an ordinary
Wine prefix or its account state. The Radeon session's writes inside C: persist
in its own layer. Use normal Linux folders via Wine's Z: for work products.
Remove the extra mode by stopping it and no longer using its launcher; keep
any documents you deliberately saved in the Radeon layer before removing it.

## Acceptance checks

In Photoshop confirm **Preferences → Performance → Detected Graphics
Processor**, then open a CR3. Verify histogram, sky mask, a visible change from
AI denoise, and a return to the editor on closing Camera Raw. Save to a separate
test PSD and reopen it. Test a second launch. Do not confuse an OpenCL-only
diagnostic device with an adapter in the diagnostic's native Direct3D section.

The two harnesses in `tests/` use user-supplied Wine/build tools and no Adobe
data. They cover separate Direct2D and DXCore behavior, not all of Photoshop.
The Python test suite checks the diagnostic parser without running Wine.
