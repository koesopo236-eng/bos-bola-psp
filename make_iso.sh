#!/bin/sh
# Membuat folder PSP_GAME (BosBola_folder) dan BosBola.iso dari hasil "make" (butuh BosBola.prx dan PARAM.SFO).
# Pakai:  make && sh make_iso.sh
set -e
[ -f BosBola.prx ] || { echo "BosBola.prx belum ada. Jalankan 'make' dulu."; exit 1; }
[ -f PARAM.SFO ]   || { echo "PARAM.SFO belum ada. Jalankan 'make' dulu."; exit 1; }
rm -rf iso_root && mkdir -p iso_root/PSP_GAME/SYSDIR iso_root/PSP_GAME/USRDIR
cp BosBola.prx iso_root/PSP_GAME/SYSDIR/EBOOT.BIN
cp BosBola.prx iso_root/PSP_GAME/SYSDIR/BOOT.BIN
cp PARAM.SFO iso_root/PSP_GAME/PARAM.SFO
[ -f ICON0.PNG ] && cp ICON0.PNG iso_root/PSP_GAME/ICON0.PNG || true
[ -f pemain.csv ] && cp pemain.csv iso_root/PSP_GAME/USRDIR/pemain.csv || true
printf 'ULJS00000|0000000000000000|0001|1' > iso_root/UMD_DATA.BIN
rm -rf BosBola_folder && cp -r iso_root BosBola_folder
echo "Folder siap: BosBola_folder/PSP_GAME (bisa dibuka langsung di PPSSPP)"
if command -v genisoimage >/dev/null 2>&1; then MK=genisoimage; elif command -v mkisofs >/dev/null 2>&1; then MK=mkisofs; else echo "genisoimage/mkisofs tidak ada, ISO dilewati."; exit 0; fi
$MK -iso-level 4 -xa -A "BOS BOLA" -V "BOSBOLA" -sysid "PSP GAME" -volset "" -p "" -publisher "" -o BosBola.iso iso_root
echo "Selesai: BosBola.iso"
