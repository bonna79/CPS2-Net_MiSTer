# Guida a CPS2-Net 1.0 beta

[English version](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDE_EN.md)

> **È una beta.** La partita in LAN funziona su due MiSTer veri. La partita via Internet è stata provata solo in simulazione: può avere problemi.
>
> **Usa il cavo di rete, attraverso un router.** Il Wi-Fi non è supportato. Il cavo diretto da un MiSTer all'altro, senza router, non è ancora stato provato sui MiSTer veri.

## 1. Cosa serve
Vale per tutti e due i giocatori:
- un MiSTer con DE10-Nano e modulo SDRAM. Il gioco occupa circa 24 MB; non abbiamo provato tutti i tipi di modulo;
- un cavo di rete fra il MiSTer e il router;
- lo stesso pacchetto CPS2-Net: core e programma devono essere identici;
- le proprie ROM di Super Street Fighter II X (`ssf2xj`) nel formato di MAME, più `qsound.zip`. **Non sono incluse.**

## 2. Installare il pacchetto
1. Scarica [CPS2-Net_v1.0-beta.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Net_v1.0-beta.zip) ed estrailo.
2. Copia le cartelle `Scripts`, `_Arcade` e `cps2net` nella radice della scheda SD, che via rete è `/media/fat`. Unisci le cartelle, non sostituirle.
3. Metti le ROM in `/media/fat/games/mame`:
   - `qsound.zip`;
   - `ssf2t.zip` in versione unita (*merged*), con dentro la cartella `ssf2xj`. In alternativa `ssf2xj.zip` insieme a `ssf2t.zip`.

Il core CPS2 normale non viene toccato. Se aggiorni da una versione precedente e vuoi tenere i dati della partita online, non sovrascrivere `cps2net/online.ini`.

File installati:

| File | A cosa serve |
|---|---|
| `Scripts/cps2net.sh` | il menu da avviare |
| `_Arcade/CPS2 rollback test - SSF2X.mra` | la descrizione del gioco |
| `_Arcade/cores/jtcps2net.rbf` | il core |
| `cps2net/` | programma, impostazioni e risultati |

## 3. Controllare che i due MAC siano diversi
Questo passo serve se hai **due MiSTer nella stessa casa**. Il DE10-Nano non ha un indirizzo MAC proprio: di base i MiSTer usano tutti `02:03:04:05:06:07`, e copiando una scheda SD si copia anche il MAC impostato. Due MAC uguali sulla stessa rete fanno perdere pacchetti.

Il menu se ne accorge e ne cambia uno fino al riavvio. Per sistemarlo per sempre, su **uno solo** dei due MiSTer:
1. Fai una copia di `/media/fat/linux/u-boot.txt`, se esiste.
2. Aprilo, oppure crealo come file di solo testo.
3. Se c'è già una riga `ethaddr=`, cambia solo le ultime due cifre. Se non c'è, aggiungi `ethaddr=02:03:04:05:06:08`. La riga `ethaddr=` deve essere una sola; non toccare le altre.
4. Spegni e riaccendi. Il router può assegnare un nuovo indirizzo IP.

## 4. Aprire il menu
Dal menu principale del MiSTer: **Scripts**, poi **cps2net**.

| Comando | Tastiera | Pad |
|---|---|---|
| Muoversi | frecce | direzioni |
| Scegliere | Invio | tasto 1 |
| Tornare indietro | Esc | tasto 2 |
| Cancellare un carattere | Backspace o Tab | tasto 4 |

## 5. Partita in LAN
1. Collega tutti e due i MiSTer allo stesso router con il cavo.
2. Su tutti e due apri `cps2net` e scegli **Gioca in LAN**.
3. I due si trovano, controllano la linea e decidono chi è il giocatore 1 e chi il 2. Poi il gioco parte.
4. Continua dal punto 7.

Sul router non serve aprire nessuna porta. In LAN il programma usa le porte UDP 7000 e 7001 e dà a ogni MiSTer un indirizzo in più (198.18.x.x), che sparisce al riavvio.

## 6. Partita via Internet (WAN)
### Configurare il router
**Basta che uno dei due giocatori apra la porta.** Se potete farlo tutti e due, meglio. Nel router di chi apre la porta:
1. Leggi l'indirizzo del MiSTer in casa: è la riga "Tuo IP in casa" in **Gioca online**.
2. Riserva quell'indirizzo al MiSTer, così non cambia. La voce di solito si chiama "prenotazione DHCP", "IP statico" o "associazione IP-MAC".
3. Apri la porta. La voce di solito si chiama "port forwarding", "mappatura porte", "server virtuale" o "NAT". Inserisci:
   - protocollo: **UDP** (non TCP);
   - porta esterna: **7000**;
   - porta interna: **7000**;
   - indirizzo interno: quello del MiSTer.
4. Salva. Se il router lo chiede, riavvialo.

**Attenzione al CGNAT.** Confronta l'indirizzo Internet (WAN) scritto nel router con quello mostrato da un sito che dice "qual è il mio IP". Se sono diversi, il tuo operatore condivide un indirizzo fra più clienti e aprire la porta non funziona. In quel caso deve aprirla l'altro giocatore, oppure chiedi all'operatore un IP pubblico.

