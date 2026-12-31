/* The match file of SPEC.md. GPL-3.0-or-later */
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct { char match_id[128]; char game[16]; uint8_t rom[32], key[32], token[16]; int version, player, local_port, delay; int have_peer, have_relay; char peer_ip[48], relay_ip[48]; int peer_port, relay_port; unsigned seen; } setup;
/* 0 = ok, otherwise *err says why. match_id is filled whenever it could be read */
int setup_parse(const char *txt, size_t len, setup *s, const char **err);
