#!/bin/bash
# CPS2 NET: menu unico per la partita in LAN, la partita online e la prova da solo
F=${CPS2NET_ROOT:-/media/fat}; D=$F/cps2net; L=/tmp/cps2net_lan.ini
for f in cps2menu cps2net cps2test partita.sh prova.sh; do [ -f "$D/$f" ] || { echo "Manca il file $D/$f"; exit 1; }; done
"$D/cps2menu" "$D" "$F/_Arcade/cores/jtcps2net.rbf" "$L"
case $? in
    10) CPS2NET_INI=$L bash "$D/partita.sh" ;;
    11) bash "$D/partita.sh" ;;
    12) bash "$D/prova.sh" ;;
    0) echo "Ciao" ;;
    *) echo "Il menu si e' chiuso con un errore" ;;
esac
