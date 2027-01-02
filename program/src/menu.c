// SPDX-License-Identifier: GPL-3.0-or-later
/* Menu of the match program for the MiSTer's Scripts terminal: keyboard or pad (the MiSTer turns the pad into arrows, Enter = button 1, Esc = button 2, Tab = button 4).
   LAN: finds the other MiSTer by itself, on a router or on one cable between the two. Online: edits online.ini on the screen.
   Room: one creates it, the other enters its code; everything goes through the server of the rooms, which hides the addresses of the players (server/hub.go).
   usage: cps2menu <cps2opennet folder> <core file> <file for the LAN settings>     exit: 10 play LAN or room, 11 play online, 12 test alone, 0 leave */
#define _GNU_SOURCE
#include "crypto.h"
#include "logo.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/vt.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

enum { K_NONE = 0, K_UP = 256, K_DOWN, K_LEFT, K_RIGHT, K_DEL, K_END, K_ENTER, K_ESC, K_BACK };
static struct termios old; static int raw;
static void tty_off(void) { if (raw) { tcsetattr(0, TCSANOW, &old); raw = 0; if (write(1, "\033[0m\033[?25h\033[2J\033[H", 18) < 0) {} } }
static void on_sig(int s) { tty_off(); _exit(128 + s); }
static int64_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
static int byte_in(int wait) { struct pollfd p = {0, POLLIN, 0}; unsigned char c; if (poll(&p, 1, wait) <= 0) return -1; ssize_t n = read(0, &c, 1); if (n == 0) { tty_off(); exit(0); } return n == 1 ? c : -1; }
static int key(int wait) {
    int c = byte_in(wait); if (c < 0) return K_NONE;
    if (c == '\r' || c == '\n') return K_ENTER;
    if (c == 127 || c == 8) return K_BACK;
    if (c == 9) return K_DEL;
    if (c == 3) { tty_off(); exit(0); }
    if (c != 27) return c >= 32 && c < 127 ? c : K_NONE;
    c = byte_in(40); if (c < 0) return K_ESC;
    if (c != '[' && c != 'O') return K_NONE;
    int n = 0; while ((c = byte_in(40)) >= 0 && (isdigit(c) || c == ';')) n = isdigit(c) ? n * 10 + c - '0' : 0;
    return c == 'A' ? K_UP : c == 'B' ? K_DOWN : c == 'C' ? K_RIGHT : c == 'D' ? K_LEFT : c == '~' && n == 3 ? K_DEL : K_NONE;
}
/* 38 columns by 14 rows: it also fits the terminal of a 240 line CRT */
#define BG "\033[0;37;44m"
static int X0, Y0;
static void at(int row, const char *col, const char *f, ...) {
    char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    printf("\033[%d;%dH%s%-38.38s" BG, Y0 + row, X0, col, b);
}
#define TXT BG
#define DIM "\033[0;36;44m"
#define SEL "\033[0;30;43m"
#define TIT "\033[1;33;44m"
#define ERR "\033[1;37;41m"
#define OKC "\033[1;32;44m"
/* The logo is a real picture: it goes straight into the frame buffer under the Linux console, above the text. Over SSH, or where there is no room, only the text.
   Returns how many rows of the terminal it needs, 0 = no logo; with draw it also paints it in the first y_rows rows */
static int logo(int rows, int y_rows, int draw) {
    struct stat st; struct vt_stat v; struct fb_var_screeninfo i; struct fb_fix_screeninfo x;
    if (fstat(1, &st) || !S_ISCHR(st.st_mode) || major(st.st_rdev) != 4 || ioctl(1, VT_GETSTATE, &v) || v.v_active != minor(st.st_rdev)) return 0;      /* not on the screen now */
    int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC); if (fd < 0) return 0;
    int need = 0; uint8_t *l = 0; uint32_t *sum = 0;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &i) || ioctl(fd, FBIOGET_FSCREENINFO, &x) || i.bits_per_pixel != 32 || rows < 1 || i.yres < 200 || i.xres < 320) goto out;
    int ch = i.yres / rows, flat = i.yres < 300 && i.xres > 2 * i.yres;                   /* 640x240 on a CRT: every dot is twice as tall as it is wide */
    int w = flat ? i.xres * 7 / 10 : i.xres * 46 / 100, h = (int64_t)w * LOGO_H / LOGO_W / (flat ? 2 : 1); need = h / ch + 2;
    if (!draw) goto out;
    int room = y_rows * ch; if (room < h) { need = 0; goto out; }
    int x0 = (i.xres - w) / 2, y0 = (room - h) * 2 / 5; l = malloc(w * 4); sum = calloc(w * 3, sizeof *sum); if (!l || !sum) goto out;
    static const uint8_t C[3][3] = {{0, 0, 0}, {12, 13, 198}, {241, 240, 0}}; static uint8_t row[LOGO_W]; const unsigned char *p = LOGO; int ys = -1;
    for (int y = 0; y < h; y++) {                          /* every dot of the screen is the average of the dots of the logo that it covers */
        int a = (int64_t)y * LOGO_H / h, b = (int64_t)(y + 1) * LOGO_H / h, n = b - a; memset(sum, 0, w * 3 * sizeof *sum);
        for (; ys < b - 1;) {
            ys++; if (*p == 255) p++; else for (int k = *p++, q = 0; k; k--, p += 2) { int len = (p[0] & 63) << 8 | p[1]; memset(row + q, p[0] >> 6, len); q += len; }
            if (ys >= a) for (int c = 0; c < w; c++) for (int q = (int64_t)c * LOGO_W / w, e = (int64_t)(c + 1) * LOGO_W / w; q < e; q++) sum[c * 3 + row[q]]++;
        }
        off_t at = (off_t)(y0 + y + i.yoffset) * x.line_length + (x0 + i.xoffset) * 4; if (pread(fd, l, w * 4, at) != w * 4) break;
        for (int c = 0; c < w; c++) {
            uint32_t d; memcpy(&d, l + c * 4, 4); int off[3] = {i.red.offset, i.green.offset, i.blue.offset}; uint32_t *s = sum + c * 3, t = s[0] + s[1] + s[2], o = 0; if (!t || !n) continue;
            for (int k = 0; k < 3; k++) o |= ((d >> off[k] & 255) * s[0] + C[1][k] * s[1] + C[2][k] * s[2]) / t << off[k];
            memcpy(l + c * 4, &o, 4);
        }
        if (pwrite(fd, l, w * 4, at) != w * 4) break;
    }
