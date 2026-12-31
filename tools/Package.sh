#!/bin/sh
# Builds the installable mod folder build/Pfade and build/Pfade-<version>.zip from the built parts.
# Run after Build.ps1 (DLL) and the EspBuilder (Pfade.esp). Never builds into the Vortex download folder.
set -e
P="$(cd "$(dirname "$0")/.." && pwd)"
V=1.1.0
OUT="$P/build/Pfade"
rm -rf "$OUT"; mkdir -p "$OUT/SKSE/Plugins/Pfade" "$OUT/PrismaUI/views/Pfade"
cp "$P/build/esp/Pfade.esp" "$OUT/"
python -I "$P/tools/make_seq.py" "$OUT"   # SEQ\Pfade.seq: without it the trainer dialogue of the start-game quest never loads
cp "${PFADE_DLL:-$TEMP/PfadeDll-build/Pfade.dll}" "$OUT/SKSE/Plugins/"
cp "$P/data/Pfade.ini" "$OUT/SKSE/Plugins/"
mkdir -p "$OUT/meshes/Pfade/FX" "$OUT/textures/Pfade/FX"   # own effect art (tools/make_fx.py, 1.0.2)
cp "$P/data/meshes/Pfade/FX/"*.nif "$OUT/meshes/Pfade/FX/"
cp "$P/data/textures/Pfade/FX/"*.dds "$OUT/textures/Pfade/FX/"
mkdir -p "$OUT/SKSE/Plugins/SkyrimTutorials/Packs" && cp "$P/data/ModAtlas/"*.json "$OUT/SKSE/Plugins/SkyrimTutorials/Packs/"   # in-game guide for Mod Atlas (optional)
cp "$P/data/tree.json" "$OUT/SKSE/Plugins/Pfade/"
mkdir -p "$OUT/SKSE/Plugins/Polyglot/Pfade" && cp "$P/SKSE/Plugins/Polyglot/Pfade/"*.json "$OUT/SKSE/Plugins/Polyglot/Pfade/"   # translations for Polyglot (soft dependency)
cp "$P/view/Pfade/index.html" "$OUT/PrismaUI/views/Pfade/"
# MCM page (MCM Helper / MCM Replacer, optional): config, defaults, texts, the page script and its source (GPL)
mkdir -p "$OUT/MCM/Config/Pfade" "$OUT/Interface/Translations" "$OUT/Scripts" "$OUT/Source/Scripts"
cp "$P/data/MCM/Config/Pfade/config.json" "$P/data/MCM/Config/Pfade/settings.ini" "$OUT/MCM/Config/Pfade/"
cp "$P/data/Interface/Translations/"Pfade_*.txt "$OUT/Interface/Translations/"
cp "$P/build/scripts/PF_MCM.pex" "$OUT/Scripts/"
cp "$P/papyrus/source/PF_MCM.psc" "$OUT/Source/Scripts/"
[ -d "$P/view/Pfade/icons" ] && mkdir -p "$OUT/PrismaUI/views/Pfade/icons" && cp "$P/view/Pfade/icons/"*.png "$OUT/PrismaUI/views/Pfade/icons/" && rm -f "$OUT/PrismaUI/views/Pfade/icons/_contact_sheet.png"
cp "$P/LICENSE.txt" "$P/README.txt" "$OUT/SKSE/Plugins/Pfade/"
cp "$P/native/src/MagelightUI_LICENSE.txt" "$OUT/SKSE/Plugins/Pfade/"
cd "$P/build" && rm -f "Pfade-$V.zip" && powershell -NoProfile -Command "Compress-Archive -Path 'Pfade\\*' -DestinationPath 'Pfade-$V.zip'"
echo "packaged: $P/build/Pfade-$V.zip"
