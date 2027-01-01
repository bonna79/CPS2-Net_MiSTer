# Guida a CPS2 Open Net 1.5 beta

[English version](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDE_EN.md)

> **È una beta.** La partita in LAN e le stanze online funzionano su due MiSTer veri nella stessa casa. La partita fra due case, via Internet, è stata provata solo in simulazione: può avere problemi.
>
> **Usa il cavo di rete, attraverso un router.** Il Wi-Fi non è supportato. Il cavo diretto da un MiSTer all'altro, senza router, non è ancora stato provato sui MiSTer veri.

## 1. Cosa serve
Vale per tutti e due i giocatori:
- un MiSTer con DE10-Nano e modulo SDRAM. Il gioco occupa circa 24 MB; non abbiamo provato tutti i tipi di modulo;
- un cavo di rete fra il MiSTer e il router;
- lo stesso pacchetto CPS2 Open Net: core e programma devono essere identici;
- le proprie ROM di Super Street Fighter II X (`ssf2xj`) nel formato di MAME, più `qsound.zip`. **Non sono incluse.**

## 2. Installare il pacchetto
1. Scarica [CPS2-Net_v1.5-beta.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Net_v1.5-beta.zip) ed estrailo.
2. Copia le cartelle `Scripts`, `_Arcade` e `cps2net` nella radice della scheda SD, che via rete è `/media/fat`. Unisci le cartelle, non sostituirle.
3. Metti le ROM in `/media/fat/games/mame`:
   - `qsound.zip`;
   - `ssf2t.zip` in versione unita (*merged*), con dentro la cartella `ssf2xj`. In alternativa `ssf2xj.zip` insieme a `ssf2t.zip`.

Il core CPS2 normale non viene toccato. Se aggiorni dalla 1.0, copia tutto sopra. Per tenere i dati di Online con IP, non sovrascrivere `cps2net/online.ini`. Le ROM restano dove sono.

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

| Voce | A cosa serve |
|---|---|
| Gioca in LAN | due MiSTer nella stessa casa |
| Stanza online | due case, con un codice e un server; IP nascosto |
| Online con IP | due case, collegamento diretto senza server |
| Prova da solo | prova del rollback su un solo MiSTer |

## 5. Partita in LAN
1. Collega tutti e due i MiSTer allo stesso router con il cavo.
2. Su tutti e due apri `cps2net` e scegli **Gioca in LAN**.
3. I due si trovano, controllano la linea e decidono chi è il giocatore 1 e chi il 2. Poi il gioco parte.
4. Continua dal punto 8.

Sul router non serve aprire nessuna porta. In LAN il programma usa le porte UDP 7000 e 7001 e dà a ogni MiSTer un indirizzo in più (198.18.x.x), che sparisce al riavvio.

## 6. Stanza online (con un codice)
È il modo più semplice per giocare fra due case. Tutti i dati passano da un server: i giocatori non ricevono l'IP l'uno dell'altro e **nessuno dei due apre porte sul proprio router**. Sui MiSTer veri è stata provata in casa; fra due case solo in simulazione.

Serve un server delle stanze. **Non ce n'è uno pubblico:** lo tiene uno del gruppo, per esempio su un NAS Synology, seguendo la [guida del server](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_SERVER_IT.md). Chi lo tiene ti dà l'indirizzo.

1. Su tutti e due i MiSTer apri `cps2net` e scegli **Stanza online**.
2. Alla voce **Server** scrivi l'indirizzo del server, per esempio `203.0.113.20:7100`. Va scritto una volta sola. Chi è nella stessa casa del server usa invece il suo IP di casa, seguito da `:7100`.
3. Uno sceglie **Crea una stanza** e dice all'altro il codice che compare. Chi crea la stanza è il giocatore 1.
4. L'altro sceglie **Entra con un codice** e scrive gli 8 caratteri. Il trattino non serve, e maiuscole o minuscole è uguale.
5. Continua dal punto 8.

Il codice vale per una sola partita: per rigiocare, create un'altra stanza. Il menu mostra il ping: quello fra voi due è la somma dei due tratti fino al server.

## 7. Online con IP (diretto, WAN)
Qui non serve un server, ma uno dei due deve aprire una porta e ognuno vede l'IP dell'altro.

### Configurare il router
**Basta che uno dei due giocatori apra la porta.** Se potete farlo tutti e due, meglio. Nel router di chi apre la porta:
1. Leggi l'indirizzo del MiSTer in casa: è la riga "Tuo IP in casa" in **Online con IP**.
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
Su tutti e due i MiSTer apri `cps2net` e scegli **Online con IP**:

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