out: free(l); free(sum); close(fd); return need;
}
static void page(const char *title) {
    static int cols, rows; struct winsize w = {0}; ioctl(1, TIOCGWINSZ, &w); if (!w.ws_col) { w.ws_col = 80; w.ws_row = 24; }
    if (w.ws_col != cols || w.ws_row != rows) {            /* the first time; afterwards only the text changes, or the logo would flicker at every key */
        cols = w.ws_col; rows = w.ws_row; X0 = cols > 38 ? (cols - 38) / 2 + 1 : 1; Y0 = rows > 14 ? (rows - 14) / 2 + 1 : 1;
        int need = logo(rows, 0, 0); if (need && need > Y0 - 1) { if (need + 14 <= rows) Y0 = need + 1; else need = 0; }
        printf(BG "\033[2J\033[?25l"); fflush(stdout); if (need) logo(rows, Y0 - 1, 1);
    } else for (int i = 0; i < 14; i++) at(i, TXT, "");
    at(0, TIT, "CPS2 OPEN NET"); at(1, DIM, "%s", title);
}

static char dir[200], core[300], lan_file[200], err[60];
/* games: giochi.txt has one line for each, MAME name|name in the menu|ROM file|seconds|1 = tried on real MiSTers|MRA. The choice is kept in gioco.txt, which the scripts read */
static struct { char id[16], name[26], rom[24]; int tried; } games[40]; static int ngames, game;
static void games_read(void) {
    char p[300], l[400], now[16] = ""; snprintf(p, sizeof p, "%s/gioco.txt", dir); FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%15s", now) != 1) now[0] = 0; fclose(f); }
    snprintf(p, sizeof p, "%s/giochi.txt", dir); f = fopen(p, "r"); ngames = game = 0; if (!f) return;
    while (ngames < 40 && fgets(l, sizeof l, f)) if (*l != ';' && sscanf(l, "%15[^|]|%25[^|]|%23[^|]|%*d|%d|", games[ngames].id, games[ngames].name, games[ngames].rom, &games[ngames].tried) == 4) { if (!strcmp(now, games[ngames].id)) game = ngames; ngames++; }
    fclose(f);
}
static int game_write(void) { char p[300]; snprintf(p, sizeof p, "%s/gioco.txt", dir); FILE *f = fopen(p, "w"); if (!f) return -1; fprintf(f, "%s\n", games[game].id); int bad = fflush(f) || fsync(fileno(f)); return fclose(f) || bad ? -1 : 0; }
typedef struct { char player[4], ip[20], port[8], word[72]; } conf;
static void conf_read(conf *c) {
    memset(c, 0, sizeof *c); strcpy(c->player, "1"); strcpy(c->port, "7000"); char p[300], l[300]; snprintf(p, sizeof p, "%s/online.ini", dir); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char *e = strchr(l, '='), *k = l; if (!e || *l == ';' || *l == '#') continue; *e++ = 0;
        while (isspace((unsigned char)*k)) k++;
        for (char *q = k + strlen(k); q > k && isspace((unsigned char)q[-1]);) *--q = 0;
        while (isspace((unsigned char)*e)) e++;
        for (char *q = e + strlen(e); q > e && isspace((unsigned char)q[-1]);) *--q = 0;
        if (!strcasecmp(k, "GIOCATORE")) strcpy(c->player, *e == '2' ? "2" : "1");
        else if (!strcasecmp(k, "IP_AMICO")) snprintf(c->ip, 16, "%s", e);
        else if (!strcasecmp(k, "PORTA")) snprintf(c->port, 6, "%s", e);
        else if (!strcasecmp(k, "PAROLA")) snprintf(c->word, 65, "%s", e);
    }
    fclose(f);
}
static int conf_write(const conf *c, const char *path, const char *extra) {
    char t[320]; snprintf(t, sizeof t, "%s.tmp", path); mode_t m = umask(077); FILE *f = fopen(t, "w"); umask(m); if (!f) return -1;
    fprintf(f, "; scritto dal menu CPS2 OPEN NET. GIOCATORE: uno dei due mette 1 e l altro 2. PAROLA: uguale per tutti e due\r\nGIOCATORE=%s\r\nIP_AMICO=%s\r\nPORTA=%s\r\nPAROLA=%s\r\n%s", c->player, c->ip, c->port, c->word, extra);
    int bad = fflush(f) || fsync(fileno(f)); bad |= fclose(f); return bad || rename(t, path) ? -1 : 0;
}
static const char *conf_bad(const conf *c) {
    struct in_addr a; if (!c->ip[0]) return "Manca l'indirizzo IP dell'amico";
    if (inet_pton(AF_INET, c->ip, &a) != 1) return "L'indirizzo IP non e' valido";
    int p = atoi(c->port); if (p < 1024 || p > 65535 || strspn(c->port, "0123456789") != strlen(c->port)) return "Porta: un numero da 1024 a 65535";
    if (strlen(c->word) < 8) return "Parola: servono almeno 8 caratteri";
    return 0;
}

