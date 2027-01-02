CPS2 Open Net 1.6 for MiSTer
What is tested: LAN play and online rooms have been tested on two real MiSTers in the same home, a match between two homes only in simulation. All 12 games have played at least one LAN match on real MiSTers.
Full guide, with the menu texts translated: docs/GUIDE_EN.md in the CPS2-Net_MiSTer repository

INSTALL
Merge the folders of the package into /media/fat on the SD card. Put your own ROMs (not included), qsound.zip and the zip of each game, in /media/fat/games/mame. The normal CPS2 core is not touched.
If you update from 1.0 or 1.5: the files have new names. Power the MiSTer off and on, open the new menu once (it takes over your settings by itself), then you can delete the old files: Scripts/cps2net.sh, _Arcade/CPS2 rollback test - SSF2X.mra, _Arcade/cores/jtcps2net.rbf and the folder cps2net. Both players must update: 1.6 does not play with 1.5.

GAMES (new in 1.6)
The first line of the menu is Gioco (game): go up to it and change it with left and right. Both players choose the same game. 32 MB of SDRAM are enough for ssf2t.zip (merged: Super Street Fighter II X and Turbo), ssf2.zip, sfa.zip, sfa2.zip, sfz2al.zip. A 64 or 128 MB module is needed for sfa3.zip, hsf2.zip, vsav.zip, xmvsf.zip, mvsc.zip, mshvsf.zip. With a new game, try Prova da solo (test alone) first.

USE
Main menu, Scripts, cps2opennet.
- Gioca in LAN (LAN play): connect both MiSTers to the same router with a network cable and choose it on both. A cable straight between the two, with no router, has not been tested on real MiSTers yet.
- Stanza online (online room, since 1.5): enter the address of the room server in the field Server, for example 203.0.113.20:7100. One player chooses Crea una stanza (create a room) and tells the other the 8-character code, the other chooses Entra con un codice (enter with a code). The players do not open ports and do not receive each other's IP address; whoever runs the server can see both. Somebody in the group has to run the server: docs/SERVER_GUIDE_EN.md in the repository.
- Online con IP (online by IP, direct, no server): one is player 1, the other player 2; enter the public IP of the other player, the same UDP port and the same secret word of at least 8 characters. At least one of the two must forward that UDP port on the router to the MiSTer.
- Prova da solo (test alone): rollback test on one MiSTer.
After 45 to 60 seconds, depending on the game, the picture stops and the notices appear. Insert the coin only after the 3, 2, 1. Each player uses the player 1 controls of their own MiSTer. Do not open the OSD during the match.

Do not show online.ini and server.ini to anyone: they contain your secret word, your friend's address and that of the server.

Core based on jtcores by Jotego, GPL-3. Not made nor supported by him. Sources: CPS2-Net_MiSTer repository.
