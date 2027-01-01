// SPDX-License-Identifier: GPL-3.0-or-later

package main

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"net/netip"
	"sync"
	"time"
)

/*
Requests are 96 bytes, answers 64, so the server cannot be used to multiply traffic.

request  0 "CPS2ROOM"  8 version  9 operation  10 round trip to the server in ms (u16 LE)  12 clock of the client, echoed (4)  16 room (16)  32 files (8)  40 client (8)  48 cookie (16)  64 zeros
answer   0 "CPS2ROOM"  8 version  9 state      10 round trip between the players (u16 LE)   12 clock (4)                     16 cookie (16)  32 token (16)  48 player  49 flags  50 zeros

Anything else is a packet of a match: 16 bytes of token, then the packet. It goes to the other player with that player's own token in front.
*/
const (
	magic    = "CPS2ROOM"
	protocol = 1
	reqLen   = 96
	replyLen = 64
	tokenLen = 16
	maxGame  = 1472

	opCreate, opJoin, opLeave = 1, 2, 3

	stCookie, stWaiting, stPaired, stNoRoom, stFull, stFiles, stBusy, stTaken, stVersion = 0, 1, 2, 3, 4, 5, 6, 7, 8

	flagOtherFiles = 1 // somebody with other files tried to enter

	roomIdle   = 6 * time.Second  // a creator who no longer asks
	startLimit = 12 * time.Minute // from the pairing to the first packets of both: loading, then up to 10 minutes of waiting
	matchIdle  = time.Minute
	matchLife  = 6 * time.Hour
	roomsPerIP = 4

	// The state at the start is about 0.5 MB, sent again in part if packets get lost. Afterwards a match needs about 10 kB/s for the two players.
	burstBytes, rateBytes = 8 << 20, 64 << 10
	burstPkts, ratePkts   = 12000, 500
)

type id [16]byte
type bucket struct {
	v  float64
	at time.Time
}

func (b *bucket) take(n, rate, burst float64, now time.Time) bool {
	if b.at.IsZero() {
		b.v = burst
	} else if d := now.Sub(b.at).Seconds(); d > 0 {
		b.v = min(burst, b.v+d*rate)
	}
	b.at = now
	if b.v < n {
		return false
	}
	b.v -= n
	return true
}

type player struct {
	addr   netip.AddrPort
	client [8]byte
	token  id
	rtt    uint16
	played bool
}
type room struct {
	id          id
	files       [8]byte
	p           [2]player
	paired      bool
	flags       byte
	seen, start time.Time
	pkts, bytes bucket
}
type seat struct {
	r *room
	i int
}
type source struct{ ask, guess bucket }

type hub struct {
	mu      sync.Mutex
	max     int
	secret  [32]byte
	epoch0  time.Time
	rooms   map[id]*room
	tokens  map[id]seat
	sources map[netip.Addr]*source
	matches int
	relayed uint64
	dropped uint64
}

func newHub(max int, now time.Time) *hub {
	h := &hub{max: max, epoch0: now, rooms: map[id]*room{}, tokens: map[id]seat{}, sources: map[netip.Addr]*source{}}
	random(h.secret[:])
	return h
}
func random(b []byte) {
	if _, err := rand.Read(b); err != nil {
		panic(err)
	}
}

func (h *hub) cookie(a netip.AddrPort, now time.Time, back int64) (c id) {
	m := hmac.New(sha256.New, h.secret[:])
	ip := a.Addr().As4()
	m.Write(ip[:])
	var b [10]byte
	binary.LittleEndian.PutUint16(b[:], a.Port())
	binary.LittleEndian.PutUint64(b[2:], uint64(int64(now.Sub(h.epoch0)/(30*time.Second))-back))
	m.Write(b[:])
	copy(c[:], m.Sum(nil))
	return
}

// packet handles one datagram and returns what to send and where, or nil. The answer can be in b or in out.
func (h *hub) packet(b, out []byte, from netip.AddrPort, now time.Time) ([]byte, netip.AddrPort) {
	if !from.Addr().Is4() {
		return nil, from
	}
	h.mu.Lock()
	defer h.mu.Unlock()
	if len(b) >= 8 && string(b[:8]) == magic {
		if len(b) != reqLen {
			return nil, from
		}
		return h.ask(b, out, from, now), from
	}
	return h.relay(b, from, now)
}

func (h *hub) relay(b []byte, from netip.AddrPort, now time.Time) ([]byte, netip.AddrPort) {
	if len(b) <= tokenLen || len(b) > maxGame {
		return nil, from
	}
	s, ok := h.tokens[id(b[:tokenLen])]
	if !ok {
		return nil, from
	}
	me, other := &s.r.p[s.i], &s.r.p[1-s.i]
	// The address was proved with a cookie. Only the port may change (the router at home may choose another one), so nobody can turn a match towards a stranger.
	if me.addr.Addr() != from.Addr() || !s.r.pkts.take(1, ratePkts, burstPkts, now) || !s.r.bytes.take(float64(len(b)), rateBytes, burstBytes, now) {
		h.dropped++
		return nil, from
	}
	me.addr, me.played, s.r.seen = from, true, now
	copy(b, other.token[:])
	h.relayed++
	return b, other.addr
}

