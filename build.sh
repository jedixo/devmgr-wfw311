#!/bin/bash
# build.sh: DEVMGR.386 and DEVMGR.CPL (Open Watcom v2 + NASM, Git Bash on Windows), and PCIIDS.DAT from pci.ids
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WAT=$(cygpath -u "${WATCOM_DIR:-/c/WATCOM}")
export WATCOM=$(cygpath -w "$WAT")
export INCLUDE="$WATCOM\\h;$WATCOM\\h\\win"
export PATH=$WAT/binnt64:$WAT/binnt:$(cygpath -u "${NASM_DIR:-/c/NASM}"):$PATH
O=$HERE/obj
mkdir -p "$O"
cd "$HERE"
wcc386 -q -bt=windows -mf -s -zl -ox -wx -zp4 -ei -nt=_LTEXT -nc=CODE -fo="$(cygpath -w "$O")/devmgr.obj" devmgr.c
nasm -f obj -o "$O/dment.obj" dment.asm
OW=$(cygpath -w "$O")
cat > "$O/devmgr.lnk" <<LNK
format windows vxd
name $OW\DEVMGR.386
option nodefaultlibs, quiet, offset=0, map=$OW\devmgr.map
option description 'Device Manager support for Windows for Workgroups 3.11'
segment _LTEXT preload nondiscardable
segment _LDATA preload nondiscardable
export DEVMGR_DDB.1
file $OW\dment.obj
file $OW\devmgr.obj
LNK
wlink @"$OW\devmgr.lnk"
python "$HERE/fixle.py" "$O/DEVMGR.386"
cp "$O/DEVMGR.386" "$HERE/DEVMGR.386"
if [ -f dmcpl.c ]; then
  python mkpciids.py pci.ids PCIIDS.DAT
  [ -f dmicons.py ] && python dmicons.py
  wcc -q -3 -bt=windows -ml -zu -zW -s -ox -wx -we dmcpl.c
  wcc -q -3 -bt=windows -ml -zu -zW -s -ox -wx -we dmhw.c
  wcc -q -3 -bt=windows -ml -zu -zW -s -ox -wx -we dmset.c
  wrc -q -bt=windows -r dmcpl.rc -fo=dmcpl.res
  cat > dmcpl.lnk <<LNK
system windows_dll
name devmgr.cpl
file dmcpl.obj
file dmhw.obj
file dmset.obj
option quiet, modname=DEVMGR, description 'System (Device Manager)'
option resource=dmcpl.res
segment type code preload fixed
LNK
  wlink @dmcpl.lnk
fi
echo built
