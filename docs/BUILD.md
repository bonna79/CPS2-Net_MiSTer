# Building CPS2 Open Net

Everything here was built on Ubuntu Linux. ROMs are not needed to build.

## Layout
| Folder | Content |
|---|---|
| `core/rtl` | the save engine, the mailbox to the ARM, video and audio during a rollback |
| `core/tools` | turn the jtcores RTL into a netlist whose whole state can be saved and restored |
| `core/netlist` | the result of those tools for the released core. It is generated: change the tools or jtcores, not this file |
| `core/quartus` | `apply.py`, which puts everything into a jtcores tree, and timing scripts |
| `core/sim` | Verilator bench. It needs your own ROM and a game state, which are not included |
| `program` | match program, menu and tests |
| `server` | room server and container files |
| `sd-card` | files of the release |

## Program (ARM)
Needs `make` and `arm-linux-gnueabihf-gcc`.
```
cd program
make build/arm/cps2opennet build/arm/cps2menu
make -C cps2test-1.0 build/arm/cps2test
```
Copy the three files to `sd-card/cps2opennet/`. With gcc 13.3.0 they come out identical, byte for byte, to the released ones. `cps2test` has its own copy of the sources because the released one is slightly older than the rest: it is the version that ran on real hardware. `make build/arm/cps2test` builds the current one, which has only been tested on a PC.

## Program tests (PC)
Needs `gcc` with the sanitizers, and Python 3. The FPGA is replaced by a model, so no MiSTer is needed.
```
cd program
make build/t_net build/t_crypto && build/t_net && build/t_crypto
make -j4 all build/san && python3 tests/t_match.py
```
`tm_*.py` test the menu. They need root, because they create network namespaces, plus the Python packages `pyte` and `wcwidth` and the programs built with `make all build/menusan build/cps2menu build/cps2test`. `tm_e2e.py` plays a whole match started from the menu with the ARM programs, so it also needs `make arm` and `qemu-arm-static`. `nat.py` simulates two home routers and needs `iptables`. `say.py` checks the on-screen notices and needs `numpy` and `Pillow`.

## Room server
Needs Go 1.22 or newer, nothing else.
```
cd server
go test ./...
for a in amd64 arm64 arm; do CGO_ENABLED=0 GOOS=linux GOARCH=$a GOARM=7 go build -buildvcs=false -trimpath -ldflags "-s -w" -o bin/cps2opennet-server-$a .; done
```
`program/tests/rooms.py` plays a whole match through the server, behind two simulated home routers, and checks that the address of the other player is in no packet. It needs root, `iptables`, `pyte`, `make all build/cps2menu` and the amd64 server copied to `program/build/cps2opennet-server`. `tm_rooms.py` tests the room pages of the menu.

## Core
Base: [jtcores](https://github.com/jotego/jtcores) commit `8eb37139863520b478a80d3e1f486da5433585c6`, with its submodules. Compiler: Quartus 20.1.1 Lite, the one in the Docker image `jotego/jtcore20`.

1. Get a clean jtcores tree at that commit.
2. Put the engine into it. Every edit must match exactly once, so the script stops if the commit is a different one:
   ```
   python3 core/quartus/apply.py <jtcores tree> core/netlist
   ```
3. Compile. The 1.6 core uses seed 2 (the one of 1.0 and 1.5 used seed 5):
   ```
   jtcore cps2 -mister --nodbg --nolinter --seed 2
   ```
4. Check the timing at every corner of the chip, with `quartus_sta -t core/quartus/corners.tcl jtcps2` in the project folder.
5. Rename the result to `jtcps2opennet.rbf`.

### Generating the netlist again
Needed only if you change jtcores or `core/tools`. Needs Yosys 0.33, [sv2v](https://github.com/zachjs/sv2v) and a second jtcores tree, not modified, where the MiSTer project of `cps2` has already been generated.
```
JT=<jtcores tree> GEN=<second tree>/cores/cps2/mister QROOT=<root of the paths in files.qip> \
  core/tools/gen.sh hw <output folder>
```
