#!/bin/sh
# usage: run.sh hdl_dump test_ps2hdd boot.kelf
# Attaches two disk images (no real disk is involved) and tests against them.
set -eu
HDL=$1 PS2HDD=$2 KELF=$3
HERE=$(cd "$(dirname "$0")" && pwd)
TMP=$(mktemp -d) A= B=
cleanup() {
    for d in $A $B; do hdiutil detach "$d" -force >/dev/null 2>&1 || true; done
    rm -rf "$TMP"
}
trap cleanup EXIT
fail() { echo "FAILED: $*" >&2; exit 1; }
attach() { # name, size: prints /dev/diskN
    mkfile -n "$2" "$TMP/$1.img"
    hdiutil attach -nomount -noverify -imagekey diskimage-class=CRawDiskImage "$TMP/$1.img" | awk 'NR==1 {print $1}'
}
export HOME="$TMP" # hdl_dump keeps a settings file there
cd "$TMP"

A=$(attach a 12g) B=$(attach b 20g)
case "$A$B" in /dev/disk*/dev/disk*) ;; *) fail "could not attach the images" ;; esac
HA="hdd${A#/dev/disk}:" HB="hdd${B#/dev/disk}:"

echo "== list of disks"
"$HDL" query | tee query.txt
grep -q "$HA 12288 MB$" query.txt || fail "blank disk not listed"
BOOT=$(diskutil info -plist / | plutil -extract ParentWholeDisk raw - 2>/dev/null || true)
grep -q "hdd0:" query.txt && fail "internal disk listed"
"$HDL" toc hdd0: >/dev/null 2>&1 && fail "internal disk accepted"
"$HDL" toc /dev/disk0 >/dev/null 2>&1 && fail "internal disk accepted"
[ -z "$BOOT" ] || { "$HDL" toc "/dev/$BOOT" >/dev/null 2>&1 && fail "startup disk accepted"; }

echo "== partitions and files"
"$PS2HDD" "/dev/r${A#/dev/}" "/dev/r${B#/dev/}" "$KELF" "$TMP" >shell.log 2>&1 || { tail -40 shell.log; fail "test_ps2hdd"; }
tail -1 shell.log
"$HDL" query | grep -c "formatted Playstation 2 HDD" | grep -qx 2 || fail "formatted disks not recognised"

echo "== games"
cp "$KELF" boot.kelf
python3 -I "$HERE/make_iso.py" game1.iso SLUS_111.11 40
python3 -I "$HERE/make_iso.py" game2.iso SLES_222.22 300
echo nonsense >bad.iso
"$HDL" cdvd_info2 game1.iso | tee info.txt
grep -q '^DVD.*"SLUS_111.11"' info.txt || fail "cdvd_info2"
"$HDL" cdvd_info2 bad.iso >/dev/null 2>&1 && fail "accepted something that is not a game"
"$HDL" inject_dvd "$HA" 'Pokémon & "Friends"' game1.iso SLUS_111.11 '*u4' >/dev/null
"$HDL" inject_dvd "$HA" "Second Game" game2.iso SLES_222.22 '*u4' >/dev/null
"$HDL" hdl_toc "$HA" | tee toc.txt
grep -q 'Pokémon & "Friends"' toc.txt || fail "hdl_toc"
"$HDL" dump "Second Game@$HA" out.iso >/dev/null
cmp game2.iso out.iso || fail "the extracted game is different"
"$HDL" modify "$HA" "Second Game" "Renamed" >/dev/null
"$HDL" modify_header "$HA" "Renamed" >/dev/null
"$HDL" copy_hdd "$HA" "$HB" yy >/dev/null
rm out.iso
"$HDL" dump "Renamed@$HB" out.iso >/dev/null
cmp game2.iso out.iso || fail "the copied game is different"
"$HDL" toc "$HA" >/dev/null || fail "partition table damaged"
"$HDL" toc "$HB" >/dev/null || fail "partition table damaged"
echo "all passed"
