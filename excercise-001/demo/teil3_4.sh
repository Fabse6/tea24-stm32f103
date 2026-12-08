#!/bin/bash
# Musterlösung 001, Teil 3.4: Funktionszeiger in der Übergangstabelle.
# Aufruf aus dem Hauptverzeichnis (nach dem Debug-Build):
#   bash excercise-001/demo/teil3_4.sh
set -e
cd "$(dirname "$0")/../.."

ELF=build/debug/excercise-001/rollladen
TAB="'(anonymous namespace)::uebergangstabelle'"

echo "=== nm: Adressen der Aktionen und der Tabelle ==="
arm-none-eabi-nm -C -S -n "$ELF" | grep -E 'motor_hoch|motor_runter|motor_aus|fehler_melden|uebergangstabelle'

echo
echo "=== GDB: Inhalt der Tabelle (ohne laufendes Ziel, direkt aus der ELF-Datei) ==="
gdb-multiarch -q -batch \
    -ex "p sizeof($TAB)" \
    -ex "p sizeof($TAB[0][0])" \
    -ex "p $TAB[0][0]" \
    -ex "p $TAB[0][1]" \
    -ex "p $TAB[1][2]" \
    -ex "x/4wx &$TAB" \
    "$ELF"

echo
echo "=== Der Automat auf dem PC, ohne board.cpp (Zum Nachdenken) ==="
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
g++ -std=c++17 -Wall -Wextra -I excercise-001/src \
    excercise-001/demo/pc_test.cpp excercise-001/src/rollladen.cpp -o "$TMP/pc_test"
"$TMP/pc_test"
