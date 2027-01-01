# CPS2 Open Net 1.5 beta guide

[Versione italiana](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_IT.md)

> **This is a beta.** LAN play and online rooms work on two real MiSTers in the same home. A match between two homes, over the Internet, has only been tested in simulation: it may have problems.
>
> **Use a network cable, through a router.** Wi-Fi is not supported. A cable straight from one MiSTer to the other, with no router, has not been tested on real MiSTers yet.
>
> Menu and notices are in Italian. This guide gives the original text and its meaning.

## 1. What you need
This applies to both players:
- a MiSTer with a DE10-Nano and an SDRAM module. The game takes about 24 MB; we have not tested every kind of module;
- a network cable between the MiSTer and the router;
- the same CPS2 Open Net package: core and program must be identical;
- your own ROMs of Super Street Fighter II X (`ssf2xj`) in MAME format, plus `qsound.zip`. **They are not included.**

## 2. Install the package
1. Download [CPS2-Net_v1.5-beta.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Net_v1.5-beta.zip) and extract it.
2. Copy the folders `Scripts`, `_Arcade` and `cps2net` to the root of the SD card, which is `/media/fat` over the network. Merge the folders, do not replace them.
3. Put the ROMs in `/media/fat/games/mame`:
   - `qsound.zip`;
   - a merged `ssf2t.zip`, with the folder `ssf2xj` inside. As an alternative, `ssf2xj.zip` together with `ssf2t.zip`.

The normal CPS2 core is not touched. If you update from 1.0, copy everything over it. To keep your Online con IP settings, do not overwrite `cps2net/online.ini`. The ROMs stay where they are.

Installed files:

| File | Purpose |
|---|---|
| `Scripts/cps2net.sh` | the menu to launch |
| `_Arcade/CPS2 rollback test - SSF2X.mra` | the description of the game |
| `_Arcade/cores/jtcps2net.rbf` | the core |
| `cps2net/` | program, settings and results |

## 3. Check that the two MAC addresses differ
You need this step if you have **two MiSTers in the same home**. The DE10-Nano has no MAC address of its own: by default every MiSTer uses `02:03:04:05:06:07`, and copying an SD card also copies the MAC that was set on it. Two equal MACs on the same network cause lost packets.

The menu notices it and changes one of them until the next restart. To fix it for good, on **only one** of the two MiSTers:
1. Make a copy of `/media/fat/linux/u-boot.txt`, if it exists.
2. Open it, or create it as a plain text file.
3. If there is already an `ethaddr=` line, change only its last two digits. If there is none, add `ethaddr=02:03:04:05:06:08`. There must be only one `ethaddr=` line; leave the other lines alone.
4. Power off and on again. The router may assign a new IP address.

## 4. Open the menu
From the main MiSTer menu: **Scripts**, then **cps2net**.

| Action | Keyboard | Pad |
|---|---|---|
| Move | arrows | directions |
| Select | Enter | button 1 |
| Go back | Esc | button 2 |
| Delete a character | Backspace or Tab | button 4 |

| Menu entry | Meaning |
|---|---|
| Gioca in LAN | LAN play: two MiSTers in the same home |
| Stanza online | Online room: two homes, with a code and a server; IP hidden |
| Online con IP | Online by IP: two homes, direct connection, no server |
| Prova da solo | Test alone: rollback test on one MiSTer |
| Esci | Exit |

## 5. LAN match
1. Connect both MiSTers to the same router with a cable.
2. On both, open `cps2net` and choose **Gioca in LAN**.
3. They find each other, check the line and decide who is player 1 and who is player 2. Then the game starts.
4. Continue from section 8.

You do not need to open any port on the router. On a LAN the program uses UDP ports 7000 and 7001 and gives each MiSTer an extra address (198.18.x.x), which goes away at the next restart.

## 6. Online room (with a code)
This is the simplest way to play between two homes. All the data goes through a server: the players do not receive each other's IP address and **neither of them opens ports on their own router**. On real MiSTers it has been tested within one home; between two homes only in simulation.

You need a room server. **There is no public one:** somebody in the group runs it, for example on a Synology NAS, following the [server guide](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/SERVER_GUIDE_EN.md). Whoever runs it gives you the address.

1. On both MiSTers open `cps2net` and choose **Stanza online** (online room).
2. In the field **Server** enter the address of the server, for example `203.0.113.20:7100`. You only do this once. A player in the same home as the server uses its home IP instead, followed by `:7100`.
3. One player chooses **Crea una stanza** (create a room) and tells the other the code on the screen. Whoever creates the room is player 1.
4. The other chooses **Entra con un codice** (enter with a code) and types the 8 characters. The dash is not needed, and capital or small letters make no difference.
5. Continue from section 8.

A code is good for one match only: to play again, create another room. The menu shows the ping: the one between the two of you is the sum of the two legs to the server.

## 7. Online by IP (direct, WAN)
This needs no server, but one of the two has to open a port and each player sees the other's IP.

### Set up the router
**Only one of the two players has to open the port.** If you both can, even better. On the router of the player who opens it:
1. Read the MiSTer's address at home: it is the line "Tuo IP in casa" in **Online con IP**.
2. Reserve that address for the MiSTer, so that it does not change. The setting is usually called "DHCP reservation", "static IP" or "IP-MAC binding".
3. Open the port. The setting is usually called "port forwarding", "port mapping", "virtual server" or "NAT". Enter:
   - protocol: **UDP** (not TCP);
   - external port: **7000**;
   - internal port: **7000**;
   - internal address: the MiSTer's.
