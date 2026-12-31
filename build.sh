#!/bin/bash
# usage: PSPDEV=/path/to/pspdev ./build.sh FOLDER_WITH_THE_SWFS   (or the three files)
set -e
cd "$(dirname "$0")"; [ $# -gt 0 ] || { sed -n 2p "$0"; exit 1; }
args=(); for a in "$@"; do args+=("$(cd "$OLDPWD" && realpath "$a")"); done
export PSPDEV=${PSPDEV:-/usr/local/pspdev} PATH="${PSPDEV:-/usr/local/pspdev}/bin:$PATH"
W=$PWD/build; export PF_WORK=$W FFDEC=${FFDEC:-$W/ffdec}; mkdir -p "$W"
for t in java javac python3 ffmpeg gcc psp-config; do command -v $t >/dev/null || { echo "missing: $t (see README.md)"; exit 1; }; done
python3 -c 'import numpy,scipy,PIL,imagequant,cairo' || { echo "run: pip install -r tools/requirements.txt"; exit 1; }
if [ ! -f "$FFDEC/ffdec.jar" ]; then
  curl -L --fail -o "$W/ffdec.zip" https://github.com/jindrapetrik/jpexs-decompiler/releases/download/version26.5.0/ffdec_26.5.0.zip
  unzip -q -o "$W/ffdec.zip" -d "$FFDEC"
fi
# lettering uses the fonts in tools/fonts, plus DejaVu Serif from the system
printf '<fontconfig><include ignore_missing="yes">/etc/fonts/fonts.conf</include><dir>%s</dir><cachedir>%s</cachedir></fontconfig>' "$PWD/tools/fonts" "$W/fontcache" > "$W/fonts.conf"
export FONTCONFIG_FILE=$W/fonts.conf
echo "== original games"; python3 tools/prepare.py "${args[@]}"
gcc -O2 -shared -fPIC -o "$W/imac.so" tools/imac.c
javac -cp "$FFDEC/lib/*" -d "$W" tools/Render.java
echo "== converting (a few minutes, needs about 6 GB of RAM)"; python3 tools/conv.py
gcc -O2 -w -DHOSTDBG -o "$W/host" src/host.c src/pf.c -lz -lm
python3 tools/icons.py
echo "== PSP"; make -C src clean >/dev/null; make -C src
D=dist/PSP/GAME/PowerfoxRedemption; mkdir -p $D; cp src/EBOOT.PBP "$W"/data/{game,tex,snd}.dat $D/
echo "done: $D"
