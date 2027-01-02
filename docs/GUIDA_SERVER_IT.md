# Guida al server delle stanze di CPS2 Open Net 1.6

[English version](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/SERVER_GUIDE_EN.md) · [Guida per chi gioca](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_IT.md)

> **Cosa è provato.** Il server è stato provato su un NAS Synology con processore Intel e con due MiSTer veri nella stessa casa. Fra due case, via Internet, è stato provato solo in simulazione.

Il server collega due MiSTer con un codice di 8 caratteri. Tutti i dati della partita passano da lui, quindi i giocatori non ricevono l'IP l'uno dell'altro e non aprono porte sul proprio router. **Basta un server per tutto il gruppo**: chi gioca soltanto non deve installarlo.

Usa una sola porta, **UDP 7100**. Non salva niente su disco e non scrive gli indirizzi dei giocatori nel log.

## 1. Dove tenerlo
| Dove | Pro | Contro |
|---|---|---|
| NAS o computer Linux a casa | non costa niente in più | chi lo usa vede l'IP di casa tua |
| Server Linux a noleggio | nessuno vede l'IP di casa tua | si paga, di solito ogni mese |

Funziona su Linux con processore Intel o AMD a 64 bit, oppure ARM a 64 o 32 bit (ARMv7). Su hardware vero è stato provato solo su Intel. Scegli un posto vicino a chi gioca: il ping fra i due giocatori è la somma dei due tratti fino al server.

## 2. Installarlo su Synology
Serve un modello con **Container Manager** nel Centro pacchetti. Con DSM più vecchi del 7.2 il pacchetto si chiama Docker ed è diverso: questa guida vale per Container Manager.

1. Installa **Container Manager** dal **Centro pacchetti**.
2. Scarica [CPS2-Open-Net-Server_v1.6.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Open-Net-Server_v1.6.zip) ed estrailo sul computer.
3. In **File Station** apri la cartella `docker` e al suo interno crea `cps2opennet-server`.
4. Carica in quella cartella `docker-compose.yml`, `start.sh` e la cartella `bin`.
5. Apri **Container Manager**, **Progetto**, **Crea**.
6. Come nome scrivi `cps2opennet-server`. Come percorso scegli la cartella appena creata. Quando chiede se usare il `docker-compose.yml` esistente, conferma.
7. In **Impostazioni portale Web** lascia la casella **vuota** e premi **Avanti**.
8. Completa la procedura. Al primo avvio il NAS scarica una piccola immagine di sistema (busybox).
9. Controlla: **Container**, **cps2opennet-server**, scheda **Log**. Deve esserci una riga con `ready on UDP 0.0.0.0:7100`.
10. Se il firewall di DSM è attivo: **Pannello di controllo**, **Sicurezza**, **Firewall**, **Modifica regole**, e consenti la porta **7100 UDP**.

## 3. Installarlo su un altro Linux
Con Docker, nella cartella estratta:
```
docker compose up -d
docker logs cps2opennet-server
```
Senza Docker: `sh start.sh`. Per usare un'altra porta: `PORT=7200 sh start.sh`, oppure cambia `PORT` in `docker-compose.yml`.

## 4. Farlo raggiungere da fuori
Se il server è a casa, sul router di quella casa:
1. Riserva al NAS il suo IP di casa, così non cambia ("prenotazione DHCP" o "IP statico").
2. Apri la porta ("port forwarding", "mappatura porte" o "NAT"):
   - protocollo: **UDP**;
   - porta esterna: **7100**;
   - porta interna: **7100**;
   - indirizzo interno: quello del NAS.

**Non aprire altre porte del NAS** e non metterlo in DMZ: il pannello di controllo del NAS non deve essere raggiungibile per giocare.

Se l'indirizzo WAN scritto nel router è diverso da quello mostrato da un sito che dice "qual è il mio IP", il tuo operatore usa il CGNAT: da fuori non si entra. Serve un IP pubblico, oppure un server a noleggio.

Per provare in casa, con i due MiSTer nella stessa rete del NAS, non serve aprire niente.

## 5. Cosa scrivono i giocatori
Sul MiSTer: **Scripts**, **cps2opennet**, **Stanza online**, voce **Server**.

| Dove si trova il MiSTer | Cosa scrivere |
|---|---|
| nella stessa casa del server | l'IP del server in casa, per esempio `IP-DEL-NAS:7100` |
| in un'altra casa | l'IP pubblico della casa del server, per esempio `203.0.113.20:7100` |

Va scritto un indirizzo IP: i nomi come `casa.esempio.it` non funzionano. L'IP pubblico di casa può cambiare; se succede, comunica quello nuovo.

## 6. Leggere il log
Una riga nuova compare quando cambia qualcosa. L'orario dentro la riga è UTC.

| Riga | Significato |
|---|---|
| `rooms waiting 1, matches 0` | una stanza aspetta il secondo giocatore |
| `rooms waiting 0, matches 1` | una partita è in corso o si sta preparando |
| `rooms waiting 0, matches 0` | niente in corso; una partita finita sparisce dopo circa un minuto |

`matches since the start` conta le partite da quando il server è acceso.

## 7. Cosa nasconde e cosa no
- Un giocatore non riceve mai l'IP dell'altro.
- Chi gestisce il server può risalire agli IP di chi si collega. Chi usa il server ne conosce l'indirizzo.
- Il codice della stanza e la chiave della partita non arrivano al server.
- I pacchetti sono firmati ma non cifrati: chi gestisce il server potrebbe leggere i dati della partita.
- Il server inoltra dati solo fra i due giocatori di una stanza, con un limite di velocità, e al massimo 200 stanze insieme (`ROOMS` in `docker-compose.yml`).
- Non ci sono account: chi conosce l'indirizzo del server può creare stanze. Dallo solo a chi vuoi.

## 8. Aggiornarlo o toglierlo
- **Dalla 1.5:** il server 1.5 funziona anche con i MiSTer 1.6, quindi non serve cambiarlo. Nella 1.6 è cambiato solo il nome. Se lo sostituisci, togli prima quello vecchio (`cps2net-server`): usano la stessa porta.
- **Aggiornare:** ferma il progetto, sostituisci i file, riavvialo. Le partite in corso cadono.
- **Togliere:** elimina il progetto in Container Manager, poi la cartella `cps2opennet-server`, e chiudi la porta sul router.
