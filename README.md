# CPS2-Net for MiSTer (1.0 beta)

[Italiano](#italiano) · [English](#english)

---

## Italiano

CPS2-Net è un core CPS2 per MiSTer (DE10-Nano) con partita a due in rete e rollback. Due MiSTer giocano la stessa partita: ognuno fa girare il gioco per intero e in rete viaggiano solo i comandi.

> **È una beta.** Funziona con **un solo gioco**: Super Street Fighter II X (Giappone, 940311, set `ssf2xj`). La partita in LAN è stata provata su due MiSTer veri. La partita via Internet è stata provata solo in simulazione.

### Cosa fa
- **Gioca in LAN**: i due MiSTer, collegati con il cavo allo stesso router, si trovano da soli. Non c'è niente da scrivere.
- **Gioca online**: collegamento diretto fra due case, senza server. IP, porta e parola segreta si scrivono in un menu, con la tastiera o con il pad.
- **Rollback**: se un comando arriva tardi, il gioco va avanti con una previsione; se era sbagliata, torna indietro e rigioca i frame giusti.
- **Ritardo automatico**: all'inizio viene misurata la linea e scelto un ritardo dei comandi da 1 a 4 frame.
- **Controllo di sincronia**: circa due volte al secondo i due MiSTer confrontano lo stato completo del gioco. Se è diverso, la partita si ferma e compare un avviso.
- **Avvisi sull'immagine**: IN ATTESA, COLLEGATI, SINCRONIZZATI con 3-2-1, e il motivo quando la partita finisce.
- **Immagine e audio continui**: durante un rollback il segnale video non si interrompe, quindi un CRT resta agganciato.

### Installazione
Scarica [CPS2-Net_v1.0-beta.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Net_v1.0-beta.zip) e segui la [guida in italiano](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_IT.md). Le ROM non sono incluse e non vengono fornite.

### Cosa è stato provato
| Prova | Dove | Risultato |
|---|---|---|
| Rollback su un MiSTer | hardware vero | 119 rollback da 3 frame, 0 stati diversi |
| Partita in LAN, programma v6 | due MiSTer veri | 34.762 frame, 1.159 controlli giusti, 0 sbagliati, velocità 99,37% |
| Partita in LAN, questa versione | due MiSTer veri | 18.648 frame, 622 controlli giusti, 0 sbagliati, velocità 99,35% |
| Internet con ping 20, 60 e 100 ms | simulazione | velocità fra 98,5% e 98,9% |
| Internet con ping 160 ms | simulazione | velocità 85,4%: troppo lento per giocare bene |
| Due case con la porta aperta in una sola | router simulati | partita regolare |
| Cavo diretto fra due MiSTer, senza router | solo simulazione | **non ancora provato sui MiSTer veri** |

### Limiti
- Un solo gioco e due giocatori.
- Nelle due partite in LAN qui sopra non ci sono stati rollback, perché il ping era di 0,5 ms: i rollback in partita vera via Internet sono ancora da verificare.
- Il core rigioca i frame a velocità normale, quindi un rollback di 3 frame costa circa 3 frame di tempo (51,7 ms misurati).
- I pacchetti sono firmati (HMAC-SHA256) ma **non cifrati**, e il tuo amico vede il tuo indirizzo IP.
- Non ci sono server, stanze, classifiche o replay.
- Menu e avvisi sono solo in italiano. La guida inglese li traduce.

### Prossimi passi
Provare la partita via Internet, poi aggiungere altri giochi CPS2 uno alla volta. Ogni gioco sarà aggiunto solo dopo averlo provato.

### Codice aperto
Tutto il codice di questo progetto è in questo repository, con licenza [GPL-3.0](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/LICENSE):
- `core/`: il circuito aggiunto a jtcores e gli strumenti per costruirlo;
- `program/`: il programma della partita e il menu, in C;
- `sd-card/`: i file da copiare sulla scheda SD, gli stessi dello zip.

Per ricompilare: [docs/BUILD.md](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/BUILD.md) (in inglese).

### Ringraziamenti e note
- Il core CPS2 è di Jose Tejada (Jotego): [jtcores](https://github.com/jotego/jtcores). Questa è una versione modificata, **non fatta né seguita da lui: non segnalargli i problemi di questa build**.
- L'idea di giocare CPS2 in rete si ispira a CPS2 NET di Coin-Op Collection. Questo è un progetto separato, scritto da capo e non collegato a loro.
- Non è un progetto ufficiale di MiSTer né di Capcom. I nomi dei giochi e i marchi appartengono ai rispettivi proprietari.

---

## English

CPS2-Net is a CPS2 core for MiSTer (DE10-Nano) with two-player network play and rollback. Two MiSTers play the same match: each one runs the whole game, and only the inputs travel over the network.

> **This is a beta.** It works with **one game only**: Super Street Fighter II X (Japan, 940311, set `ssf2xj`). LAN play has been tested on two real MiSTers. Internet play has only been tested in simulation.

### What it does
- **LAN play**: two MiSTers wired to the same router find each other. There is nothing to type.
- **Online play**: a direct connection between two homes, with no server. You enter IP, port and secret word in a menu, with a keyboard or a pad.
- **Rollback**: when an input arrives late the game goes on with a prediction; if it was wrong, the game goes back and replays the right frames.
- **Automatic delay**: the line is measured at the start and an input delay of 1 to 4 frames is chosen.
- **Sync check**: about twice a second the two MiSTers compare the complete state of the game. If it differs, the match stops and a notice appears.
- **Notices on the picture**: waiting, connected, synchronised with a 3-2-1 countdown, and the reason when the match ends.
- **Continuous picture and sound**: the video signal does not stop during a rollback, so a CRT stays locked.

### Installation
Download [CPS2-Net_v1.0-beta.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Net_v1.0-beta.zip) and follow the [English guide](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDE_EN.md). ROMs are not included and will not be provided.

### What has been tested
| Test | Where | Result |
|---|---|---|
| Rollback on one MiSTer | real hardware | 119 rollbacks of 3 frames, 0 different states |
| LAN match, program v6 | two real MiSTers | 34,762 frames, 1,159 good checks, 0 bad, speed 99.37% |
| LAN match, this version | two real MiSTers | 18,648 frames, 622 good checks, 0 bad, speed 99.35% |
| Internet with a ping of 20, 60 and 100 ms | simulation | speed between 98.5% and 98.9% |
| Internet with a ping of 160 ms | simulation | speed 85.4%: too slow to play well |
| Two homes, port open in only one | simulated routers | normal match |
| One cable between two MiSTers, no router | simulation only | **not yet tested on real MiSTers** |

### Limits
- One game and two players.
- There were no rollbacks in the two LAN matches above, because the ping was 0.5 ms: rollbacks in a real match over the Internet are still to be verified.
- The core replays frames at normal speed, so a rollback of 3 frames costs about 3 frames of time (51.7 ms measured).
- Packets are signed (HMAC-SHA256) but **not encrypted**, and your friend can see your IP address.
- There are no servers, rooms, rankings or replays.
- Menu and notices are in Italian only. The English guide translates them.

### Next steps
Test play over the Internet, then add other CPS2 games one at a time. Each game will be added only after it has been tested.

### Open source
All the code of this project is in this repository, under the [GPL-3.0](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/LICENSE) licence:
- `core/`: the circuit added to jtcores and the tools to build it;
- `program/`: the match program and the menu, in C;
- `sd-card/`: the files to copy to the SD card, the same as in the zip.

To build it: [docs/BUILD.md](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/BUILD.md).

### Credits and notes
- The CPS2 core is by Jose Tejada (Jotego): [jtcores](https://github.com/jotego/jtcores). This is a modified version, **not made nor supported by him: do not report problems of this build to him**.
- The idea of playing CPS2 over a network is inspired by CPS2 NET by Coin-Op Collection. This is a separate project, written from scratch and not connected to them.
- This is not an official MiSTer or Capcom project. Game names and trademarks belong to their owners.