/* wired interface: name, whether the cable is in, its address */
static int wired(char *name, int *link, char *ip) {
    DIR *d = opendir("/sys/class/net"); struct dirent *e; int found = 0; *link = 0; ip[0] = 0; if (!d) return 0;
    while ((e = readdir(d))) if (!strncmp(e->d_name, "eth", 3)) {
        char p[300], v = '0'; snprintf(p, sizeof p, "/sys/class/net/%.15s/carrier", e->d_name); int f = open(p, O_RDONLY); if (f >= 0) { if (read(f, &v, 1) != 1) v = '0'; close(f); }
        if (!found || (v == '1' && !*link)) { snprintf(name, IFNAMSIZ, "%.15s", e->d_name); *link = v == '1'; found = 1; }
    }
    closedir(d);
    if (found) { int s = socket(AF_INET, SOCK_DGRAM, 0); struct ifreq r = {0}; snprintf(r.ifr_name, IFNAMSIZ, "%s", name); if (!ioctl(s, SIOCGIFADDR, &r)) inet_ntop(AF_INET, &((struct sockaddr_in *)&r.ifr_addr)->sin_addr, ip, 16); close(s); }
    return found;
}
/* an extra address for the match only, gone at the next start of the MiSTer: the same steps work with a router and with one cable and no router. 198.18.0.0/15 is never used in homes (RFC 2544) */
static int extra_there(const char *name) { int s = socket(AF_INET, SOCK_DGRAM, 0); struct ifreq r = {0}; snprintf(r.ifr_name, IFNAMSIZ, "%.10s:cps", name); r.ifr_addr.sa_family = AF_INET; int e = ioctl(s, SIOCGIFADDR, &r); close(s); return !e; }
static int extra_address(const char *name, const char *ip) {
    int s = socket(AF_INET, SOCK_DGRAM, 0), bad = 0; struct ifreq r = {0}; struct sockaddr_in *a = (void *)&r.ifr_addr;
    snprintf(r.ifr_name, IFNAMSIZ, "%s", name); if (!ioctl(s, SIOCGIFFLAGS, &r) && !(r.ifr_flags & IFF_UP)) { r.ifr_flags |= IFF_UP; ioctl(s, SIOCSIFFLAGS, &r); }
    memset(&r, 0, sizeof r); snprintf(r.ifr_name, IFNAMSIZ, "%.10s:cps", name); a->sin_family = AF_INET; inet_pton(AF_INET, ip, &a->sin_addr); bad = ioctl(s, SIOCSIFADDR, &r);
    a->sin_family = AF_INET; inet_pton(AF_INET, "255.255.0.0", &a->sin_addr); if (!bad) bad = ioctl(s, SIOCSIFNETMASK, &r);
    close(s); return bad;
}

/* every DE10-Nano starts with the same hardware address, 02:03:04:05:06:07. Two of them on one switch: a packet for that address goes to the port that spoke last,
   so most of a row of packets is lost with no error anywhere (first matches between two real MiSTers: each piece of the starting state sent 7.4 times) */
static const uint8_t FACTORY[6] = {2, 3, 4, 5, 6, 7};
static int mac_get(const char *name, uint8_t m[6]) { int s = socket(AF_INET, SOCK_DGRAM, 0); struct ifreq r = {0}; snprintf(r.ifr_name, IFNAMSIZ, "%s", name); int e = ioctl(s, SIOCGIFHWADDR, &r); close(s); if (!e) memcpy(m, r.ifr_hwaddr.sa_data, 6); return e; }
static int mac_set(const char *name, const uint8_t m[6]) {      /* until the next start of the MiSTer */
    int s = socket(AF_INET, SOCK_DGRAM, 0), e; struct ifreq r = {0}; snprintf(r.ifr_name, IFNAMSIZ, "%s", name); if (ioctl(s, SIOCGIFFLAGS, &r)) { close(s); return -1; }
    short up = r.ifr_flags | IFF_UP; r.ifr_flags &= ~IFF_UP; ioctl(s, SIOCSIFFLAGS, &r);
    r.ifr_hwaddr.sa_family = ARPHRD_ETHER; memcpy(r.ifr_hwaddr.sa_data, m, 6); e = ioctl(s, SIOCSIFHWADDR, &r);
    r.ifr_flags = up; ioctl(s, SIOCSIFFLAGS, &r); close(s); return e;
}
static void mac_own(uint8_t m[6], int fresh) {                  /* chosen once and kept, so that the router gives the same IP every time */
    char p[300]; snprintf(p, sizeof p, "%s/mac.txt", dir); unsigned v[6]; FILE *f = fresh ? 0 : fopen(p, "r"); int ok = f && fscanf(f, "%2x:%2x:%2x:%2x:%2x:%2x", v, v + 1, v + 2, v + 3, v + 4, v + 5) == 6 && (v[0] & 3) == 2; if (f) fclose(f);
    if (ok) { for (int i = 0; i < 6; i++) m[i] = v[i]; if (memcmp(m, FACTORY, 6)) return; }
    do if (getrandom(m, 6, 0) != 6) m[5] ^= ms(); while (0);
    m[0] = 2; m[1] = 0xC5; f = fopen(p, "w"); if (f) { fprintf(f, "%02x:%02x:%02x:%02x:%02x:%02x\n", m[0], m[1], m[2], m[3], m[4], m[5]); fclose(f); }
}

