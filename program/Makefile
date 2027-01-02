CC ?= gcc
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Wshadow
LIB = src/crypto.c src/net.c src/rb.c src/setup.c src/platform.c src/core_mock.c src/core_mbox.c
H = $(wildcard src/*.h)
ARM = arm-linux-gnueabihf-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -static
$(shell mkdir -p build/arm)
all: build/cps2opennet build/offline build/proxy build/fakefpga build/t_crypto build/t_net
build/cps2opennet: src/match.c $(LIB) $(H); $(CC) $(CFLAGS) -o $@ src/match.c $(LIB) -lpthread
build/cps2menu: src/menu.c src/crypto.c src/crypto.h src/logo.h; $(CC) $(CFLAGS) -o $@ src/menu.c src/crypto.c
build/menusan: src/menu.c src/crypto.c src/crypto.h src/logo.h; $(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -o $@ src/menu.c src/crypto.c
build/arm/cps2menu: src/menu.c src/crypto.c src/crypto.h src/logo.h; mkdir -p build/arm; $(ARM) $(CFLAGS) -o $@ src/menu.c src/crypto.c
build/offline: tools/offline.c $(LIB) $(H); $(CC) $(CFLAGS) -o $@ tools/offline.c $(LIB)
build/proxy: tools/proxy.c; $(CC) -D_GNU_SOURCE $(CFLAGS) -o $@ tools/proxy.c
build/fakefpga: tools/fakefpga.c $(LIB) $(H); $(CC) $(CFLAGS) -o $@ tools/fakefpga.c $(LIB)
build/t_crypto: tests/t_crypto.c src/crypto.c; $(CC) $(CFLAGS) -o $@ $^
build/t_net: tests/t_net.c src/net.c src/crypto.c $(H); $(CC) $(CFLAGS) -g -fsanitize=address,undefined -o $@ tests/t_net.c src/net.c src/crypto.c
build/san: src/match.c $(LIB) $(H); $(CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -o $@ src/match.c $(LIB) -lpthread
build/tsan: src/match.c $(LIB) $(H); $(CC) $(CFLAGS) -g -fsanitize=thread -o $@ src/match.c $(LIB) -lpthread
arm: build/arm/cps2menu build/arm/cps2test build/arm/cps2opennet build/arm/offline build/arm/t_crypto
build/arm/cps2opennet: src/match.c $(LIB) $(H); mkdir -p build/arm; $(ARM) $(CFLAGS) -o $@ src/match.c $(LIB) -lpthread
build/cps2test: tools/cps2test.c $(LIB) $(H); $(CC) $(CFLAGS) -o $@ tools/cps2test.c $(LIB)
build/arm/cps2test: tools/cps2test.c $(LIB) $(H); mkdir -p build/arm; $(ARM) $(CFLAGS) -o $@ tools/cps2test.c $(LIB)
build/arm/offline: tools/offline.c $(LIB) $(H); mkdir -p build/arm; $(ARM) $(CFLAGS) -o $@ tools/offline.c $(LIB)
build/arm/t_crypto: tests/t_crypto.c src/crypto.c; mkdir -p build/arm; $(ARM) $(CFLAGS) -o $@ $^
fuzz: build/fuzz_net build/fuzz_json
build/fuzz_net: fuzz/fuzz_net.c $(LIB) $(H); clang -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -o $@ fuzz/fuzz_net.c src/crypto.c
build/fuzz_json: fuzz/fuzz_json.c src/setup.c $(H); clang -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -o $@ fuzz/fuzz_json.c src/setup.c
.PHONY: all arm fuzz
