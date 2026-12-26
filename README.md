# Adobe Photoshop 28.0 (2027) + Camera Raw 19.0 on Wine / Radeon

An unofficial, source-only compatibility project. It does not install Photoshop,
replace activation, or ship any Adobe, Microsoft or user files.

[Český návod](docs/README.cs.md) · [CachyOS: exact build steps](docs/cachyos.md) · [General build notes](docs/build.md) · [Licenses](docs/licenses.md)

## What was tested

One CachyOS/KDE Wayland system with Wine 11.23, a Ryzen 9 5900X and an RX 6950 XT
(16 GB), Photoshop 28.0 and Camera Raw 19.0. Photoshop's Performance panel
reported the RX 6950 XT; Adobe's diagnostic reported Direct3D feature level 12.0
and about 16 GB of VRAM. Windows Direct3D is translated to Vulkan, not replaced by
a native Photoshop Vulkan backend.

Camera Raw opened a Canon EOS R6 Mark III CR3 and displayed a histogram, created a
sky mask and denoised at ISO 12,800. Denoise took about 15 seconds to complete its
progress dialog in two runs on that machine. This is not a GPU-vs-CPU benchmark.
A test PSD was saved in the fallback workflow. Creative Cloud's helper may still
log a Wine memory error. Other GPUs, plug-ins, cloud tools and GPU filters are
not validated. The optional DXCore prototype specifically matches AMD PCI
1002:73a5 and does not invent VRAM or compute capabilities.

## What you provide locally

- Your own licensed Photoshop / Camera Raw installation and models. Keep normal
  Adobe sign-in and licensing intact.
- A private Wine 11.23 build with the compatible patches, and DXVK and VKD3D-Proton
  from their official projects.
- Vulkan drivers for your hardware, bubblewrap, and applicable locally licensed
  Windows runtime components. The project includes no Windows DLLs or fonts.

The launcher consumes explicit user-supplied paths. Place the input DLLs outside the ordinary Wine prefix. It never writes to the
ordinary Wine prefix: the Radeon session uses a separate copy-on-write layer.
See [build and launch](docs/build.md) before trying the launcher.
