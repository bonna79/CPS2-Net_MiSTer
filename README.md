<p align="center"><img src="https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/docs/logo.png" alt="CPS2 Open Net" width="720"></p>

# CPS2 Open Net for MiSTer (1.6)

[Italiano](#italiano) · [English](#english)

---

## Italiano

CPS2 Open Net è un core CPS2 per MiSTer (DE10-Nano) con partita a due in rete e rollback. Due MiSTer giocano la stessa partita: ognuno fa girare il gioco per intero e in rete viaggiano solo i comandi.

**Perché "Open":** il progetto è aperto e trasparente per tutti. Il codice è tutto qui, con licenza GPL-3.0, e non c'è nessun DRM: niente attivazioni, chiavi di licenza o blocchi.

> **Nuovo nome.** Prima il progetto si chiamava CPS2-Net. Dalla 1.6 anche i file e il menu hanno il nome nuovo.

> Funziona con **12 giochi** (vedi sotto), tutti provati in LAN. La partita in LAN e le stanze online sono state provate su due MiSTer veri **nella stessa casa**. La partita fra due case, via Internet, è stata provata solo in simulazione.

**Novità della 1.6**
- **È la prima versione non più beta.**
- **12 giochi** invece di uno, da scegliere nel menu.
- **Risolto un difetto del core** della 1.0 e della 1.5: dopo essere usciti da una partita, il gioco dopo poteva restare bloccato al caricamento finché non si spegneva il MiSTer.
- Se l'altro giocatore esce, **chi resta continua contro la CPU** con il suo pad, anche se è il giocatore 2.
- Nome e logo nuovi, anche nel menu.

### Giochi
| Gioco | Set MAME | File ROM | Modulo SDRAM |
|---|---|---|---|
| Super Street Fighter II X | `ssf2xj` | `ssf2t.zip` | 32 MB o più |
| Super Street Fighter II Turbo | `ssf2t` | `ssf2t.zip` | 32 MB o più |
| Super Street Fighter II | `ssf2` | `ssf2.zip` | 32 MB o più |
| Street Fighter Alpha | `sfa` | `sfa.zip` | 32 MB o più |
| Street Fighter Alpha 2 | `sfa2` | `sfa2.zip` | 32 MB o più |
| Street Fighter Zero 2 Alpha | `sfz2al` | `sfz2al.zip` | 32 MB o più |
| Street Fighter Alpha 3 | `sfa3` | `sfa3.zip` | 64 o 128 MB |
| Hyper Street Fighter II | `hsf2` | `hsf2.zip` | 64 o 128 MB |
| Vampire Savior | `vsav` | `vsav.zip` | 64 o 128 MB |
| X-Men vs. Street Fighter | `xmvsf` | `xmvsf.zip` | 64 o 128 MB |
| Marvel vs. Capcom | `mvsc` | `mvsc.zip` | 64 o 128 MB |
| Marvel Super Heroes vs. Street Fighter | `mshvsf` | `mshvsf.zip` | 64 o 128 MB |

### Cosa fa
- **Gioca in LAN**: i due MiSTer, collegati con il cavo allo stesso router, si trovano da soli. Non c'è niente da scrivere.
- **Stanza online**: uno crea una stanza e dice un codice di 8 caratteri all'altro. I dati passano da un server, quindi i giocatori non ricevono l'IP l'uno dell'altro e non aprono porte sul proprio router. Serve un server: lo puoi tenere tu.
- **Online con IP**: collegamento diretto fra due case, senza server. IP, porta e parola segreta si scrivono in un menu, con la tastiera o con il pad.
- **Rollback**: se un comando arriva tardi, il gioco va avanti con una previsione; se era sbagliata, torna indietro e rigioca i frame giusti.
- **Ritardo automatico**: all'inizio viene misurata la linea e scelto un ritardo dei comandi da 1 a 4 frame.
- **Controllo di sincronia**: circa due volte al secondo i due MiSTer confrontano lo stato completo del gioco. Se è diverso, la partita si ferma e compare un avviso.
- **Avvisi sull'immagine**: IN ATTESA, COLLEGATI, SINCRONIZZATI con 3-2-1, e il motivo quando la partita finisce.
- **Immagine e audio continui**: durante un rollback il segnale video non si interrompe, quindi un CRT resta agganciato.

### Installazione
- **Sul MiSTer:** scarica [CPS2-Open-Net_v1.6.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Open-Net_v1.6.zip) e segui la [guida in italiano](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_IT.md).
- **Server delle stanze**, facoltativo e per una sola persona del gruppo: scarica [CPS2-Open-Net-Server_v1.6.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Open-Net-Server_v1.6.zip) e segui la [guida del server](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_SERVER_IT.md), che spiega anche Synology.

Le ROM non sono incluse e non vengono fornite.

### Cosa è stato provato
| Prova | Dove | Risultato |
|---|---|---|
| Rollback su un MiSTer | hardware vero | 119 rollback da 3 frame, 0 stati diversi |
| Partite in LAN con la 1.6 e il core definitivo: Super SF II, Alpha, Alpha 2, Alpha 3 (tre volte) | due MiSTer veri, 6 partite di fila senza riavviare | 102.243 frame, 3.410 controlli giusti, 0 sbagliati, velocità fra 99,1% e 99,4% |
| Partite in LAN con le versioni di prova della 1.6: gli altri giochi nuovi | due MiSTer veri | almeno una partita per gioco, 0 controlli sbagliati, velocità fra 97,5% e 99,4% |
| Partita in LAN, programma v6, Super SF II X | due MiSTer veri | 34.762 frame, 1.159 controlli giusti, 0 sbagliati, velocità 99,37% |
| Partita in LAN, versione 1.0 (stesso core e stesso programma della 1.5) | due MiSTer veri | 18.648 frame, 622 controlli giusti, 0 sbagliati, velocità 99,35% |
| Stanza online, server su un NAS Synology | due MiSTer veri nella stessa casa | 19.712 frame, 658 controlli giusti, 0 sbagliati, velocità 99,34%, 0 pacchetti diretti fra i due |
| Stanza online fra due case, nessuna porta aperta dai giocatori | router simulati | partita regolare; l'IP dell'altro in nessuno degli oltre 3.000 pacchetti catturati da ogni lato |
| Internet diretto con ping 20, 60 e 100 ms | simulazione | velocità fra 98,5% e 98,9% |
| Internet diretto con ping 160 ms | simulazione | velocità 85,4%: troppo lento per giocare bene |
| Online con IP, due case, porta aperta in una sola | router simulati | partita regolare |
| Cavo diretto fra due MiSTer, senza router | solo simulazione | **non ancora provato sui MiSTer veri** |

### Limiti
- Due giocatori. I giochi con 3 o 4 giocatori o con la manopola non sono supportati.
- Nelle partite fra MiSTer veri qui sopra non ci sono stati rollback, perché in casa il ping era di circa 1 ms o meno: i rollback in partita vera via Internet sono ancora da verificare.
- Il core rigioca i frame a velocità normale, quindi un rollback di 3 frame costa circa 3 frame di tempo (51,7 ms misurati).
- I pacchetti sono firmati (HMAC-SHA256) ma **non cifrati**.
- Con **Online con IP** il tuo amico vede il tuo indirizzo. Con le stanze no, ma può vederlo chi gestisce il server.
- Non c'è un server pubblico: uno del gruppo deve tenerne uno. Non ci sono account, lista dei giocatori, classifiche o replay.
- Menu e avvisi sono solo in italiano. La guida inglese li traduce.

### Prossimi passi
Provare la partita via Internet fra due case. Poi altri giochi CPS2: ogni gioco sarà aggiunto solo dopo averlo provato.

### Codice aperto
Tutto il codice di questo progetto è in questo repository, con licenza [GPL-3.0](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/LICENSE):
- `core/`: il circuito aggiunto a jtcores e gli strumenti per costruirlo;
- `program/`: il programma della partita e il menu, in C;
- `server/`: il server delle stanze, in Go, con i file per il container;
- `sd-card/`: i file da copiare sulla scheda SD, gli stessi dello zip.

Per ricompilare: [docs/BUILD.md](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/BUILD.md) (in inglese).

### Ringraziamenti e note
- Il core CPS2 è di Jose Tejada (Jotego): [jtcores](https://github.com/jotego/jtcores). Questa è una versione modificata, non fatta né seguita da lui.
- **Se trovi errori o il gioco in rete non funziona, segnalalo**: apri una [Issue](https://github.com/bonna79/CPS2-Net_MiSTer/issues) e allega `cps2opennet/risultato_online.txt` di tutti e due i MiSTer.
- Non è un progetto ufficiale di MiSTer né di Capcom. I nomi dei giochi e i marchi appartengono ai rispettivi proprietari.

---

## English

CPS2 Open Net is a CPS2 core for MiSTer (DE10-Nano) with two-player network play and rollback. Two MiSTers play the same match: each one runs the whole game, and only the inputs travel over the network.

**Why "Open":** the project is open and transparent for everyone. All the code is here, under the GPL-3.0 licence, and there is no DRM: no activation, licence keys or locks.

> **New name.** The project used to be called CPS2-Net. From 1.6 the files and the menu have the new name too.

> It works with **12 games** (see below), all tested on a LAN. LAN play and online rooms have been tested on two real MiSTers **in the same home**. A match between two homes, over the Internet, has only been tested in simulation.

**New in 1.6**
- **The first version out of beta.**
- **12 games** instead of one, to choose in the menu.
- **Fixed a fault of the core** of 1.0 and 1.5: after leaving a match, the next game could hang while loading until the MiSTer was powered off.
- If the other player leaves, **the one who stays goes on against the CPU** with the same pad, even as player 2.
- New name and logo, in the menu too.

### Games
| Game | MAME set | ROM file | SDRAM module |
|---|---|---|---|
| Super Street Fighter II X | `ssf2xj` | `ssf2t.zip` | 32 MB or more |
| Super Street Fighter II Turbo | `ssf2t` | `ssf2t.zip` | 32 MB or more |
| Super Street Fighter II | `ssf2` | `ssf2.zip` | 32 MB or more |
| Street Fighter Alpha | `sfa` | `sfa.zip` | 32 MB or more |
| Street Fighter Alpha 2 | `sfa2` | `sfa2.zip` | 32 MB or more |
| Street Fighter Zero 2 Alpha | `sfz2al` | `sfz2al.zip` | 32 MB or more |
| Street Fighter Alpha 3 | `sfa3` | `sfa3.zip` | 64 or 128 MB |
| Hyper Street Fighter II | `hsf2` | `hsf2.zip` | 64 or 128 MB |
| Vampire Savior | `vsav` | `vsav.zip` | 64 or 128 MB |
| X-Men vs. Street Fighter | `xmvsf` | `xmvsf.zip` | 64 or 128 MB |
| Marvel vs. Capcom | `mvsc` | `mvsc.zip` | 64 or 128 MB |
| Marvel Super Heroes vs. Street Fighter | `mshvsf` | `mshvsf.zip` | 64 or 128 MB |

### What it does
- **LAN play**: two MiSTers wired to the same router find each other. There is nothing to type.
- **Online room** (*Stanza online*): one player creates a room and tells the other an 8-character code. The data goes through a server, so the players do not receive each other's IP address and do not open ports on their own routers. You need a server: you can run it yourself.
- **Online by IP** (*Online con IP*): a direct connection between two homes, with no server. You enter IP, port and secret word in a menu, with a keyboard or a pad.
- **Rollback**: when an input arrives late the game goes on with a prediction; if it was wrong, the game goes back and replays the right frames.
- **Automatic delay**: the line is measured at the start and an input delay of 1 to 4 frames is chosen.
- **Sync check**: about twice a second the two MiSTers compare the complete state of the game. If it differs, the match stops and a notice appears.
- **Notices on the picture**: waiting, connected, synchronised with a 3-2-1 countdown, and the reason when the match ends.
- **Continuous picture and sound**: the video signal does not stop during a rollback, so a CRT stays locked.

### Installation
- **On the MiSTer:** download [CPS2-Open-Net_v1.6.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Open-Net_v1.6.zip) and follow the [English guide](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDE_EN.md).
- **Room server**, optional and for only one person in the group: download [CPS2-Open-Net-Server_v1.6.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Open-Net-Server_v1.6.zip) and follow the [server guide](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/SERVER_GUIDE_EN.md), which covers Synology too.

ROMs are not included and will not be provided.

### What has been tested
| Test | Where | Result |
|---|---|---|
| Rollback on one MiSTer | real hardware | 119 rollbacks of 3 frames, 0 different states |
| LAN matches with 1.6 and its final core: Super SF II, Alpha, Alpha 2, Alpha 3 (three times) | two real MiSTers, 6 matches in a row with no restart | 102,243 frames, 3,410 good checks, 0 bad, speed between 99.1% and 99.4% |
| LAN matches with the test versions of 1.6: the other new games | two real MiSTers | at least one match for each game, 0 bad checks, speed between 97.5% and 99.4% |
| LAN match, program v6, Super SF II X | two real MiSTers | 34,762 frames, 1,159 good checks, 0 bad, speed 99.37% |
| LAN match, version 1.0 (same core and same program as 1.5) | two real MiSTers | 18,648 frames, 622 good checks, 0 bad, speed 99.35% |
| Online room, server on a Synology NAS | two real MiSTers in the same home | 19,712 frames, 658 good checks, 0 bad, speed 99.34%, 0 direct packets between the two |
| Online room between two homes, no port opened by the players | simulated routers | normal match; the other player's IP in none of the more than 3,000 packets captured on each side |
| Direct Internet with a ping of 20, 60 and 100 ms | simulation | speed between 98.5% and 98.9% |
| Direct Internet with a ping of 160 ms | simulation | speed 85.4%: too slow to play well |
| Online by IP, two homes, port open in only one | simulated routers | normal match |
| One cable between two MiSTers, no router | simulation only | **not yet tested on real MiSTers** |

### Limits
- Two players. Games for 3 or 4 players or with a spinner are not supported.
- There were no rollbacks in the matches between real MiSTers above, because the ping at home was about 1 ms or less: rollbacks in a real match over the Internet are still to be verified.
- The core replays frames at normal speed, so a rollback of 3 frames costs about 3 frames of time (51.7 ms measured).
- Packets are signed (HMAC-SHA256) but **not encrypted**.
- With **Online by IP** your friend can see your address. With rooms they cannot, but whoever runs the server can.
- There is no public server: somebody in the group has to run one. There are no accounts, player list, rankings or replays.
- Menu and notices are in Italian only. The English guide translates them.

### Next steps
Test a match over the Internet between two homes. Then other CPS2 games: each one will be added only after it has been tested.

### Open source
All the code of this project is in this repository, under the [GPL-3.0](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/LICENSE) licence:
- `core/`: the circuit added to jtcores and the tools to build it;
- `program/`: the match program and the menu, in C;
- `server/`: the room server, in Go, with the files for the container;
- `sd-card/`: the files to copy to the SD card, the same as in the zip.

To build it: [docs/BUILD.md](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/BUILD.md).

### Credits and notes
- The CPS2 core is by Jose Tejada (Jotego): [jtcores](https://github.com/jotego/jtcores). This is a modified version, not made nor supported by him.
- **If you find errors or network play does not work, please report it**: open an [Issue](https://github.com/bonna79/CPS2-Net_MiSTer/issues) and attach `cps2opennet/risultato_online.txt` from both MiSTers.
- This is not an official MiSTer or Capcom project. Game names and trademarks belong to their owners.
