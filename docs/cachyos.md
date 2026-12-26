# CachyOS: přesný postup (Photoshop 28.0 / Camera Raw 19.0)

Postup je pro sestavu s nainstalovaným **Wine 11.23**, KDE a ovladačem
AMD RADV. Používá vlastní kopii Wine, nikoli výměnu systémových knihoven.
Pro jinou verzi Wine návod neověřuje kompatibilitu. Nepřepisuj kvůli tomu
vlastní pracovní prefix ani nesnižuj naslepo verzi systémových balíků.

## 1. Připrav prostředí

Na jinak aktualizovaném CachyOS zkontroluj, že máš následující balíky. Pokud
některé chybí, instalují se běžným způsobem z repozitáře distribuce:

```bash
sudo pacman -S --needed base-devel git python curl wine   mingw-w64-gcc bison flex pkgconf gettext bubblewrap vulkan-tools vulkan-radeon
wine --version          # očekává se přesně wine-11.23
vulkaninfo --summary
```

Dále musí fungovat grafické závislosti systémového Wine (X11/XWayland, fontconfig
a FreeType). Ověřená sestava je popsána v README. Pro část s Adobe potřebuješ
vlastní licencovanou instalaci Photoshopu a Camera Raw, včetně modelů; repozitář
instalaci ani aktivaci nepřebírá. Před upgradem Wine si zazálohuj vlastní prefix.

## 2. Stáhni zdroj a sestav pět DLL