## 8. Cosa succede dopo l'avvio
1. Il gioco parte e gira da solo per circa 45 secondi. **Non mettere ancora il gettone.**
2. L'immagine si ferma e compaiono gli avvisi:

| Avviso | Significato |
|---|---|
| IN ATTESA DELL'ALTRO GIOCATORE | l'altro MiSTer non ha ancora risposto |
| COLLEGATI, PREPARO LA PARTITA | i due si parlano; il giocatore 2 riceve lo stato del gioco dal giocatore 1 |
| SINCRONIZZATI 3, 2, 1 | lo stato è stato ricevuto e verificato: si parte |

3. Finito il conto alla rovescia, metti il gettone e premi Start.

Ognuno usa i comandi del **giocatore 1 del proprio MiSTer**, gettone e Start compresi. Non aprire l'OSD durante la partita.

## 9. Finire la partita
Uno dei due torna al menu del MiSTer. Sull'altro compare un avviso:

| Avviso | Significato |
|---|---|
| L'ALTRO GIOCATORE E' USCITO | ha chiuso la partita |
| COLLEGAMENTO PERSO | la linea è caduta |
| SINCRONIA PERSA | i due giochi non erano più uguali: segnalacelo |
| ALTRO GIOCATORE NON TROVATO | nessuna risposta entro 10 minuti |
| FILE DIVERSI | core, ROM o DIP switch non uguali sui due MiSTer |
| PARTITA NON AVVIATA, RIPROVA | l'avvio non è riuscito: ricominciate tutti e due |

## 10. Prova da solo
La voce **Prova da solo** controlla il rollback su un solo MiSTer. Avviala, metti subito un gettone e comincia un incontro. Dopo 45 secondi, per un minuto, il gioco torna indietro di 3 frame ogni mezzo secondo. Il risultato è in `cps2net/risultato.txt`.

## 11. Se qualcosa non va
| Problema | Cosa controllare |
|---|---|
| "Il cavo di rete non e' collegato" | cavo e porta del router |
| In LAN non si trovano | stesso router, voce Gioca in LAN aperta su tutti e due, stessa versione |
| "Trovato, ma ha file diversi" | copia lo stesso pacchetto su tutti e due |
| "Si vedono, ma la rete perde i dati" | MAC uguali (punto 3), cavo, porta del router. Il menu propone anche il cavo diretto: puoi tentare, ma sui MiSTer veri non è ancora stato provato |
| Online con IP resta IN ATTESA | porta UDP 7000, IP pubblico dell'altro, stessa parola, un giocatore 1 e un giocatore 2, CGNAT |
| "Il server non risponde" | indirizzo del server e porta 7100; il server è acceso; firewall e router di chi lo tiene |
| "Cerco la stanza" non finisce | codice giusto, stesso server su tutti e due, stanza ancora aperta sull'altro MiSTer |
| "File diversi: serve lo stesso zip" | copia lo stesso pacchetto su tutti e due |
| "Server pieno, riprova fra poco" | troppe stanze aperte |
| Schermo nero dopo l'avvio | ROM mancanti o di un altro set |
| Nessun suono all'inizio | è normale: in questo gioco la demo è muta |

**Per segnalare un problema** apri una Issue e allega `cps2net/risultato_online.txt` di tutti e due i MiSTer, dopo la fine della partita. Il file contiene l'indirizzo MAC ma non la parola né gli IP. **Non pubblicare mai `online.ini` e `server.ini`**: contengono la parola, l'IP del tuo amico e l'indirizzo del server.

## 12. Sicurezza
- Il programma accetta solo pacchetti firmati. La firma nasce dal codice della stanza oppure, in Online con IP, dalla vostra parola: usatene una lunga e non riutilizzate una password vera.
- I pacchetti non sono cifrati.
- Con le stanze l'altro giocatore non riceve il tuo IP, ma chi gestisce il server può vederlo. Il codice e la chiave della partita non arrivano mai al server.
- Con Online con IP l'altro giocatore vede il tuo IP: gioca solo con persone di cui ti fidi.
- In LAN la chiave viene concordata in chiaro: va bene in casa, non su una rete con estranei.
- Se hai aperto una porta sul router e non giochi più online, puoi chiuderla.

## 13. Disinstallare
Cancella `Scripts/cps2net.sh`, `_Arcade/CPS2 rollback test - SSF2X.mra`, `_Arcade/cores/jtcps2net.rbf` e la cartella `cps2net`.
