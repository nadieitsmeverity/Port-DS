#!/bin/bash
# Se ejecuta dentro del contenedor devkitpro/devkitarm
set -e
dkp-pacman -Sy --noconfirm nds-examples >/dev/null 2>&1 || true
EX=/opt/devkitpro/examples/nds
MK=$(find "$EX" -maxdepth 3 -type f -name Makefile 2>/dev/null | grep -E '/templates/(arm9_only|arm9)/' | head -1 || true)
if [ -z "$MK" ]; then
  echo "No encontre la plantilla oficial de libnds. Plantillas disponibles:"; find "$EX" -maxdepth 2 -type d 2>/dev/null | head -50; exit 1
fi
echo "Usando plantilla: $MK"
W=/tmp/b/MomosDS
rm -rf /tmp/b; mkdir -p $W
cp -r "$(dirname "$MK")"/. $W/
cd $W
rm -rf source data gfx include audio nitrofiles 2>/dev/null || true
mkdir -p source data
cp /project/source/* source/
cp /project/data/* data/
sed -i -E 's/^TARGET[[:space:]]*:=.*/TARGET := MomosDS/; s/^SOURCES[[:space:]]*:=.*/SOURCES := source/; s/^DATA[[:space:]]*:=.*/DATA := data/; s/^GRAPHICS[[:space:]]*:=.*/GRAPHICS :=/; s/^INCLUDES[[:space:]]*:=.*/INCLUDES := source/; s/^AUDIO[[:space:]]*:=.*/AUDIO :=/; s/^NITRODATA[[:space:]]*:=.*/NITRODATA :=/' Makefile
make -j2
mkdir -p /project/out
cp -v *.nds /project/out/
