#!/bin/bash
# Musterlösung 001, Teil 2: Wo liegen Tabelle und Merker?
# Aufruf aus dem Hauptverzeichnis (nach dem Debug-Build):
#   bash excercise-001/demo/teil2.sh
#
# Teil A schaut in die fertige Firmware. Teil B übersetzt rollladen.cpp
# zusätzlich OHNE "const" in einen temporären Ordner, mit -O0 (wie Debug) und -O3 (wie Release).
# Ihre Quelldatei bleibt dabei unverändert.
set -e
cd "$(dirname "$0")/../.."

ELF=build/debug/excercise-001/rollladen
SRC=excercise-001/src/rollladen.cpp
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

echo "=== A: Debug-Build, wie er ist ==="
echo "--- nm: Adresse, Größe, Typ, Name"
arm-none-eabi-nm -C -S -n "$ELF" | grep -E 'uebergang|motor_je|name_je|gemeldet'
echo "--- size: Ausgabeabschnitte (Adressen hex)"
arm-none-eabi-size -A -x "$ELF" | grep -E '^\.(isr_vector|text|data|bss) '

echo
echo "=== B: rollladen.cpp ohne 'const' vor uebergangstabelle ==="
sed 's/^const Zustand uebergangstabelle/Zustand uebergangstabelle/' "$SRC" > "$TMP/ohne_const.cpp"
for opt in -O0 -O3; do
    arm-none-eabi-g++ -mcpu=cortex-m3 -mthumb -fdata-sections -fno-exceptions -fno-rtti \
        $opt -I excercise-001/src -c "$TMP/ohne_const.cpp" -o "$TMP/ohne_const$opt.o"
    echo "--- $opt: Abschnitt der Tabelle in der Objektdatei"
    arm-none-eabi-objdump -t -C "$TMP/ohne_const$opt.o" | grep uebergang
done