typedef struct { char magic[8]; uint8_t id[8], target[8], nonce[16], files[8], mac[6], paired, direct, heard, game[4], pad[3]; } hello;
typedef struct { hello h; int64_t seen; } mister;
static int files_id(uint8_t out[8], uint8_t gid[4]) {      /* both must have the same program and the same core */
    static uint8_t b[1 << 16]; uint8_t h[32]; sha256_t s; sha256_init(&s); char p[300]; snprintf(p, sizeof p, "%s/cps2opennet", dir); const char *q[2] = {p, core};
    for (int i = 0; i < 2; i++) { FILE *f = fopen(q[i], "r"); if (!f) return -1; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) sha256_add(&s, b, n); fclose(f); }
    sha256_end(&s, h); memcpy(out, h, 8); sha256(games[game].id, strlen(games[game].id), h); memcpy(gid, h, 4); return 0;
}
static int lan(void) {
    page("Partita in LAN"); at(2, DIM, "%s", games[game].name); at(12, DIM, "Esc o tasto 2: indietro");
    hello me = {0}; static mister m[8]; memset(m, 0, sizeof m); memcpy(me.magic, "CPS2LAN3", 8); uint8_t none[8] = {0};
    if (getrandom(me.id, 8, 0) != 8 || getrandom(me.nonce, 16, 0) != 16 || files_id(me.files, me.game)) { snprintf(err, sizeof err, "Mancano dei file: ricopia il pacchetto"); return 0; }
    char ip[24], name[IFNAMSIZ] = "", home[16]; int link, s = -1, other_files = 0, heard = 0; int64_t other_game = 0, settle = 0, talk = 0, hold = 0; snprintf(ip, sizeof ip, "198.18.%d.%d", me.id[0], me.id[1] % 254 + 1);
    at(3, TXT, "Apri questa stessa voce"); at(4, TXT, "anche sull'altro MiSTer."); int64_t next = 0, paired_at = 0, done_at = 0; int spin = 0; mister *p = 0; fflush(stdout);
    for (;;) {
        int k = key(50); if (k == K_ESC && !paired_at) { if (s >= 0) close(s); return 0; }
        int64_t t = ms();
        if (t >= next) {
            next = t + 200; char n2[IFNAMSIZ] = ""; int ok = wired(n2, &link, home);
            if (!ok) at(6, ERR, "Nessuna porta di rete via cavo");
            else if (!link && t < settle) at(6, OKC, "Preparo la rete %c", "|/-\\"[spin++ & 3]);
            else if (!link && s < 0) { at(6, ERR, "Il cavo di rete non e' collegato"); extra_address(n2, ip); }
            if (ok && s < 0 && link) {
                strcpy(name, n2); mac_get(name, me.mac);
                if (extra_address(name, ip)) at(6, ERR, "Indirizzo di rete rifiutato");
                else {
                    int one = 1; s = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0); setsockopt(s, SOL_SOCKET, SO_BROADCAST, &one, sizeof one); setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); setsockopt(s, SOL_SOCKET, SO_BINDTODEVICE, name, strlen(name) + 1);
                    struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(7001); if (bind(s, (void *)&a, sizeof a)) { close(s); s = -1; at(6, ERR, "Porta 7001 gia' occupata"); }
                }
            }
            if (s >= 0) {
                if (!extra_there(name)) extra_address(name, ip);      /* the DHCP client may clean up after the cable or the hardware address changed */
                struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(7001); a.sin_addr.s_addr = INADDR_BROADCAST; me.direct = 0; if (sendto(s, &me, sizeof me, 0, (void *)&a, sizeof a) < 0) {}
                if (p) {                               /* and two in a row to the address of the match: it must get both */
                    char q[24]; snprintf(q, sizeof q, "198.18.%d.%d", p->h.id[0], p->h.id[1] % 254 + 1); inet_pton(AF_INET, q, &a.sin_addr);
                    for (me.direct = 1; me.direct < 3; me.direct++) if (sendto(s, &me, sizeof me, 0, (void *)&a, sizeof a) < 0) {}
                }
                if (!paired_at) { if (!link && t < settle) at(6, OKC, "Preparo la rete %c", "|/-\\"[spin++ & 3]); else if (!link) at(6, ERR, "Il cavo di rete non e' collegato"); else if (talk) at(6, OKC, "Trovato, provo la linea %c", "|/-\\"[spin++ & 3]); else at(6, OKC, "Cerco l'altro MiSTer %c", "|/-\\"[spin++ & 3]); if (other_files) { at(8, ERR, "Trovato, ma ha file diversi:"); at(9, ERR, "copia lo stesso pacchetto su entrambi"); } else if (other_game) { int on = t - other_game < 2000; at(8, on ? ERR : TXT, "%s", on ? "L'altro MiSTer ha scelto" : ""); at(9, on ? ERR : TXT, "%s", on ? "un altro gioco" : ""); if (!on) other_game = 0; } }
            }
        }
        hello h; ssize_t n;
        while (s >= 0 && (n = recv(s, &h, sizeof h, 0)) >= 0) {
            if (n >= 8 && !memcmp(h.magic, "CPS2LAN", 7) && h.magic[7] != me.magic[7]) { other_files = 1; continue; }
            if (n != sizeof h || memcmp(h.magic, me.magic, 8) || !memcmp(h.id, me.id, 8) || !memcmp(h.id, none, 8)) continue;
            if (memcmp(h.files, me.files, 8)) { other_files = 1; continue; }
            if (memcmp(h.game, me.game, 4)) { other_game = t; continue; }
            mister *q = 0; for (int i = 0; i < 8; i++) if (m[i].seen && !memcmp(m[i].h.id, h.id, 8)) q = &m[i];
            for (int i = 0; i < 8 && !q; i++) if (!m[i].seen || t - m[i].seen > 3000) if (&m[i] != p) q = &m[i];
            if (q) { if (h.direct == 2 && !memcmp(h.target, me.id, 8) && q == p) heard++; q->h = h; q->seen = t; }
        }
        if (!paired_at) {              /* first who already chose me, then the lowest id: with more than two MiSTers two of them pair and the others keep looking */
            mister *was = p && p->seen && t - p->seen < 3000 ? p : 0; p = 0; for (int pass = 0; pass < 2 && !p; pass++) for (int i = 0; i < 8; i++) if (m[i].seen && t - m[i].seen < 3000 && !memcmp(m[i].h.target, pass ? none : me.id, 8) && (!p || memcmp(m[i].h.id, p->h.id, 8) < 0)) p = &m[i];
            if (was && !memcmp(was->h.target, me.id, 8)) p = was;         /* agreed: stay */
            else if (was && p != was && t < hold) p = was;                 /* three in a circle would turn for ever in step: each waits a different time */
            if (p != was) { uint8_t z = 0; if (getrandom(&z, 1, 0) != 1) z = me.id[2]; hold = t + 250 + z * 4; }
            if (!p || memcmp(me.target, p->h.id, 8)) { if (talk) { at(8, TXT, ""); at(9, TXT, ""); } heard = 0; talk = 0; me.heard = 0; if (p) next = 0; }
            memcpy(me.target, p ? p->h.id : none, 8);
            if (heard >= 3) me.heard = 1;
            int mine = p && !memcmp(p->h.target, me.id, 8);
            if (mine && !talk) talk = t;
            if (mine && !memcmp(p->h.mac, me.mac, 6)) {        /* the higher id takes an address of its own */
                if (memcmp(me.id, p->h.id, 8) > 0) { uint8_t w[6]; mac_own(w, 0); if (!memcmp(w, me.mac, 6)) { mac_own(w, 1); }      /* a copied card has the same file */

                    if (!mac_set(name, w)) settle = t + 10000; mac_get(name, me.mac); next = 0; }
                heard = 0; me.heard = 0; talk = t; p->seen = 0; p = 0; continue;
            }
            if (mine && t - talk > 6000) { at(8, ERR, "Si vedono, ma la rete perde i dati."); at(9, ERR, "Prova con un cavo diretto fra i due."); }
            if (mine && me.heard && p->h.heard) { paired_at = t; me.paired = 1; next = 0; at(6, OKC, "Trovato!"); at(8, TXT, ""); at(9, TXT, ""); at(12, DIM, ""); }
        } else if (memcmp(p->h.target, me.id, 8) || (!p->h.paired && t - p->seen > 3000)) { paired_at = 0; me.paired = 0; p = 0; at(6, TXT, ""); at(12, DIM, "Esc o tasto 2: indietro"); }
        else if (p->h.paired && !done_at) done_at = t + 2000;     /* go on answering, so that the other one gets here too */
        if (paired_at && done_at && t >= done_at) break;
        fflush(stdout);
    }
    close(s);
    conf c = {0}; const hello *a = &me, *b = &p->h; int first = memcmp(me.id, p->h.id, 8) < 0; if (!first) { a = &p->h; b = &me; }
    uint8_t h[32]; sha256_t x; sha256_init(&x); sha256_add(&x, (const uint8_t *)"cps2 lan", 8); sha256_add(&x, a->id, 8); sha256_add(&x, a->nonce, 16); sha256_add(&x, b->id, 8); sha256_add(&x, b->nonce, 16); sha256_end(&x, h);
    for (int i = 0; i < 32; i++) sprintf(c.word + 2 * i, "%02x", h[i]);
    strcpy(c.player, first ? "1" : "2"); strcpy(c.port, "7000"); snprintf(c.ip, sizeof c.ip, "198.18.%d.%d", p->h.id[0], p->h.id[1] % 254 + 1);
    if (conf_write(&c, lan_file, "")) { snprintf(err, sizeof err, "Non riesco a scrivere le impostazioni"); return 0; }
    at(6, OKC, "Trovato! Sei il giocatore %s", c.player); at(8, TXT, "Il gioco parte su tutti e due."); fflush(stdout); return 10;
}

