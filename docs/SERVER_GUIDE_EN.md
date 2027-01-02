# CPS2 Open Net 1.6 room server guide

[Versione italiana](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDA_SERVER_IT.md) · [Guide for players](https://github.com/bonna79/CPS2-Net_MiSTer/blob/main/docs/GUIDE_EN.md)

> **What is tested.** The server has been tested on an Intel-based Synology NAS with two real MiSTers in the same home. Between two homes, over the Internet, it has only been tested in simulation.

The server connects two MiSTers with an 8-character code. All the data of the match goes through it, so the players do not receive each other's IP address and do not open ports on their own routers. **One server is enough for the whole group**: people who only play do not install it.

It uses one port only, **UDP 7100**. It stores nothing on disk and does not write the players' addresses in the log.

## 1. Where to run it
| Where | Pros | Cons |
|---|---|---|
| NAS or Linux computer at home | no extra cost | whoever uses it sees your home IP |
| Rented Linux server | nobody sees your home IP | you pay for it, usually every month |

It runs on Linux with a 64-bit Intel or AMD processor, or with a 64-bit or 32-bit (ARMv7) ARM one. On real hardware it has only been tested on Intel. Choose a place close to the players: the ping between the two players is the sum of the two legs to the server.

## 2. Install it on Synology
You need a model with **Container Manager** in Package Center. On DSM versions older than 7.2 the package is called Docker and is different: this guide is for Container Manager. The names below are those of the English DSM and may differ slightly from yours.

1. Install **Container Manager** from **Package Center**.
2. Download [CPS2-Open-Net-Server_v1.6.zip](https://github.com/bonna79/CPS2-Net_MiSTer/raw/main/download/CPS2-Open-Net-Server_v1.6.zip) and extract it on your computer.
3. In **File Station** open the folder `docker` and create `cps2opennet-server` inside it.
4. Upload `docker-compose.yml`, `start.sh` and the folder `bin` to that folder.
5. Open **Container Manager**, **Project**, **Create**.
6. As the name enter `cps2opennet-server`. As the path choose the folder you have just created. When it asks whether to use the existing `docker-compose.yml`, confirm.
7. On the web portal page leave the box **empty** and go on.
8. Finish the wizard. At the first start the NAS downloads a small system image (busybox).
9. Check: **Container**, **cps2opennet-server**, tab **Log**. There must be a line with `ready on UDP 0.0.0.0:7100`.
10. If the DSM firewall is on: **Control Panel**, **Security**, **Firewall**, **Edit Rules**, and allow port **7100 UDP**.

## 3. Install it on another Linux
With Docker, in the extracted folder:
```
docker compose up -d
docker logs cps2opennet-server
```
Without Docker: `sh start.sh`. To use another port: `PORT=7200 sh start.sh`, or change `PORT` in `docker-compose.yml`.

## 4. Make it reachable from outside
If the server is at home, on the router of that home:
1. Reserve the NAS's home IP for it, so that it does not change ("DHCP reservation" or "static IP").
2. Open the port ("port forwarding", "port mapping" or "NAT"):
   - protocol: **UDP**;
   - external port: **7100**;
   - internal port: **7100**;
   - internal address: the NAS's.

**Do not open other ports of the NAS** and do not put it in the DMZ: the control panel of the NAS does not need to be reachable in order to play.

If the WAN address shown in the router differs from the one shown by a "what is my IP" website, your provider uses CGNAT: nobody can get in from outside. You need a public IP, or a rented server.

To test at home, with both MiSTers on the same network as the NAS, you do not need to open anything.

## 5. What the players enter
On the MiSTer: **Scripts**, **cps2opennet**, **Stanza online** (online room), field **Server**.

| Where the MiSTer is | What to enter |
|---|---|
| in the same home as the server | the server's home IP, for example `NAS-IP:7100` |
| in another home | the public IP of the server's home, for example `203.0.113.20:7100` |

It must be an IP address: names such as `home.example.com` do not work. The public IP of a home can change; if it does, tell the players the new one.

## 6. Read the log
A new line appears when something changes. The time inside the line is UTC.

| Line | Meaning |
|---|---|
| `rooms waiting 1, matches 0` | a room is waiting for the second player |
| `rooms waiting 0, matches 1` | a match is being played or prepared |
| `rooms waiting 0, matches 0` | nothing going on; a finished match goes away after about a minute |

`matches since the start` counts the matches since the server was started.

## 7. What it hides and what it does not
- A player never receives the other player's IP.
- Whoever runs the server can find the IP addresses of those who connect. Whoever uses the server knows its address.
- The code of the room and the key of the match do not reach the server.
- Packets are signed but not encrypted: whoever runs the server could read the data of the match.
- The server only forwards data between the two players of a room, with a speed limit, and at most 200 rooms at a time (`ROOMS` in `docker-compose.yml`).
- There are no accounts: whoever knows the address of the server can create rooms. Give it only to the people you choose.

## 8. Update or remove it
- **From 1.5:** the 1.5 server also works with 1.6 MiSTers, so there is no need to change it. Only the name is different in 1.6. If you replace it, remove the old one (`cps2net-server`) first: they use the same port.
- **Update:** stop the project, replace the files, start it again. Matches in progress are lost.
- **Remove:** delete the project in Container Manager, then the folder `cps2opennet-server`, and close the port on the router.
