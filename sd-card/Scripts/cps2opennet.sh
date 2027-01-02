#!/bin/bash
# CPS2 Open Net: menu unico per la partita in LAN, la partita online e la prova da solo
F=${CPS2NET_ROOT:-/media/fat}; D=$F/cps2opennet; L=/tmp/cps2net_lan.ini
for f in cps2menu cps2opennet cps2test partita.sh prova.sh gioco.sh giochi.txt; do [ -f "$D/$f" ] || { echo "Manca il file $D/$f"; exit 1; }; done
# la prima volta riprende le impostazioni della versione con il nome vecchio (cps2net), senza toccare quei file
V=$F/cps2net; if [ -d "$V" ] && [ ! -f "$D/importato.txt" ]; then
    for f in gioco.txt online.ini server.ini; do [ ! -f "$V/$f" ] || cp "$V/$f" "$D/$f"; done; echo "impostazioni riprese da cps2net" > "$D/importato.txt"; sync
fi
T=$(cut -d. -f1 /proc/uptime)
"$D/cps2menu" "$D" "$F/_Arcade/cores/jtcps2opennet.rbf" "$L"
r=$?; export CPS2NET_APERTO=$(($(cut -d. -f1 /proc/uptime) - T))
case $r in
    10) CPS2NET_INI=$L bash "$D/partita.sh" ;;
    11) bash "$D/partita.sh" ;;
    12) bash "$D/prova.sh" ;;
    0) echo "Ciao" ;;
    *) echo "Il menu si e' chiuso con un errore" ;;
esac