/* edits a value: typed on the keyboard, or with the pad (up and down change the character, left and right move) */
static void edit(int row, const char *label, char *v, int max, const char *set) {
    char s[80]; strcpy(s, v); int c = strlen(s); if (c >= max) c = max - 1;
    at(10, TXT, "Su e giu': cambia  Destra: avanti"); at(11, TXT, "Tab o tasto 4: cancella"); at(12, TXT, "Invio: conferma    Esc: annulla");
    for (;;) {
        int n = strlen(s), w = 24, from = c >= w ? c - w + 1 : 0; char left[40]; snprintf(left, sizeof left, "%-13s", label);
        at(row, SEL, "%s%-.*s", left, w, s + from); printf("\033[%d;%dH\033[1;37;41m%c" BG, Y0 + row, X0 + 13 + c - from, c < n ? s[c] : '_'); fflush(stdout);
        int k = key(1000); if (k == K_NONE) continue;
        if (k == K_ENTER) { strcpy(v, s); return; }
        if (k == K_ESC) return;
        if (k == K_LEFT) { if (c) c--; }
        else if (k == K_RIGHT) { if (c < n && c < max - 1) c++; }
        else if (k == K_UP || k == K_DOWN) {
            int L = strlen(set); const char *q = c < n ? strchr(set, s[c]) : 0; int i = q && *q ? q - set : k == K_UP ? L - 1 : 0; i = (i + (k == K_UP ? 1 : L - 1)) % L;
            if (c == n) s[n + 1] = 0;
            s[c] = set[i];
        }
        else if (k == K_BACK) { if (c > 0 && (c < n || n < max || c == n)) { memmove(s + c - 1, s + c, n - c + 1); c--; } }
        else if (k == K_DEL) { if (c < n) memmove(s + c, s + c + 1, n - c); else if (c) s[--c] = 0; }
        else if (k < 256 && !strchr(set, k) && strchr(set, toupper(k))) { k = toupper(k); goto put; }
        else if (k < 256 && n < max && (max > 20 || strchr(set, k))) put: { if (n >= max) continue; memmove(s + c + 1, s + c, n - c + 1); s[c] = k; if (c < max - 1) c++; }
    }
}
static int online(void) {
    conf c; conf_read(&c); int sel = 0; char msg[60] = "", path[300]; snprintf(path, sizeof path, "%s/online.ini", dir);
    static const char *L[] = {"Giocatore", "IP amico", "Porta UDP", "Parola"};
    for (;;) {
        char n[IFNAMSIZ], home[16]; int link; wired(n, &link, home); page("Partita online"); const char *v[] = {c.player, c.ip, c.port, c.word};
        for (int i = 0; i < 4; i++) at(3 + i, sel == i ? SEL : TXT, i ? "%-13s%.24s" : "%-13s< %s >", L[i], v[i]);
        at(8, sel == 4 ? SEL : TXT, "Salva e gioca"); at(9, sel == 5 ? SEL : TXT, "Salva e torna indietro");
        if (msg[0]) at(11, ERR, "%s", msg); else at(11, DIM, sel == 0 ? "Uno mette 1, l'altro mette 2" : sel == 1 ? "L'indirizzo pubblico del tuo amico" : sel == 2 ? "Apri questa porta UDP sul router" : sel == 3 ? "Uguale per tutti e due, almeno 8" : "");
        at(12, DIM, "Tuo IP in casa: %s", home[0] ? home : "nessuno"); fflush(stdout);
        int k = key(60000); if (k == K_NONE) continue;
        msg[0] = 0;
        if (k == K_ESC) return 0;
        if (k == K_UP) sel = (sel + 5) % 6;
        else if (k == K_DOWN) sel = (sel + 1) % 6;
        else if (sel == 0 && (k == K_LEFT || k == K_RIGHT || k == K_ENTER)) c.player[0] = c.player[0] == '1' ? '2' : '1';
        else if (sel == 0 && (k == '1' || k == '2')) c.player[0] = k;
        else if (k == K_ENTER && sel == 1) edit(4, L[1], c.ip, 15, "0123456789.");
        else if (k == K_ENTER && sel == 2) edit(5, L[2], c.port, 5, "0123456789");
        else if (k == K_ENTER && sel == 3) edit(6, L[3], c.word, 64, "abcdefghijklmnopqrstuvwxyz0123456789");
        else if (k == K_ENTER) {
            for (char *w = c.word; *w == ' ';) memmove(w, w + 1, strlen(w));
            for (int i = strlen(c.word); i && c.word[i - 1] == ' ';) c.word[--i] = 0;
            const char *b = sel == 4 ? conf_bad(&c) : 0;
            if (b) snprintf(msg, sizeof msg, "%s", b); else if (conf_write(&c, path, "")) snprintf(msg, sizeof msg, "Non riesco a salvare online.ini"); else return sel == 4 ? 11 : 0;
        }
    }
}
/* ---- rooms ---- the code never leaves the two MiSTers: the server sees only a number derived from it, slow to guess, and cannot make the key of the match */
#define CODE_SET "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"          /* 32 signs, without the ones that look alike: 8 of them are 40 bits */
enum { OP_CREATE = 1, OP_JOIN, OP_LEAVE }; enum { ST_COOKIE, ST_WAITING, ST_PAIRED, ST_NOROOM, ST_FULL, ST_FILES, ST_BUSY, ST_TAKEN, ST_VERSION };
typedef struct { char magic[8]; uint8_t version, op, rtt[2], clock[4], room[16], files[8], client[8], cookie[16], zero[32]; } room_ask;
typedef struct { char magic[8]; uint8_t version, state, rtt[2], clock[4], cookie[16], token[16], player, flags, zero[14]; } room_answer;
_Static_assert(sizeof(room_ask) == 96 && sizeof(room_answer) == 64, "packets of the rooms");
static void code_keys(const char *code, uint8_t room[16], uint8_t key[32]) {
    uint8_t k[32], h[32]; sha256_t s; sha256_init(&s); sha256_add(&s, "cps2net room 1 ", 15); sha256_add(&s, code, 8); sha256_end(&s, k);
    for (int i = 0; i < 20000; i++) { memcpy(h, k, 32); hmac_sha256(h, 32, code, 8, k); }
    hmac_sha256(k, 32, "room", 4, h); memcpy(room, h, 16); hmac_sha256(k, 32, "key", 3, key);
}
static void server_read(char *v) {
    char p[300], l[200]; v[0] = 0; snprintf(p, sizeof p, "%s/server.ini", dir); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) if (!strncasecmp(l, "SERVER=", 7)) { l[7 + strcspn(l + 7, " \r\n;")] = 0; snprintf(v, 22, "%.21s", l + 7); }
    fclose(f);
}
static int server_write(const char *v) { char p[300]; snprintf(p, sizeof p, "%s/server.ini", dir); FILE *f = fopen(p, "w"); if (!f) return -1; fprintf(f, "; server delle stanze: indirizzo IP e porta, uguale per tutti e due\r\nSERVER=%s\r\n", v); int bad = fflush(f) || fsync(fileno(f)); return fclose(f) || bad ? -1 : 0; }
static int server_parse(const char *v, struct sockaddr_in *a) {
    char b[24]; snprintf(b, sizeof b, "%s", v); char *c = strchr(b, ':'); int port = 7100; memset(a, 0, sizeof *a); a->sin_family = AF_INET;
    if (c) { *c++ = 0; if (!*c || strspn(c, "0123456789") != strlen(c)) return -1; port = atoi(c); }
    if (port < 1 || port > 65535 || inet_pton(AF_INET, b, &a->sin_addr) != 1) return -1;
    a->sin_port = htons(port); return 0;
}
static int room(const char *server, const char *typed, char *msg, size_t mlen) {       /* typed: 0 creates a room */
    struct sockaddr_in to; server_parse(server, &to); page(typed ? "Entra in una stanza" : "Crea una stanza"); at(2, DIM, "%s", games[game].name); at(6, OKC, "Un momento"); fflush(stdout);
    room_ask q = {0}; memcpy(q.magic, "CPS2ROOM", 8); q.version = 1; q.op = typed ? OP_JOIN : OP_CREATE; char code[9] = ""; uint8_t secret[32], rnd[8];
    uint8_t gid[4]; if (files_id(q.files, gid)) { snprintf(msg, mlen, "Mancano dei file: ricopia il pacchetto"); return 0; }
    for (int i = 0; i < 4; i++) q.files[i] ^= gid[i];            /* the server compares one number: same files and same game */
    if (getrandom(q.client, 8, 0) != 8) return 0;
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0); struct sockaddr_in me = {0}; me.sin_family = AF_INET; me.sin_port = htons(7000);      /* the port of the match: the router at home keeps the same way open */
    if (bind(s, (void *)&me, sizeof me)) { me.sin_port = 0; if (bind(s, (void *)&me, sizeof me)) {} }
    if (connect(s, (void *)&to, sizeof to)) { close(s); snprintf(msg, mlen, "Nessuna rete"); return 0; }
    int fresh = 1, spin = 0, res = 0, state = -1, other_files = 0; int64_t next = 0, heard = ms(), paired = 0; uint32_t best = 0, between = 0; room_answer a = {0};
    at(12, DIM, "Esc o tasto 2: indietro");
    for (;;) {
        if (fresh) {
            if (typed) memcpy(code, typed, 9); else { if (getrandom(rnd, 8, 0) != 8) break; for (int i = 0; i < 8; i++) code[i] = CODE_SET[rnd[i] & 31]; }
            code_keys(code, q.room, secret); fresh = 0;
        }
        int64_t t = ms();
        if (t >= next) {
            next = t + 250; uint32_t c = t; memcpy(q.clock, &c, 4); q.rtt[0] = best; q.rtt[1] = best >> 8; if (send(s, &q, sizeof q, 0) < 0) {}
            char w = "|/-\\"[spin++ & 3];
            if (t - heard > 3000) at(6, ERR, "Il server non risponde");
            else if (state == ST_WAITING) { at(3, TXT, "Di' questo codice al tuo amico:"); at(4, SEL, "            %.4s-%.4s", code, code + 4); at(6, OKC, "Aspetto il tuo amico %c", w); }
            else if (state == ST_NOROOM) at(6, TXT, "Cerco la stanza %.4s-%.4s %c", code, code + 4, w);
            else if (state <= ST_COOKIE) at(6, OKC, "Mi collego al server %c", w);
            if (best) at(10, DIM, "Ping con il server: %u ms", best);
            if (other_files) { at(8, ERR, "Il tuo amico ha scelto un altro"); at(9, ERR, "gioco, o ha file diversi"); }
            fflush(stdout);
        }
        ssize_t n = recv(s, &a, sizeof a, 0);
        if (n == sizeof a && !memcmp(a.magic, q.magic, 8)) {
            heard = t; uint32_t c; memcpy(&c, a.clock, 4); c = (uint32_t)t - c; if (c < 5000 && (!best || c < best)) best = c ? c : 1;
            memcpy(q.cookie, a.cookie, 16); if (a.state == ST_COOKIE && state != ST_COOKIE) next = 0;
            state = a.state; other_files = a.flags & 1;
            if (state == ST_TAKEN) { fresh = 1; next = 0; continue; }
            if (state == ST_VERSION) { snprintf(msg, mlen, "Versione diversa dal server"); break; }
            if (state == ST_FULL) { snprintf(msg, mlen, "La stanza e' gia' piena"); break; }
            if (state == ST_FILES) { snprintf(msg, mlen, "L'altro ha un altro gioco o file"); break; }
            if (state == ST_BUSY) { snprintf(msg, mlen, "Server pieno, riprova fra poco"); break; }
            if (state == ST_PAIRED) { between = a.rtt[0] | a.rtt[1] << 8; if (!paired) { paired = t; at(3, TXT, ""); at(4, TXT, ""); at(8, TXT, ""); at(9, TXT, ""); at(10, TXT, ""); at(12, TXT, ""); next = 0; } if (between || t - paired > 1500) { res = 10; break; } }
            continue;
        }
        struct pollfd w2[2] = {{0, POLLIN, 0}, {s, POLLIN, 0}}; if (poll(w2, 2, 50) > 0 && (w2[0].revents & (POLLIN | POLLHUP)) && key(0) == K_ESC && !paired) { q.op = OP_LEAVE; if (send(s, &q, sizeof q, 0) < 0) {} break; }
    }
    close(s); if (res != 10) return 0;
    conf c = {0}; for (int i = 0; i < 32; i++) sprintf(c.word + 2 * i, "%02x", secret[i]);
    char extra[120], tok[33]; for (int i = 0; i < 16; i++) sprintf(tok + 2 * i, "%02x", a.token[i]);
    char ip[16]; inet_ntop(AF_INET, &to.sin_addr, ip, 16); snprintf(extra, sizeof extra, "RELAY=%s\r\nPORTA_RELAY=%d\r\nGETTONE=%s\r\n", ip, ntohs(to.sin_port), tok);
    strcpy(c.player, a.player == 1 ? "1" : "2"); strcpy(c.port, "7000"); if (conf_write(&c, lan_file, extra)) { snprintf(msg, mlen, "Non riesco a scrivere le impostazioni"); return 0; }
    at(6, OKC, "Collegati! Sei il giocatore %s", c.player); if (between) at(8, between > 120 ? ERR : TXT, "Ping fra voi: circa %u ms", between);
    if (between > 120) at(9, ERR, "Alto: il gioco puo' rallentare"); at(10, TXT, "Il gioco parte su tutti e due."); fflush(stdout); sleep(2); return 10;
}
static int rooms(void) {
    char server[24], code[12] = "", msg[60] = ""; server_read(server); int sel = server[0] ? 0 : 2;
    for (;;) {
        struct sockaddr_in a; page("Stanza online"); static const char *L[] = {"Crea una stanza", "Entra con un codice", "Server", "Torna indietro"};
        for (int i = 0; i < 4; i++) if (i == 2) at(6, sel == 2 ? SEL : TXT, "%-13s%.24s", L[2], server); else at(i < 2 ? 3 + i : 8, sel == i ? SEL : TXT, "%s", L[i]);
        if (msg[0]) at(11, ERR, "%s", msg); else at(11, DIM, sel == 0 ? "Poi dai il codice al tuo amico" : sel == 1 ? "Scrivi il codice del tuo amico" : sel == 2 ? "IP:porta, uguale per tutti e due" : "");
        at(12, DIM, "Il tuo IP non si vede all'amico"); fflush(stdout);
        int k = key(60000); if (k == K_NONE) continue;
        msg[0] = 0; if (k == K_ESC) return 0;
        if (k == K_UP) sel = (sel + 3) % 4; else if (k == K_DOWN) sel = (sel + 1) % 4;
        else if (k == K_ENTER && sel == 3) return 0;
        else if (k == K_ENTER && sel == 2) { edit(6, L[2], server, 21, "0123456789.:"); if (server[0] && server_parse(server, &a)) snprintf(msg, sizeof msg, "Scrivi per esempio 1.2.3.4:7100"); else if (server_write(server)) snprintf(msg, sizeof msg, "Non riesco a salvare server.ini"); }
        else if (k == K_ENTER) {
            if (!server[0] || server_parse(server, &a)) { snprintf(msg, sizeof msg, "Prima scrivi l'indirizzo del server"); sel = 2; continue; }
            if (sel == 1) { code[0] = 0; edit(4, "Codice", code, 8, CODE_SET); if (!code[0]) continue; if (strlen(code) != 8) { snprintf(msg, sizeof msg, "Il codice ha 8 caratteri"); continue; } }
            if (room(server, sel == 1 ? code : 0, msg, sizeof msg)) return 10;
        }
    }
}
/* cps2menu pronto: 0 if the core of CPS2 Open Net has written its mailbox (core_mbox.c) in the DDR3, so the game has been loaded */
static int ready(void) {
    const char *dev = getenv("CPSNET_DDR_DEV"), *base = getenv("CPSNET_DDR_BASE"); int f = open(dev ? dev : "/dev/mem", O_RDONLY | O_SYNC); if (f < 0) { perror("ddr3"); return 2; }
    volatile uint32_t *h = mmap(0, 4096, PROT_READ, MAP_SHARED, f, base ? (off_t)strtoull(base, 0, 0) : 0x3E000000); if (h == MAP_FAILED) { perror("mmap"); return 2; }
    for (int i = 0; i < 200; i++) { if (h[0] == 0x4E535043 && h[1] == 1) return 0; usleep(10000); }
    return 1;
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "pronto")) return ready();
    if (argc != 4) { fprintf(stderr, "usage: cps2menu <folder> <core file> <LAN settings file>\n"); return 2; }
    snprintf(dir, sizeof dir, "%s", argv[1]); snprintf(core, sizeof core, "%s", argv[2]); snprintf(lan_file, sizeof lan_file, "%s", argv[3]);
    if (tcgetattr(0, &old)) { fprintf(stderr, "serve un terminale\n"); return 2; }
    struct termios t = old; cfmakeraw(&t); t.c_oflag |= OPOST; tcsetattr(0, TCSANOW, &t); raw = 1; signal(SIGTERM, on_sig); signal(SIGHUP, on_sig); signal(SIGINT, on_sig);
    if (sysconf(_SC_NPROCESSORS_CONF) == 2) { cpu_set_t cs; CPU_ZERO(&cs); CPU_SET(0, &cs); sched_setaffinity(0, sizeof cs, &cs); }     /* CPU 1 is busy with Main_MiSTer */
    static const char *I[] = {"", "Gioca in LAN", "Stanza online", "Online con IP", "Prova da solo", "Esci"}, *H[] = {"", "Trova da solo l'altro MiSTer", "Con un codice, IP nascosto", "Diretto, senza server", "Controlla video e audio", ""}; int sel = 1, r = 0;
    games_read(); if (!ngames) { tty_off(); fprintf(stderr, "manca giochi.txt: ricopia il pacchetto\n"); return 2; }
    for (;;) {
        page(""); at(2, sel == 0 ? SEL : TXT, " Gioco < %s >", games[game].name); for (int i = 1; i < 6; i++) at(3 + i, sel == i ? SEL : TXT, " %s", I[i]);
        if (sel) at(10, DIM, "%s", H[sel]); else at(10, DIM, "ROM: %s e qsound.zip", games[game].rom);
        if (err[0]) at(11, ERR, "%s", err); else if (!games[game].tried) at(11, TIT, "In prova: mai giocato in rete");
        at(12, DIM, sel ? "Frecce o pad, Invio o tasto 1" : "Sinistra e destra: cambia gioco"); fflush(stdout);
        int k = key(60000); if (k == K_NONE) continue;
        err[0] = 0; if (k == K_UP) sel = (sel + 5) % 6; else if (k == K_DOWN) sel = (sel + 1) % 6; else if (k == K_ESC) break;
        else if (sel == 0 && (k == K_LEFT || k == K_RIGHT || k == K_ENTER)) { game = (game + (k == K_LEFT ? ngames - 1 : 1)) % ngames; if (game_write()) snprintf(err, sizeof err, "Non riesco a salvare la scelta"); }
        else if (k == K_ENTER) { r = sel == 1 ? lan() : sel == 2 ? rooms() : sel == 3 ? online() : sel == 4 ? 12 : 0; if (r || sel == 5) break; }
    }
    if (r == 10) sleep(1);
    tty_off(); return r;
}