func (h *hub) ask(b, out []byte, from netip.AddrPort, now time.Time) []byte {
	clear(out)
	copy(out, magic)
	out[8] = protocol
	copy(out[12:16], b[12:16])
	c := h.cookie(from, now, 0)
	copy(out[16:], c[:])
	answer := func(st byte) []byte { out[9] = st; return out }
	if b[8] != protocol {
		return answer(stVersion)
	}
	old := h.cookie(from, now, 1)
	if !hmac.Equal(b[48:64], c[:]) && !hmac.Equal(b[48:64], old[:]) {
		return answer(stCookie)
	}
	src := h.sources[from.Addr()]
	if src == nil {
		src = &source{}
		h.sources[from.Addr()] = src
	}
	if !src.ask.take(1, 30, 60, now) {
		return nil
	}
	rid, files, client, rtt := id(b[16:32]), [8]byte(b[32:40]), [8]byte(b[40:48]), binary.LittleEndian.Uint16(b[10:])
	r := h.rooms[rid]
	if r != nil { // one of the two again
		for i := range r.p {
			if (i == 0 || r.paired) && r.p[i].client == client && r.p[i].addr.Addr() == from.Addr() {
				return h.again(r, i, b[9], rtt, from, now, answer, out)
			}
		}
	}
	switch b[9] {
	case opCreate:
		if r != nil {
			return answer(stTaken)
		}
		mine := 0
		for _, x := range h.rooms {
			if x.p[0].addr.Addr() == from.Addr() {
				mine++
			}
		}
		if len(h.rooms) >= h.max || mine >= roomsPerIP {
			return answer(stBusy)
		}
		r = &room{id: rid, files: files, seen: now}
		r.p[0] = player{addr: from, client: client, rtt: rtt}
		h.rooms[rid] = r
		out[48] = 1
		return answer(stWaiting)
	case opJoin:
		if !src.guess.take(1, 2, 40, now) { // about the speed of a player who waits for the room to appear
			return nil
		}
		if r == nil || (!r.paired && now.Sub(r.seen) > roomIdle) {
			return answer(stNoRoom)
		}
		if r.paired {
			return answer(stFull)
		}
		if r.files != files {
			r.flags |= flagOtherFiles
			return answer(stFiles)
		}
		r.p[1] = player{addr: from, client: client, rtt: rtt}
		for i := range r.p {
			t := &r.p[i].token
			for random(t[:]); string(t[:8]) == magic || h.tokens[*t].r != nil; random(t[:]) {
			}
			h.tokens[*t] = seat{r, i}
		}
		r.paired, r.flags, r.start, r.seen = true, 0, now, now
		h.matches++
		return h.again(r, 1, opJoin, rtt, from, now, answer, out)
	case opLeave:
		return answer(stNoRoom)
	}
	return nil
}

func (h *hub) again(r *room, i int, op byte, rtt uint16, from netip.AddrPort, now time.Time, answer func(byte) []byte, out []byte) []byte {
	if op == opLeave {
		if !r.paired {
			delete(h.rooms, r.id)
		}
		return answer(stNoRoom)
	}
	if !r.p[i].played {
		r.p[i].addr = from
	}
	if rtt > 0 {
		r.p[i].rtt = rtt
	}
	out[48], out[49] = byte(i+1), r.flags
	if !r.paired {
		r.seen = now
		return answer(stWaiting)
	}
	if r.p[0].rtt > 0 && r.p[1].rtt > 0 {
		binary.LittleEndian.PutUint16(out[10:], uint16(min(int(r.p[0].rtt)+int(r.p[1].rtt), 65535)))
	}
	copy(out[32:], r.p[i].token[:])
	return answer(stPaired)
}

// sweep removes what is over and returns one line about the state, without addresses.
func (h *hub) sweep(now time.Time) string {
	h.mu.Lock()
	defer h.mu.Unlock()
	waiting, playing := 0, 0
	for k, r := range h.rooms {
		idle := now.Sub(r.seen)
		limit := roomIdle
		if r.paired {
			limit = startLimit
			if r.p[0].played && r.p[1].played {
				limit = matchIdle
			}
		}
		if idle > limit || (r.paired && now.Sub(r.start) > matchLife) {
			delete(h.rooms, k)
			for i := range r.p {
				if h.tokens[r.p[i].token].r == r {
					delete(h.tokens, r.p[i].token)
				}
			}
		} else if r.paired {
			playing++
		} else {
			waiting++
		}
	}
	for a, s := range h.sources {
		if now.Sub(s.ask.at) > 2*time.Minute {
			delete(h.sources, a)
		}
	}
	return fmt.Sprintf("rooms waiting %d, matches %d, matches since the start %d", waiting, playing, h.matches)
}