4. Save. Restart the router if it asks for it.

**Beware of CGNAT.** Compare the Internet (WAN) address shown in the router with the one shown by a "what is my IP" website. If they differ, your provider shares one address among several customers and opening the port does not work. In that case the other player has to open it, or you can ask your provider for a public IP.

Do not put the MiSTer in the DMZ and do not open other ports: one is enough.

### Fill in the settings
On both MiSTers open `cps2net` and choose **Online con IP**:

| Field | Meaning | What to enter |
|---|---|---|
| Giocatore | Player | one enters **1**, the other **2** |
| IP amico | Friend's IP | the **public** IP address of the other player |
| Porta UDP | UDP port | **7000**, the same for both |
| Parola | Secret word | the same for both, at least 8 characters, case sensitive |

Press Enter (button 1) to edit a field. With a pad, up and down change the character and right moves to the next one. Then choose **Salva e gioca** (save and play); **Salva e torna indietro** means save and go back. Agree to start at about the same time: each side waits for the other for 10 minutes at most.

A home's public address can change: if one day you can no longer connect, check it again.

### What line you need
In simulation the game keeps between 98.5% and 98.9% of its speed with a ping of 20 to 100 ms. At 160 ms it drops to 85%. A match uses less than 0.1 Mbit per second. A stable line matters more than a fast one.

## 8. What happens after launch
1. The game starts and runs by itself for about 45 seconds. **Do not insert a coin yet.**
2. The picture stops and these notices appear:

| Notice | Meaning |
|---|---|
| IN ATTESA DELL'ALTRO GIOCATORE | waiting for the other player: the other MiSTer has not answered yet |
| COLLEGATI, PREPARO LA PARTITA | connected, preparing the match: player 2 receives the state of the game from player 1 |
| SINCRONIZZATI 3, 2, 1 | synchronised: the state has been received and verified, here we go |

3. When the countdown is over, insert a coin and press Start.

Each player uses the **player 1 controls of their own MiSTer**, coin and Start included. Do not open the OSD during the match.

## 9. End the match
One of the two goes back to the MiSTer menu. A notice appears on the other:

| Notice | Meaning |
|---|---|
| L'ALTRO GIOCATORE E' USCITO | the other player has left |
| COLLEGAMENTO PERSO | connection lost |
| SINCRONIA PERSA | sync lost, the two games were no longer equal: please report it |
| ALTRO GIOCATORE NON TROVATO | other player not found: no answer within 10 minutes |
| FILE DIVERSI | different files: core, ROM or DIP switches do not match |
| PARTITA NON AVVIATA, RIPROVA | the match did not start: both of you try again |

## 10. Test alone
The entry **Prova da solo** checks rollback on a single MiSTer. Launch it, insert a coin at once and start a fight. After 45 seconds, for one minute, the game goes back 3 frames every half second. The result is in `cps2net/risultato.txt`.

## 11. If something goes wrong
| Problem | What to check |
|---|---|
| "Il cavo di rete non e' collegato" (cable not connected) | cable and router port |
| They do not find each other on the LAN | same router, Gioca in LAN open on both, same version |
| "Trovato, ma ha file diversi" (found, but its files differ) | copy the same package to both |
| "Si vedono, ma la rete perde i dati" (they see each other, but the network loses data) | equal MACs (section 3), cable, router port. The menu also suggests a direct cable: you can try, but it has not been tested on real MiSTers yet |
| Online con IP stays on IN ATTESA | UDP port 7000, the other's public IP, same secret word, one player 1 and one player 2, CGNAT |
| "Il server non risponde" (the server does not answer) | address of the server and port 7100; the server is running; firewall and router of whoever runs it |
| "Cerco la stanza" (looking for the room) never ends | right code, same server on both, room still open on the other MiSTer |
| "File diversi: serve lo stesso zip" (different files: the same zip is needed) | copy the same package to both |
| "Server pieno, riprova fra poco" (server full, try again soon) | too many open rooms |
| Black screen after launch | ROMs missing or from another set |
| No sound at first | this is normal: this game's demo is silent |

**To report a problem** open an Issue and attach `cps2net/risultato_online.txt` from both MiSTers, after the match has ended. The file contains the MAC address but not the secret word nor the IPs. **Never publish `online.ini` and `server.ini`**: they contain the secret word, your friend's IP and the address of the server.

## 12. Security
- The program only accepts signed packets. The signature comes from the code of the room or, in Online con IP, from your secret word: use a long one and do not reuse a real password.
- Packets are not encrypted.
- With rooms the other player does not receive your IP, but whoever runs the server can see it. The code and the key of the match never reach the server.
- With Online con IP the other player sees your IP: only play with people you trust.
- On a LAN the key is agreed in the clear: fine at home, not on a network with strangers.
- If you opened a port on the router and no longer play online, you can close it.

## 13. Uninstall
Delete `Scripts/cps2net.sh`, `_Arcade/CPS2 rollback test - SSF2X.mra`, `_Arcade/cores/jtcps2net.rbf` and the folder `cps2net`.
