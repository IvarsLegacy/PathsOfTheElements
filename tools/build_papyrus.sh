#!/bin/sh
# Compiles papyrus/source/*.psc to build/scripts/*.pex with the Creation Kit's Papyrus compiler (stubs for SkyUI / MCM Helper parents),
# then removes the builder's account and machine name from the .pex header. Usage: sh tools/build_papyrus.sh
set -e
P="$(cd "$(dirname "$0")/.." && pwd -W)"
GAME="${SKYRIM_DIR:-C:/Steam/steamapps/common/Skyrim Special Edition}"
mkdir -p "$P/build/scripts"
for f in "$P"/papyrus/source/*.psc; do
	"$GAME/Papyrus Compiler/PapyrusCompiler.exe" "$(basename "$f")" -f="TESV_Papyrus_Flags.flg" \
		-i="$P/papyrus/source;$P/papyrus/stubs;$GAME/Data/Source/Scripts" -o="$P/build/scripts" | tail -1
done
python -I "$P/tools/pex_clean.py" "$P"/build/scripts/*.pex
