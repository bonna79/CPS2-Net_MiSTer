#!/bin/bash
# Prova dei salvataggi e del rollback su un solo MiSTer, con il gioco scelto nel menu. Risultato in cps2opennet/risultato.txt
F=${CPS2NET_ROOT:-/media/fat}; D=$F/cps2opennet; R=$D/risultato.txt; . "$D/gioco.sh"; W=${CPS2NET_WAIT:-$ATTESA}
if [ "$1" != avviato ]; then
    for f in "$M" "$F/_Arcade/cores/jtcps2opennet.rbf" "$D/cps2test"; do [ -f "$f" ] || { echo "Manca il file: $f"; exit 1; }; done
    echo "CPS2 Open Net $VERSIONE. $NOME. Ora parte il gioco. Il caricamento dura un minuto o due, poi la prova dura un minuto."
    setsid nohup bash "$0" avviato > /dev/null 2>&1 < /dev/null &
    sleep 3; exit 0
fi
{
    date; echo "gioco $GIOCO"; intestazione
    carica "${CPS2NET_CMD:-/dev/MiSTer_cmd}" "$W"
    "$D/cps2test" run 60 3
    echo "uscita $?"
} > "$R" 2>&1
sync