Následující příkazy spusť z kořene tohoto repozitáře. Jsou uvedené
[oficiální Wine tag](https://github.com/wine-mirror/wine/tree/wine-11.23)
a [upstream patch 0029](https://github.com/nvb-uy/PhotoshopWine/blob/main/patches/0029-windows.storage-stream-references-clones-and-content-type.patch).
Skript ověřuje přesný Git blob patche; pokud se upstream mezitím změnil,
obstar si odpovídající verzi nebo nový patch nechej znovu otestovat.

```bash
WORK="$HOME/wcr-build"
mkdir -p "$WORK"
curl -fL 'https://github.com/wine-mirror/wine/archive/refs/tags/wine-11.23.tar.gz'   -o "$WORK/wine-11.23.tar.gz"
curl -fL 'https://raw.githubusercontent.com/nvb-uy/PhotoshopWine/main/patches/0029-windows.storage-stream-references-clones-and-content-type.patch'   -o "$WORK/windows-storage-0029.patch"
git hash-object "$WORK/windows-storage-0029.patch"
# Očekává se 9d9e3778a2b1da8fa40247f3f28de265cdbb70c7
JOBS=6 bash tools/build-cachyos.sh "$WORK/wine-11.23.tar.gz"   "$WORK/windows-storage-0029.patch" "$WORK/wine-patched"
```

Skript použije MinGW a rozhraní nainstalovaného Wine 11.23. Výstup je v
`$WORK/wine-patched/output/`: `d2d1.dll`, `windows.storage.dll`,
`windows.ui.dll`, `dwmapi.dll` a `dxcore.dll`. Pokud překládáš znovu,
zvol nový výstupní adresář. Varování kompilátoru o kvalifikátoru `const`
u DXCore sama o sobě neznamená neúspěšný překlad.

## 3. Který soubor odkud a kam

| Soubor | Zdroj | Cíl |
|---|---|---|
| `d2d1.dll`, `windows.storage.dll` | `wine-patched/output` | `lib/wine/x86_64-windows/` **soukromého runtime**, viz níže |
| `windows.ui.dll`, `dwmapi.dll`, `dxcore.dll` | `wine-patched/output` | `$WORK/input-dlls/` a položky `dlls` v `local.json` |
| `dxgi.dll`, `d3d11.dll`, `d3d10core.dll` | 64bit DXVK z [GE-Proton11-12](https://github.com/GloriousEggroll/proton-ge-custom/releases/tag/GE-Proton11-12), obvykle `files/lib/wine/dxvk/` | `$WORK/input-dlls/` |
| `d3d12.dll`, `d3d12core.dll` | 64bit VKD3D-Proton ze stejného vydání, obvykle `files/lib/wine/vkd3d-proton/` | `$WORK/input-dlls/` |
| `d3dcompiler_47.dll` | vlastní oprávněný zdroj; viz [licence](licenses.md) | `$WORK/input-dlls/`, pokud ho používáš |
| Adobe EXE, Camera Raw a jeho modely | vlastní licencovaná instalace Adobe | zůstanou v tvém prefixu; nic nekopíruj do tohoto projektu |

Adresáře v rozbaleném GE-Protonu ověř podle skutečných souborů. Použij
**PE32+ x86-64**, ne 32bitové DLL. Například:

```bash
find "$HOME/Downloads" -type f \( -name dxgi.dll -o -name d3d12core.dll \)
file /absolutni/cesta/k/dxgi.dll /absolutni/cesta/k/d3d12core.dll
```

## 4. Nejdřív spusť kontrolu bez Photoshopu

Nastav podle svého systému cesty k oběma sadám DLL. Kontrola vytvoří nový
Wine prefix, nakreslí testovací geometrii a přečte skutečnou VRAM přes DXGI
i DXCore. Nepotřebuje Adobe, síťové přihlášení ani fotku:

```bash
DXVK="/absolutni/cesta/k/rozbalenemu/x64-dxvk"
VKD3D="/absolutni/cesta/k/rozbalenemu/x64-vkd3d"
bash tools/smoke-cachyos.sh "$WORK/wine-patched/output"   "$DXVK" "$VKD3D" "$WORK/clean-prefix-test"
```

Na ověřeném Radeonu musí vyjít `center red=255 ... outside red=0`
a u obou grafických rozhraní identifikátor `1002:73a5` a přibližně
`16368 MiB` vyhrazené paměti. Hodnota `budget` je okamžitý rozpočet
ovladače, ne kapacita VRAM; bude se měnit.

## 5. Připrav soukromý runtime a lokální konfiguraci

```bash
RUN="$WORK/private-wine"
OUT="$WORK/wine-patched/output"
DLL="$WORK/input-dlls"
test ! -e "$RUN" || exit 1
mkdir -p "$RUN"/{bin,lib,share} "$DLL"
cp /usr/bin/{wine,wineserver} "$RUN/bin/"
cp -a /usr/lib/wine "$RUN/lib/"
ln -s /usr/share/wine "$RUN/share/wine"
install -m 0644 "$OUT"/{d2d1,windows.storage}.dll "$RUN/lib/wine/x86_64-windows/"
install -m 0644 "$OUT"/{windows.ui,dwmapi,dxcore}.dll "$DLL/"
install -m 0644 "$DXVK"/{dxgi,d3d11,d3d10core}.dll "$DLL/"
install -m 0644 "$VKD3D"/{d3d12,d3d12core}.dll "$DLL/"
# Volitelně sem z oprávněného zdroje doplň d3dcompiler_47.dll.
cp -n local.example.json local.json
```

V `local.json` vyplň **absolutní** cesty: své původní Wine prostředí s Adobe,
privátní `wine` a `wineserver`, stavový adresář mimo prefix a knihovny z
`input-dlls`. Doplň `windows.ui.dll` a `dwmapi.dll` do objektu `dlls`, pokud
je chceš použít. Pokud nemáš oprávněný `d3dcompiler_47.dll`, odeber jeho položku;
tato varianta nemusí zvládnout všechny shadery. Nepřepisuj žádnou knihovnu v
běžném prefixu. Spouštěč je připojí jen své oddělené relaci.

```bash
python3 tools/radeon-run.py --config local.json --verify-gpu
# Až zavřeš jiný Photoshop:
python3 tools/radeon-run.py --config local.json
```

V Photoshopu ověř **Předvolby → Výkon** a v Camera Raw histogram na vlastním CR3.
Výstupy ukládej do běžných linuxových složek přes disk `Z:`, ne pouze do
odděleného virtuálního disku `C:`. Nepřidávej `local.json` do Gitu.

## Co ověření znamená

Z čistého zdroje se sestavily čtyři opravované knihovny Wine i samostatný DXCore.
Na čistém Wine profilu **bez Adobe** prošel test Direct2D a Radeon DXGI/DXCore.
Celý Photoshop, Camera Raw, masky a odšum byly ověřené na existující licencované
instalaci. Tento návod nezaručuje bezchybnou čistou instalaci Creative Cloudu
na všech počítačích ani podporu dalších karet.
