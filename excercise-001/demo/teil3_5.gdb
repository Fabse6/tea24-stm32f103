# Musterlösung 001, Teil 3.5: Wo bleibt der Prozessor nach dem Sprung an 0 stehen?
#
# Terminal 1 (Hauptverzeichnis):
#   cmake --build --preset debug --target rollladen_ohne_pruefung
#   renode --disable-xwt --console excercise-001/demo/teil3_5.resc
# Terminal 2 (Hauptverzeichnis):
#   gdb-multiarch -x excercise-001/demo/teil3_5.gdb build/debug/excercise-001/rollladen_ohne_pruefung
#
# Die Taster drückt das Skript selbst über "monitor". Danach bleibt GDB
# interaktiv.

set pagination off
set confirm off
set language c++
target remote localhost:3333

tbreak *Reset_Handler
monitor sysbus.cpu Reset
maintenance flush register-cache
continue

echo \n=== 1. Unten ankommen: ES unten -> Unten, Aktion motor_aus ===\n
monitor sysbus.gpioPortC.endschalterUnten Press
break rollladen_naechster_zustand
continue
print aktuell
print ereignis
finish

echo \n=== 2. Taste runter im Zustand Unten: ignoriertes Ereignis ===\n
monitor sysbus.gpioPortC.tasteRunter Press
continue
print aktuell
print ereignis
print uebergangstabelle[aktuell][ereignis]
delete

echo \n=== 3. Weiterlaufen bis zum HardFault ===\n
break *HardFault_Handler
continue
echo \n--- info registers pc ---\n
info registers pc
info symbol $pc
echo \n--- bt ---\n
bt

echo \n=== 4. Was hat der Prozessor gesichert? (Exception-Frame) ===\n
echo r0 r1 r2 r3 / r12 lr pc xpsr:\n
x/8wx $sp
set $frame = (unsigned*)$sp
printf "gesicherter pc = 0x%08x  <- hier wurde der Fault erkannt (Renode: der blx; echte Hardware: 0x0)\n", $frame[6]
printf "gesicherter lr = 0x%08x  <- Rücksprungadresse nach dem blx\n", $frame[5]
info symbol ($frame[5] & ~1)
info line *($frame[5] & ~1)
echo Exception-Nummer (xpsr & 0x1ff), 3 = HardFault:\n
print $xpsr & 0x1ff

echo \n=== 5. Warum? Fault-Statusregister ===\n
printf "CFSR = 0x%08x  (UFSR Bit 17 INVSTATE: Thumb-Bit fehlte)\n", *(unsigned*)0xE000ED28
printf "HFSR = 0x%08x  (Bit 30 FORCED: UsageFault zum HardFault eskaliert)\n", *(unsigned*)0xE000ED2C
echo \nWas liegt an Adresse 0? (echte Hardware: Abbild der Vektortabelle; Renode: nichts eingeblendet, liest 0)\n
x/2wx 0
delete
