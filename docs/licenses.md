# Licenses and provenance

- The Wine-derived code and local patches follow Wine's LGPL-2.1-or-later terms.
  Retain the original copyright notices and the license in `LICENSES/`.
  The compatibility scripts and documentation in this draft are offered under
  LGPL-2.1-or-later as well.
- The upstream Windows.Storage change is **not vendored** here. See
  [PhotoshopWine patch 0029](https://github.com/nvb-uy/PhotoshopWine/blob/main/patches/0029-windows.storage-stream-references-clones-and-content-type.patch)
  and its [license](https://github.com/nvb-uy/PhotoshopWine/blob/main/LICENSE).
  Validate the Git blob identifier before applying.
- [DXVK](https://github.com/doitsujin/dxvk) and
  [VKD3D-Proton](https://github.com/HansKristian-Work/vkd3d-proton) are external
  dependencies. If you redistribute an open-source binary, check its own notice
  and corresponding-source obligations rather than assuming this repo covers it.
- Adobe binaries and assets are not included or licensed here. Obtain them
  through your own Adobe license:
  [Adobe terms](https://www.adobe.com/legal/terms.html).
- Do not upload Segoe UI or DLLs taken from Windows System32. Some SDK components
  have separate redistribution grants; check the exact SDK version and terms.
  See [Microsoft font FAQ](https://learn.microsoft.com/en-us/typography/fonts/font-faq)
  and [DirectX SDK notes](https://learn.microsoft.com/en-us/windows/win32/directx-sdk--august-2009-).
- Adobe and Photoshop are identifiers of the upstream products. No affiliation
  or endorsement is claimed; Adobe logos and icons are not included.
