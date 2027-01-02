#!/bin/bash
# Partita fra due MiSTer. La avvia Scripts/cps2opennet.sh; impostazioni in online.ini, risultato in risultato_online.txt
F=${CPS2NET_ROOT:-/media/fat}; D=$F/cps2opennet; I=${CPS2NET_INI:-$D/online.ini}; R=$D/risultato_online.txt; J=/tmp/cps2net_match.json
. "$D/gioco.sh"; CMD=${CPS2NET_CMD:-/dev/MiSTer_cmd}; W=${CPS2NET_WAIT:-$ATTESA}
val() { grep -i "^[[:space:]]*$1[[:space:]]*=" "$I" | tail -n 1 | cut -d= -f2- | tr -d '\r' | sed 's/^[[:space:]]*//; s/[[:space:]]*$//'; }
no() { echo; echo "NON PARTITO: $1"; exit 1; }
for f in "$M" "$F/_Arcade/cores/jtcps2opennet.rbf" "$D/cps2test" "$D/cps2opennet" "$I"; do [ -f "$f" ] || no "manca il file $f"; done
G=$(val GIOCATORE); A=$(val IP_AMICO); P=$(val PORTA); PA=$(val PORTA_AMICO); K=$(val PAROLA); PA=${PA:-$P}; RI=$(val RELAY); RP=$(val PORTA_RELAY); RT=$(val GETTONE)
[ "$G" = 1 ] || [ "$G" = 2 ] || no "nel menu, Online con IP: GIOCATORE deve essere 1 o 2"
[ -n "$RI" ] || [[ $A =~ ^[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}$ ]] || no "nel menu, Online con IP: IP amico deve essere un indirizzo come 93.45.10.20"
for p in "$P" "$PA"; do [[ $p =~ ^[0-9]{4,5}$ ]] && [ "$p" -ge 1024 ] && [ "$p" -le 65535 ] || no "nel menu, Online con IP: Porta UDP deve essere un numero fra 1024 e 65535"; done
[ ${#K} -ge 8 ] || no "nel menu, Online con IP: Parola deve avere almeno 8 caratteri, uguale per tutti e due"
KEY=$(printf %s "$K" | sha256sum | cut -c1-64); [ ${#KEY} = 64 ] || no "sha256sum non funziona"
if [ "$1" != avviato ]; then
    echo "CPS2 Open Net $VERSIONE. $NOME, giocatore $G. Ora parte il gioco, poi il MiSTer cerca il tuo amico per 10 minuti."
    echo "Il caricamento dura un minuto o due. Poi segui gli avvisi sull'immagine: SINCRONIZZATI, 3, 2, 1."
    setsid nohup bash "$0" avviato > /dev/null 2>&1 < /dev/null &
    sleep 3; exit 0
fi
conta() {                                                                     # contatori della scheda di rete e del sistema, per capire dove si perdono i pacchetti
    for d in /sys/class/net/eth*; do [ -d "$d" ] || continue; echo "rete $1 ${d##*/} velocita $(cat "$d/speed" 2>/dev/null) duplex $(cat "$d/duplex" 2>/dev/null)"
        for c in "$d"/statistics/*; do v=$(cat "$c" 2>/dev/null); [ "${v:-0}" = 0 ] || printf '%s=%s ' "${c##*/}" "$v"; done; echo; done
    echo "mac $(cat /sys/class/net/eth0/address 2>/dev/null) partita $(grep -c "198\.18\." /proc/net/fib_trie 2>/dev/null) vicini $(grep -c "0x2" /proc/net/arp 2>/dev/null)"
    grep '^Udp:' /proc/net/snmp; echo "irq $(grep -i eth /proc/interrupts | tr -s ' ')"
}
for p in $(pidof cps2opennet cps2net); do kill "$p"; done; sleep 1                       # una partita precedente ancora aperta
umask 077
PEER="{\"ip\":\"$A\",\"port\":$PA}"; REL=null
if [ -n "$RI" ]; then PEER=null; REL="{\"ip\":\"$RI\",\"port\":$RP,\"token\":\"$RT\"}"; fi      # stanza: tutto passa dal server, che nasconde gli indirizzi
cat > "$J" <<X
{"version":1,"match_id":"diretta","game":"$GIOCO","rom_sha256":"$(printf %s "$GIOCO" | sha256sum | cut -c1-64)","player":$G,"local_port":$P,"peer":$PEER,"relay":$REL,"key":"$KEY","delay":0}
X
{
    date; echo "giocatore $G, gioco $GIOCO"
    rm -f "$D/online_stats.json"                                             # i numeri della partita prima non devono finire in questo risultato
    intestazione
    carica "$CMD" "$W"
    conta prima
    CPSNET_SETUP_MS=600000 CPSNET_STATS=$D/online_stats.json "$D/cps2opennet" "$J"
    echo "uscita $?"
    conta dopo
    [ -f "$D/online_stats.json" ] && cat "$D/online_stats.json"
    date
} > "$R" 2>&1
rm -f "$J" "$J.result"; sync