Non mettere il MiSTer in DMZ e non aprire altre porte: ne basta una.

### Compilare i dati
Su tutti e due i MiSTer apri `cps2net` e scegli **Gioca online**:

| Voce | Cosa scrivere |
|---|---|
| Giocatore | uno mette **1**, l'altro **2** |
| IP amico | l'indirizzo IP **pubblico** dell'altro |
| Porta UDP | **7000**, uguale per tutti e due |
| Parola | uguale per tutti e due, almeno 8 caratteri; maiuscole e minuscole contano |

Per modificare una voce premi Invio (tasto 1). Con il pad, su e giù cambiano il carattere e destra passa al successivo. Poi scegli **Salva e gioca**. Mettetevi d'accordo per avviare più o meno insieme: ognuno aspetta l'altro al massimo 10 minuti.

L'indirizzo pubblico di casa può cambiare: se un giorno non vi collegate più, controllatelo di nuovo.

### Che linea serve
In simulazione il gioco tiene fra il 98,5% e il 98,9% della velocità con ping da 20 a 100 ms. Con 160 ms scende all'85%. La partita usa meno di 0,1 Mbit al secondo. Conta di più una linea stabile che una linea veloce.

## 7. Cosa succede dopo l'avvio
1. Il gioco parte e gira da solo per circa 45 secondi. **Non mettere ancora il gettone.**
2. L'immagine si ferma e compaiono gli avvisi:

| Avviso | Significato |
|---|---|
| IN ATTESA DELL'ALTRO GIOCATORE | l'altro MiSTer non ha ancora risposto |
| COLLEGATI, PREPARO LA PARTITA | i due si parlano; il giocatore 2 riceve lo stato del gioco dal giocatore 1 |
| SINCRONIZZATI 3, 2, 1 | lo stato è stato ricevuto e verificato: si parte |

3. Finito il conto alla rovescia, metti il gettone e premi Start.

Ognuno usa i comandi del **giocatore 1 del proprio MiSTer**, gettone e Start compresi. Non aprire l'OSD durante la partita.

## 8. Finire la partita
Uno dei due torna al menu del MiSTer. Sull'altro compare un avviso:

| Avviso | Significato |
|---|---|
| L'ALTRO GIOCATORE E' USCITO | ha chiuso la partita |
| COLLEGAMENTO PERSO | la linea è caduta |
| SINCRONIA PERSA | i due giochi non erano più uguali: segnalacelo |
| ALTRO GIOCATORE NON TROVATO | nessuna risposta entro 10 minuti |
| FILE DIVERSI | core, ROM o DIP switch non uguali sui due MiSTer |
| PARTITA NON AVVIATA, RIPROVA | l'avvio non è riuscito: ricominciate tutti e due |

## 9. Prova da solo
La voce **Prova da solo** controlla il rollback su un solo MiSTer. Avviala, metti subito un gettone e comincia un incontro. Dopo 45 secondi, per un minuto, il gioco torna indietro di 3 frame ogni mezzo secondo. Il risultato è in `cps2net/risultato.txt`.

## 10. Se qualcosa non va
| Problema | Cosa controllare |
|---|---|
| "Il cavo di rete non e' collegato" | cavo e porta del router |
| In LAN non si trovano | stesso router, voce Gioca in LAN aperta su tutti e due, stessa versione |
| "Trovato, ma ha file diversi" | copia lo stesso pacchetto su tutti e due |
| "Si vedono, ma la rete perde i dati" | MAC uguali (punto 3), cavo, porta del router. Il menu propone anche il cavo diretto: puoi tentare, ma sui MiSTer veri non è ancora stato provato |
| Online resta IN ATTESA | porta UDP 7000, IP pubblico dell'altro, stessa parola, un giocatore 1 e un giocatore 2, CGNAT |
| Schermo nero dopo l'avvio | ROM mancanti o di un altro set |
| Nessun suono all'inizio | è normale: in questo gioco la demo è muta |

**Per segnalare un problema** apri una Issue e allega `cps2net/risultato_online.txt` di tutti e due i MiSTer, dopo la fine della partita. Il file contiene l'indirizzo MAC ma non la parola né gli IP. **Non pubblicare mai `online.ini`**: contiene la parola e l'IP del tuo amico.

## 11. Sicurezza
- Il programma accetta solo pacchetti firmati con la vostra parola. Usatene una lunga e non riutilizzate una password vera.
- I pacchetti non sono cifrati e l'altro giocatore vede il tuo IP: gioca solo con persone di cui ti fidi.
- In LAN la chiave viene concordata in chiaro: va bene in casa, non su una rete con estranei.
- Quando non giochi più online, puoi chiudere la porta sul router.

## 12. Disinstallare
Cancella `Scripts/cps2net.sh`, `_Arcade/CPS2 rollback test - SSF2X.mra`, `_Arcade/cores/jtcps2net.rbf` e la cartella `cps2net`.
