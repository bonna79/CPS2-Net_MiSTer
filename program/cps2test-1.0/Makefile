# exact sources of the cps2test in the 1.0 beta package: it is older than ../src and it is the one that ran on real hardware
ARM = arm-linux-gnueabihf-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -static
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Wshadow
LIB = src/crypto.c src/net.c src/rb.c src/setup.c src/platform.c src/core_mock.c src/core_mbox.c
build/arm/cps2test: tools/cps2test.c $(LIB) $(wildcard src/*.h); mkdir -p build/arm; $(ARM) $(CFLAGS) -o $@ tools/cps2test.c $(LIB)
