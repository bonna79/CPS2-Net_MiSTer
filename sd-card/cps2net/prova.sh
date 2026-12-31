#!/bin/bash
# Prova dei salvataggi e del rollback su un solo MiSTer. Risultato in /media/fat/cps2net/risultato.txt
D=/media/fat/cps2net
M="/media/fat/_Arcade/CPS2 rollback test - SSF2X.mra"
R=$D/risultato.txt
if [ "$1" != avviato ]; then
    for f in "$M" /media/fat/_Arcade/cores/jtcps2net.rbf "$D/cps2test"; do [ -f "$f" ] || { echo "Manca il file: $f"; exit 1; }; done
    echo "Ora parte il gioco. La prova comincia dopo 45 secondi e dura un minuto."
    setsid nohup bash "$0" avviato > /dev/null 2>&1 < /dev/null &
    sleep 3; exit 0
fi
{
    date
    "$D/cps2test" clear
    echo "load_core $M" > /dev/MiSTer_cmd
    sleep 45
    "$D/cps2test" run 60 3
    echo "uscita $?"
} > "$R" 2>&1
sync
