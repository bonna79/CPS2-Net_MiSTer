# gioco scelto nel menu (gioco.txt), cercato in giochi.txt: prepara GIOCO, NOME, ROM, ATTESA e M, il file MRA
GIOCO=$(head -n 1 "$D/gioco.txt" 2>/dev/null | tr -d '\r '); [ -n "$GIOCO" ] || GIOCO=ssf2xj
RIGA=$(tr -d '\r' < "$D/giochi.txt" | grep "^$GIOCO|" | head -n 1)
[ -n "$RIGA" ] || { echo "Gioco sconosciuto: $GIOCO. Sceglilo nel menu cps2opennet"; exit 1; }
IFS='|' read -r GIOCO NOME ROM ATTESA _ M <<< "$RIGA"; M="$F/_Arcade/$M"
VERSIONE=1.6
acceso() { cut -d. -f1 /proc/uptime; }                                        # secondi dall'accensione: l'orologio del MiSTer salta quando arriva l'ora da Internet
intestazione() {
    echo "pacchetto $VERSIONE, menu aperto da ${CPS2NET_APERTO:-?} s, MiSTer acceso da $(acceso) s"
    if grep -q 'address="0x3' "$M"; then echo "caricamento veloce"; else echo "caricamento diretto"; fi
}
# carica il gioco e aspetta che il core risponda. Se non parte salva lo stato del MiSTer in blocco.txt e riprova una volta con il caricamento
# diretto, piu' lento, che non passa dalla DDR3
carica() {                                                                    # carica <comando> <secondi>
    X="${M%/*}/diretto"; rm -rf "$X"; L=$M
    for n in 1 2; do
        if [ $n = 2 ]; then mkdir -p "$X"; L="$X/${M##*/}"; sed 's/ address="0x30000000"//' "$M" > "$L"; echo "riprovo con il caricamento diretto"; fi
        "$D/cps2test" clear
        timeout 5 bash -c 'echo "load_core $1" > "$2"' - "$L" "$1" || echo "il MiSTer non accetta il comando"
        t=$(acceso); m=$(( $2 < 20 ? $2 : 20 ))
        while [ $(($(acceso) - t)) -lt "${CPS2NET_MASSIMO:-$((90 * n))}" ]; do
            if "$D/cps2menu" pronto; then
                e=$(($(acceso) - t)); echo "ROM caricata dopo $e secondi"; r=$(($2 - e)); sleep $((r > m ? r : m)); rm -rf "$X"; return 0      # almeno 20 secondi per l'avvio del gioco
            fi; sleep 1
        done
        echo "tentativo $n: il gioco non e' partito dopo $(($(acceso) - t)) secondi"; stato "$n" >> "$D/blocco.txt" 2>&1; sync
    done
    rm -rf "$X"; return 1
}
stato() {                                                                     # che cosa sta facendo il programma del MiSTer
    echo "=== $(date) tentativo $1 gioco $GIOCO menu aperto da ${CPS2NET_APERTO:-?} s, acceso da $(cut -d' ' -f1 /proc/uptime) s"
    for g in 1 2; do
        for p in $(pidof MiSTer); do echo "-- MiSTer $p: $(tr '\0' ' ' < /proc/$p/cmdline)"
            for t in /proc/$p/task/*; do echo "${t##*/} stato $(cut -d' ' -f3,14,15 "$t/stat") attesa $(cat "$t/wchan" 2>/dev/null) chiamata $(cat "$t/syscall" 2>/dev/null)"; cat "$t/stack" 2>/dev/null; done
        done; sleep 2
    done
    for p in $(pidof MiSTer); do ls -l "/proc/$p/fd"; done
    top -b -n 1 | head -n 20; free; dmesg | tail -n 30
}
