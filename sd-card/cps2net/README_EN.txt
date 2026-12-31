CPS2-Net 1.0 beta for MiSTer
This is a beta: LAN play has been tested on two real MiSTers, Internet play only in simulation. It works with one game only: Super Street Fighter II X (ssf2xj).
Full guide, with the menu texts translated: docs/GUIDE_EN.md in the CPS2-Net_MiSTer repository

INSTALL
Merge the folders of the package into /media/fat on the SD card. Put your own ROMs (not included), a merged ssf2t.zip and qsound.zip, in /media/fat/games/mame. The normal CPS2 core is not touched.

USE
Main menu, Scripts, cps2net.
- Gioca in LAN (LAN play): connect both MiSTers to the same router with a network cable and choose it on both. A cable straight between the two, with no router, has not been tested on real MiSTers yet.
- Gioca online (online play): one is player 1, the other player 2; enter the public IP of the other player, the same UDP port and the same secret word of at least 8 characters. At least one of the two must forward that UDP port on the router to the MiSTer.
- Prova da solo (test alone): rollback test on one MiSTer.
After about 45 seconds the picture stops and the notices appear. Insert the coin only after the 3, 2, 1. Each player uses the player 1 controls of their own MiSTer. Do not open the OSD during the match.

Do not show online.ini to anyone: it contains your secret word and your friend's address.

Core based on jtcores by Jotego, GPL-3. Not made nor supported by him. Sources: CPS2-Net_MiSTer repository.
