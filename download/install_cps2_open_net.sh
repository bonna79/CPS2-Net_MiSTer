#!/bin/bash
# CPS2 Open Net: installazione e aggiornamento. Lo stesso file e' anche l'installatore, install_cps2_open_net.sh
#   senza parole    installa da zero, oppure aggiorna o ripara quello che c'e'
#   controlla       per il menu: dice se esiste una versione piu' recente, non scrive niente sulla SD
#   aggiorna        come senza parole, ma la conferma e' gia' stata data nel menu
#   ripara          rimette a posto un aggiornamento interrotto a meta', senza Internet
# Regole: tocca solo i file elencati in ammesso(), non cancella mai file di altri, non sovrascrive le impostazioni, e prima di
# sostituire qualcosa ha gia' scaricato e verificato tutto e ha una copia dei file vecchi.
F=${CPS2NET_ROOT:-/media/fat}; D=$F/cps2opennet; W=$D/.aggiorna
FONTE=${CPS2NET_FONTE:-https://github.com/bonna79/CPS2-Net_MiSTer/raw/prova-2.0/download}
T=; MODO=${1:-installa}; export LC_ALL=C

# testi: dal menu li traduce cps2menu (CPS2NET_MOSTRA); da soli sono in italiano, in inglese, o in tutte e due se la lingua non e' ancora scelta
L=; if [ -z "$CPS2NET_MOSTRA" ]; then L=tutte; [ ! -f "$D/lingua.txt" ] || IFS= read -r -n 2 L < "$D/lingua.txt"; fi; [ "$L" != it ] || L=
# inglese, scritto da program/tools/lingue.py
INGLESE="
Cerco l'ultima versione...|Looking for the latest version...
Versione installata: %s|Installed version: %s
Ultima versione:     %s|Latest version:    %s
Scarico la versione %s...|Downloading version %s...
Verifico i file scaricati...|Checking the downloaded files...
File giusti: %s|Files right: %s
Copio i file sulla scheda SD...|Copying the files to the SD card...
Rileggo e verifico le copie...|Reading back and checking the copies...
Sostituisco i file. NON SPEGNERE|Replacing the files. DO NOT POWER OFF
Ultima verifica...|Last check...
FATTO: CPS2 Open Net %s|DONE: CPS2 Open Net %s
File cambiati: %s|Files changed: %s
ORA RIAVVIA IL MISTER.|NOW RESTART THE MISTER.
E' tutto a posto: niente da fare.|Everything is in order: nothing to do.
Hai gia' una versione piu' recente.|You already have a newer version.
Non cambio niente.|I change nothing.
Aspetto l'ora da Internet...|Waiting for the time from the Internet...
Un aggiornamento si era fermato a meta'.|An update had stopped half way.
Rimetto i file di prima...|Putting the old files back...
Fatto.|Done.
Ho rimesso i file di prima.|I have put the old files back.
Non riesco a rimettere tutti i file di prima: riavvia e lancia install_cps2_open_net.|I cannot put all the old files back: restart and run install_cps2_open_net.
Non e' cambiato niente.|Nothing has changed.
Non e' cambiato niente. Riprova.|Nothing has changed. Try again.
Non e' cambiato niente. Controlla la scheda SD.|Nothing has changed. Check the SD card.
Controlla la rete e riprova.|Check the network and try again.
Controlla il cavo di rete e riprova fra un minuto.|Check the network cable and try again in a minute.
Riprova piu' tardi.|Try again later.
Riavvia il MiSTer e riprova.|Restart the MiSTer and try again.
Chiudi il gioco, poi riprova.|Close the game, then try again.
Lancia update_all, che aggiorna i certificati, e riprova.|Run update_all, which updates the certificates, and try again.
Scarica install_cps2_open_net.sh da GitHub.|Download install_cps2_open_net.sh from GitHub.
Aggiorna il Linux del MiSTer con update_all.|Update the MiSTer Linux with update_all.
Servono %s MB liberi.|%s MB free are needed.
Le copie sono in cps2opennet/.aggiorna. Scrivi una Issue su GitHub.|The copies are in cps2opennet/.aggiorna. Open an Issue on GitHub.
FERMATO: %s|STOPPED: %s
Internet non risponde|the Internet does not answer
file non trovato su GitHub|file not found on GitHub
memoria temporanea piena|temporary memory full
connessione sicura non riuscita|secure connection failed
scaricamento interrotto (%s)|download interrupted (%s)
file scaricato non valido|downloaded file not valid
risposta di GitHub non valida|answer of GitHub not valid
elenco dei file rovinato|list of files damaged
serve l'installatore nuovo|the new installer is needed
manca l'ora da Internet|no time from the Internet
poco spazio sulla scheda SD|not enough room on the SD card
non riesco a scrivere sulla scheda SD|cannot write on the SD card
la scheda SD non ha scritto bene|the SD card did not write properly
non riesco a copiare i file vecchi|cannot copy the old files
il file scaricato e' rovinato|the downloaded file is damaged
il file scaricato non si apre|the downloaded file does not open
un aggiornamento e' gia' in corso|an update is already running
c'e' una partita o il menu aperto|a match or the menu is open
manca il programma %s|the program %s is missing
%s e' una cartella|%s is a folder
%s non e' una cartella|%s is not a folder
file rovinato: %s|damaged file: %s
il pacchetto contiene file in piu'|the package has extra files
non riesco a sostituire %s|cannot replace %s
verifica finale non riuscita: %s|final check failed: %s
non riesco a rimettere tutti i file|cannot put all the files back
ROM non trovate in games/mame:|ROMs not found in games/mame:
Non sono incluse: copiale tu.|They are not included: copy them yourself.
nessuna|none
Installo CPS2 Open Net %s?|Install CPS2 Open Net %s?
File mancanti o diversi: %s. Li riparo?|Missing or different files: %s. Repair them?
Aggiorno alla versione %s?|Update to version %s?
Tasto 1 o Invio: si|Button 1 or Enter: yes
Tasto 2 o Esc: no|Button 2 or Esc: no
Non ho cambiato niente.|I have changed nothing.
non trovo la scheda SD in %s|no SD card found in %s
"
# fine inglese
inglese() { local a b x; while IFS='|' read -r a b; do case $a in
    "$1") echo "$b"; return 0 ;;
    *%s*) x=${a%%\%s*}; a=${a#*\%s}; if [[ -n $x$a && $1 == "$x"*"$a" ]]; then x=${1#"$x"}; x=${x%"$a"}; echo "${b%%\%s*}$(inglese "$x")${b#*\%s}"; return 0; fi ;; esac; done <<< "$INGLESE"; echo "$1"; }
scrivi() { local e; if [ -z "$L" ]; then echo "$1"; return 0; fi; e=$(inglese "$1"); if [ "$L" != tutte ]; then echo "$e"; elif [ "$e" = "$1" ]; then echo "$1"; elif [ $((${#1} + ${#e})) -lt 75 ]; then echo "$1 / $e"; else echo "$1"; echo "$e"; fi; return 0; }
dice() { [ "$MODO" = controlla ] || scrivi "$*"; }
basta() { if [ "$MODO" = controlla ]; then echo "ERRORE $1"; else echo; scrivi "FERMATO: $1"; [ -z "$2" ] || scrivi "$2"; fi; exit 1; }
pulisci() { case $T in /tmp/cps2opennet.*) rm -rf "${T:?}" ;; esac; }
lavoro_via() { case $W in */cps2opennet/.aggiorna) rm -rf "${W:?}" ;; esac; sync; }      # solo la nostra cartella di lavoro
niente() { lavoro_via; basta "$1" "Non e' cambiato niente.${2:+ $2}"; }
dim() { stat -c %s "$1" 2>/dev/null; }
somma() { local x; x=$(sha256sum < "$1" 2>/dev/null) && echo "${x%% *}"; }
giusto() { [ -f "$1" ] && [ ! -L "$1" ] && [ "$(dim "$1")" = "$3" ] && [ "$(somma "$1")" = "$2" ]; }    # giusto <file> <sha256> <byte>

# gli unici posti in cui questo programma puo' scrivere
ammesso() {
    local n=${1##*/}; [[ $1 != *..* && $1 != *//* && $1 != *\\* && $1 != *\|* && $n != .* ]] || return 1
    case $1 in
        Scripts/cps2opennet.sh | _Arcade/cores/jtcps2opennet.rbf) return 0 ;;
        "_Arcade/_CPS2 Open Net/"*.mra) [[ ${1#_Arcade/_CPS2 Open Net/} != */* ]] ;;
        cps2opennet/*) [[ ${1#cps2opennet/} =~ ^[A-Za-z0-9_-]+(\.[a-z]+)?$ ]] ;;
        *) return 1 ;;
    esac
}
personale() { case ${1,,} in cps2opennet/gioco.txt | cps2opennet/online.ini | cps2opennet/server.ini | cps2opennet/lingua.txt | cps2opennet/importato.txt | cps2opennet/mac* | cps2opennet/risultato* | cps2opennet/online_stats.json | cps2opennet/blocco.txt | cps2opennet/diagnostica.txt) return 0 ;; esac; return 1; }

# versioni: numeri separati da punti; 2.10 viene dopo 2.9, 2.0-prova1 viene prima di 2.0
versione_buona() { [[ $1 =~ ^[0-9]{1,4}(\.[0-9]{1,4}){1,2}(-[a-z]+[0-9]{0,4})?$ ]]; }
installata() { local v; v=$(sed -n 's/^VERSIONE=\([^ ]*\).*$/\1/p' "$D/gioco.sh" 2>/dev/null | tr -d '\r"' | head -n 1); versione_buona "$v" && echo "$v"; }
piu_recente() {                                                               # piu_recente A B: A viene dopo B
    local a b i x y; IFS=. read -r -a a <<< "${1%%-*}"; IFS=. read -r -a b <<< "${2%%-*}"
    for i in 0 1 2; do x=$((10#${a[i]:-0})); y=$((10#${b[i]:-0})); [ $x = $y ] || { [ $x -gt $y ]; return; }; done
    [[ $1 != *-* && $2 = *-* ]] && return 0; [[ $1 = *-* && $2 = *-* ]] || return 1
    x=${1##*-}; y=${2##*-}; x=${x//[a-z]/}; y=${y//[a-z]/}; [ $((10#${x:-0})) -gt $((10#${y:-0})) ]
}

occupato() {                                                                  # il menu, una partita o una prova in corso
    local p c; for p in /proc/[0-9]*; do c=$({ tr '\0' ' ' < "$p/cmdline"; } 2>/dev/null)
        case $c in *cps2opennet/partita.sh* | *cps2opennet/prova.sh* | *cps2opennet/cps2opennet\ /* | *cps2opennet/cps2menu\ /*) return 0 ;; esac; done; return 1
}

# ---- scaricamento ----
orologio() {                                                                  # all'accensione il MiSTer e' nel 1970 finche' non arriva l'ora: senza, i certificati non valgono
    local n=0; while [ "$(date +%Y)" -lt 2024 ]; do [ $n -lt "${CPS2NET_ORA:-30}" ] || basta "manca l'ora da Internet" "Controlla il cavo di rete e riprova fra un minuto."; [ $n != 0 ] || dice "Aspetto l'ora da Internet..."; sleep 1; n=$((n + 1)); done
}
scarica() {                                                                   # scarica <nome> <file> <massimo byte>
    local c r=1 P='=https' prova; case $FONTE in http://*) P='=http' ;; esac           # http solo per le prove
    for c in "$F/Scripts/.config/downloader/cacert.pem" ""; do
        if [ -n "$c" ]; then [ -s "$c" ] || continue; prova=(--cacert "$c"); else prova=(); fi
        curl -q -fsSL --proto "$P" --proto-redir "$P" --connect-timeout 15 --speed-limit 500 --speed-time 30 --retry 2 --max-filesize "$3" "${prova[@]}" -o "$2" "$FONTE/$1" 2> "$T/curl.txt"; r=$?
        case $r in 35 | 51 | 58 | 59 | 60 | 77 | 82 | 83) ;; *) break ;; esac             # solo per i certificati prova anche con quelli del sistema
    done
    case $r in
        0) [ -s "$2" ] && [ "$(dim "$2")" -le "$3" ] || basta "file scaricato non valido" "Non e' cambiato niente. Riprova." ;;
        5 | 6 | 7 | 28) basta "Internet non risponde" "Controlla la rete e riprova." ;;
        22) basta "file non trovato su GitHub" "Riprova piu' tardi." ;;
        23) basta "memoria temporanea piena" "Riavvia il MiSTer e riprova." ;;
        35 | 51 | 58 | 59 | 60 | 77 | 82 | 83) basta "connessione sicura non riuscita" "Lancia update_all, che aggiorna i certificati, e riprova." ;;
        *) basta "scaricamento interrotto ($r)" "Non e' cambiato niente. Riprova." ;;
    esac
}

# elenco della versione: una riga per file, e alla fine quanti sono, cosi' un elenco tagliato si riconosce
leggi_elenco() {
    local t a b c fine= n=0 righe=0 x; V=; Z=; ZB=; ZS=; NF=(); NS=(); NB=(); NT=(); declare -A visto=()
    IFS= read -r x < "$1"; case $x in "CPS2-OPEN-NET 1") ;; "CPS2-OPEN-NET "*) basta "serve l'installatore nuovo" "Scarica install_cps2_open_net.sh da GitHub." ;; *) basta "risposta di GitHub non valida" "Riprova piu' tardi." ;; esac
    while IFS= read -r x; do
        righe=$((righe + 1)); [ $righe -gt 1 ] || continue; [ -z "$fine" ] || basta "elenco dei file rovinato"
        IFS=' ' read -r t a b c <<< "$x"
        case $t in
            versione) V=$a ;;
            zip) ZS=$a; ZB=$b; Z=$c ;;
            file | iniziale)
                [[ $a =~ ^[0-9a-f]{64}$ && $b =~ ^[1-9][0-9]{0,7}$ ]] && ammesso "$c" && [ -z "${visto[${c,,}]}" ] || basta "elenco dei file rovinato"
                if [ "$t" = file ] && personale "$c"; then basta "elenco dei file rovinato"; fi
                visto[${c,,}]=1; NF+=("$c"); NS+=("$a"); NB+=("$b"); NT+=("$t"); n=$((n + 1)) ;;
            fine) fine=$a ;;
            *) basta "elenco dei file rovinato" ;;
        esac
    done < "$1"
    versione_buona "$V" && [ "$fine" = "$n" ] && [ "$n" -gt 0 ] && [[ $ZS =~ ^[0-9a-f]{64}$ && $ZB =~ ^[1-9][0-9]{0,7}$ && $Z =~ ^[A-Za-z0-9_-][A-Za-z0-9_.-]*\.zip$ ]] || basta "elenco dei file rovinato"
}

# ---- sostituzione sulla SD ----
# W/piano: una riga "numero|sha256|byte|percorso" per ogni file da mettere, com'era prima ("nuovo" se non c'era); W/vecchi/numero e' la sua
# copia. Il piano compare solo quando le copie sono complete e verificate, e sparisce solo a lavoro verificato: se c'e', un aggiornamento si e'
# fermato a meta' e si torna ai file di prima
torna_indietro() {
    local n s b p male=0; [ -f "$W/piano" ] || return 0
    while IFS='|' read -r n s b p; do
        [[ $n =~ ^[0-9]+$ ]] && ammesso "$p" || { male=1; continue; }
        if [ "$s" = nuovo ]; then rm -f "${F:?}/${p:?}" || male=1              # prima non c'era
        elif giusto "$F/$p" "$s" "$b"; then :
        elif giusto "$W/vecchi/$n" "$s" "$b"; then cp "$W/vecchi/$n" "$W/torna" && permessi "$W/torna" "$p" && mv -fT "$W/torna" "$F/$p" && giusto "$F/$p" "$s" "$b" || male=1
        else male=1; fi
    done < "$W/piano"
    sync; [ $male = 0 ] || return 1
    rm -f "${W:?}/piano"; sync; lavoro_via
}
permessi() { case $2 in *.sh | cps2opennet/cps2menu | cps2opennet/cps2opennet | cps2opennet/cps2test) chmod 755 "$1" 2>/dev/null ;; *) chmod 644 "$1" 2>/dev/null ;; esac; return 0; }
rileggi() { sync; { echo 3 > /proc/sys/vm/drop_caches; } 2>/dev/null; return 0; }   # cosi' la verifica legge la scheda SD e non la memoria
cartelle() {                                                                  # cartelle [crea]: le sole che possono mancare
    local c; for c in Scripts _Arcade _Arcade/cores "_Arcade/_CPS2 Open Net" cps2opennet; do
        if [ -d "$F/$c" ]; then continue; elif [ -e "$F/$c" ] || [ -L "$F/$c" ]; then basta "$c non e' una cartella" "Non e' cambiato niente."; fi
        [ "$1" != crea ] || mkdir "$F/$c" || niente "non riesco a scrivere sulla scheda SD"
    done
}
ripara() {
    [ -e "$W" ] || return 0
    if [ -f "$W/piano" ]; then scrivi "Un aggiornamento si era fermato a meta'."; scrivi "Rimetto i file di prima..."
        torna_indietro || basta "non riesco a rimettere tutti i file" "Le copie sono in cps2opennet/.aggiorna. Scrivi una Issue su GitHub."
        scrivi "Fatto."
    else lavoro_via; fi
}
annulla() {                                                                   # errore durante la sostituzione
    if torna_indietro; then basta "$1" "Ho rimesso i file di prima."; fi
    basta "$1" "Non riesco a rimettere tutti i file di prima: riavvia e lancia install_cps2_open_net."
}
sostituisci() {                                                               # usa DA=(indici dei file da mettere)
    local i p s b sd="non riesco a scrivere sulla scheda SD" letta="la scheda SD non ha scritto bene"; mkdir -p "$D" && mkdir "$W" "$W/nuovi" "$W/vecchi" || niente "$sd"
    scrivi "Copio i file sulla scheda SD..."
    for i in "${DA[@]}"; do cp "$T/zip/${NF[i]}" "$W/nuovi/$i" || niente "$sd"; permessi "$W/nuovi/$i" "${NF[i]}"; done
    : > "$W/piano.tmp" || niente "$sd"
    for i in "${DA[@]}"; do p=${NF[i]}
        if [ -e "$F/$p" ]; then s=$(somma "$F/$p"); [ -n "$s" ] && cp "$F/$p" "$W/vecchi/$i" && echo "$i|$s|$(dim "$F/$p")|$p" >> "$W/piano.tmp" || niente "non riesco a copiare i file vecchi"
        else echo "$i|nuovo|0|$p" >> "$W/piano.tmp" || niente "$sd"; fi
    done
    cp "$T/io.sh" "$W/ripara.sh" || niente "$sd"; cp "$W/piano.tmp" "$T/piano" || niente "memoria temporanea piena"; rileggi
    scrivi "Rileggo e verifico le copie..."
    for i in "${DA[@]}"; do giusto "$W/nuovi/$i" "${NS[i]}" "${NB[i]}" || niente "$letta" "Controlla la scheda SD."; done
    while IFS='|' read -r i s b p; do [ "$s" = nuovo ] || giusto "$W/vecchi/$i" "$s" "$b" || niente "$letta" "Controlla la scheda SD."; done < "$T/piano"
    [ "$(wc -l < "$T/piano")" = ${#DA[@]} ] && cmp -s "$T/piano" "$W/piano.tmp" && cmp -s "$T/io.sh" "$W/ripara.sh" || niente "$letta" "Controlla la scheda SD."
    cartelle crea; scrivi "Sostituisco i file. NON SPEGNERE"
    trap '' HUP INT TERM QUIT TSTP PIPE                                      # da qui in poi si finisce o si torna indietro
    mv -fT "$W/piano.tmp" "$W/piano" || niente "$sd"; sync
    for i in "${DA[@]}"; do mv -fT "$W/nuovi/$i" "$F/${NF[i]}" || annulla "non riesco a sostituire ${NF[i]}"; done
    rileggi; scrivi "Ultima verifica..."
    for i in "${DA[@]}"; do giusto "$F/${NF[i]}" "${NS[i]}" "${NB[i]}" || annulla "verifica finale non riuscita: ${NF[i]}"; done
    rm -f "${W:?}/piano" || annulla "$sd"; sync; lavoro_via
}

conferma() {                                                                  # Invio o tasto 1 del pad = si, Esc o tasto 2 = no
    local k; echo; scrivi "$1"; scrivi "Tasto 1 o Invio: si"; scrivi "Tasto 2 o Esc: no"; read -r -s -t 0.3 -n 1000 k
    while IFS= read -r -s -n 1 k; do
        case $k in "") return 0 ;; $'\e') IFS= read -r -s -n 1 -t 0.1 k || return 1; IFS= read -r -s -n 1 -t 0.1 k ;; esac      # le frecce cominciano con Esc: si ignorano
    done; return 1
}
roms() {                                                                      # dice solo quali zip mancano: non scarica e non tocca le ROM
    local z c r m=(); while read -r z; do r=0
        for c in "$F/games/mame" "$F/_Arcade/mame" /media/usb[0-7]/games/mame /media/usb[0-7]/_Arcade/mame; do [ ! -f "$c/$z" ] || r=1; done; [ $r = 1 ] || m+=("$z")
    done < <({ echo qsound.zip; grep -v '^;' "$D/giochi.txt" | cut -d'|' -f3; } | tr -d '\r' | sort -u)
    [ ${#m[@]} = 0 ] || { echo; scrivi "ROM non trovate in games/mame:"; echo "${m[*]}"; scrivi "Non sono incluse: copiale tu."; }
}

main() {
    local i libero serve tot=0 x c; case $MODO in installa | aggiorna | controlla | ripara) ;; *) echo "parola sconosciuta: $MODO"; exit 2 ;; esac
    [ -d "$F" ] || basta "non trovo la scheda SD in $F"
    for c in curl unzip sha256sum stat mktemp flock cmp; do command -v $c > /dev/null || basta "manca il programma $c" "Aggiorna il Linux del MiSTer con update_all."; done
    trap pulisci EXIT; trap 'exit 130' HUP INT TERM
    T=$(mktemp -d /tmp/cps2opennet.XXXXXX) || basta "memoria temporanea piena" "Riavvia il MiSTer e riprova."
    if [ "$MODO" = controlla ]; then
        HO=$(installata); orologio; scarica ultima.txt "$T/ultima.txt" 65536; leggi_elenco "$T/ultima.txt"
        if [ -z "$HO" ] || piu_recente "$V" "$HO"; then echo "NUOVA ${HO:-?} $V"; else echo "UGUALE $HO $V"; fi; exit 0
    fi
    exec 9> /tmp/cps2opennet-aggiorna.lock; flock -n 9 || basta "un aggiornamento e' gia' in corso"
    ! occupato || basta "c'e' una partita o il menu aperto" "Chiudi il gioco, poi riprova."
    cat "${BASH_SOURCE[0]}" > "$T/io.sh" && [ -s "$T/io.sh" ] || basta "memoria temporanea piena" "Riavvia il MiSTer e riprova."
    if [ "$MODO" = ripara ]; then ripara; exit 0; fi
    scrivi "CPS2 OPEN NET"; echo; ripara
    HO=$(installata); orologio; scrivi "Cerco l'ultima versione..."; scarica ultima.txt "$T/ultima.txt" 65536; leggi_elenco "$T/ultima.txt"
    scrivi "Versione installata: ${HO:-nessuna}"; scrivi "Ultima versione:     $V"
    if [ -n "$HO" ] && piu_recente "$HO" "$V"; then echo; scrivi "Hai gia' una versione piu' recente."; scrivi "Non cambio niente."; exit 0; fi
    cartelle; DA=()
    for i in "${!NF[@]}"; do x=$F/${NF[i]}; [ ! -d "$x" ] || basta "${NF[i]} e' una cartella" "Non e' cambiato niente."
        if [ "${NT[i]}" = iniziale ] && [ -e "$x" ]; then continue; fi        # impostazioni: si mettono solo se mancano
        giusto "$x" "${NS[i]}" "${NB[i]}" || { DA+=("$i"); tot=$((tot + NB[i])); [ ! -e "$x" ] || tot=$((tot + $(dim "$x"))); }
    done
    if [ ${#DA[@]} = 0 ]; then echo; scrivi "E' tutto a posto: niente da fare."; roms; exit 0; fi
    # spazio: file nuovi e copie dei vecchi, con fino a 256 KB persi per ogni file nelle schede grandi
    serve=$((tot / 1024 + ${#DA[@]} * 512 + 4096)); libero=$(df -Pk "$F" | awk 'NR==2 {print $4}'); [ "${libero:-0}" -ge $serve ] || basta "poco spazio sulla scheda SD" "Servono $((serve / 1024 + 1)) MB liberi."
    x=0; for i in "${NB[@]}"; do x=$((x + i)); done; libero=$(df -Pk "$T" | awk 'NR==2 {print $4}'); [ "${libero:-0}" -ge $(((x + ZB) / 1024 + 2048)) ] || basta "memoria temporanea piena" "Riavvia il MiSTer e riprova."
    if [ "$MODO" = installa ]; then
        if [ -z "$HO" ]; then x="Installo CPS2 Open Net $V?"; elif [ "$HO" = "$V" ]; then x="File mancanti o diversi: ${#DA[@]}. Li riparo?"; else x="Aggiorno alla versione $V?"; fi
        conferma "$x" || { echo; scrivi "Non ho cambiato niente."; exit 0; }
    fi
    echo; scrivi "Scarico la versione $V..."; scarica "$Z" "$T/p.zip" "$ZB"; scrivi "Verifico i file scaricati..."
    giusto "$T/p.zip" "$ZS" "$ZB" || basta "il file scaricato e' rovinato" "Non e' cambiato niente. Riprova."
    mkdir "$T/zip" && unzip -qq "$T/p.zip" -d "$T/zip" > /dev/null 2>&1 || basta "il file scaricato non si apre" "Non e' cambiato niente."
    for i in "${!NF[@]}"; do giusto "$T/zip/${NF[i]}" "${NS[i]}" "${NB[i]}" || basta "file rovinato: ${NF[i]}" "Non e' cambiato niente."; done
    [ "$(find "$T/zip" ! -type d | wc -l)" = ${#NF[@]} ] || basta "il pacchetto contiene file in piu'" "Non e' cambiato niente."
    scrivi "File giusti: ${#NF[@]}/${#NF[@]}"
    sostituisci
    echo; scrivi "FATTO: CPS2 Open Net $V"; scrivi "File cambiati: ${#DA[@]}"; [ -n "$HO" ] || roms
    echo; scrivi "ORA RIAVVIA IL MISTER."; exit 0
}
main "$@"; exit
