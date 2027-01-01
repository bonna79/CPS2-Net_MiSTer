// SPDX-License-Identifier: GPL-3.0-or-later

package main

import (
	"bytes"
	"encoding/binary"
	"math/rand"
	"net/netip"
	"testing"
	"time"
)

var t0 = time.Unix(1000, 0)

type cl struct {
	h      *hub
	a      netip.AddrPort
	id     byte
	cookie []byte
}

func client(h *hub, a string, n byte) *cl {
	return &cl{h, netip.MustParseAddrPort(a), n, make([]byte, 16)}
}
func (c *cl) raw(op byte, room, files byte, now time.Time) []byte {
	b := make([]byte, reqLen)
	copy(b, magic)
	b[8], b[9] = protocol, op
	binary.LittleEndian.PutUint16(b[10:], 20)
	b[16], b[32], b[40] = room, files, c.id
	copy(b[48:], c.cookie)
	p, to := c.h.packet(b, make([]byte, replyLen), c.a, now)
	if p != nil && (to != c.a || len(p) != replyLen) {
		panic("answer to somebody else, or wrong size")
	}
	return p
}
func (c *cl) ask(op byte, room, files byte, now time.Time) []byte {
	p := c.raw(op, room, files, now)
	if p != nil && p[9] == stCookie {
		c.cookie = bytes.Clone(p[16:32])
		p = c.raw(op, room, files, now)
	}
	return p
}
func want(t *testing.T, p []byte, st byte) []byte {
	t.Helper()
	if p == nil || p[9] != st {
		t.Fatalf("answer %v, state %d expected", p, st)
	}
	return bytes.Clone(p)
}
func pair(t *testing.T, h *hub) (a, b *cl, ta, tb []byte) {
	a, b = client(h, "1.1.1.1:7000", 1), client(h, "2.2.2.2:7000", 2)
	want(t, a.ask(opCreate, 9, 1, t0), stWaiting)
	pb := want(t, b.ask(opJoin, 9, 1, t0), stPaired)
	pa := want(t, a.ask(opCreate, 9, 1, t0), stPaired)
	if pa[48] != 1 || pb[48] != 2 || binary.LittleEndian.Uint16(pa[10:]) != 40 {
		t.Fatal("players or ping wrong", pa, pb)
	}
	return a, b, pa[32:48], pb[32:48]
}
func (c *cl) play(token []byte, n int, now time.Time) ([]byte, netip.AddrPort) {
	return c.h.packet(append(bytes.Clone(token), bytes.Repeat([]byte{7}, n)...), make([]byte, replyLen), c.a, now)
}

func TestPairAndRelay(t *testing.T) {
	h := newHub(10, t0)
	a, b, ta, tb := pair(t, h)
	if bytes.Equal(ta, tb) {
		t.Fatal("same token")
	}
	p, to := a.play(ta, 100, t0)
	if to != b.a || !bytes.Equal(p[:16], tb) || len(p) != 116 {
		t.Fatal("not relayed to b", to)
	}
	a.a = netip.MustParseAddrPort("1.1.1.1:41234") // the router chose another port
	a.play(ta, 1, t0)
	if p, to = b.play(tb, 5, t0); to != a.a || !bytes.Equal(p[:16], ta) {
		t.Fatal("new port not followed", to)
	}
}
func TestStrangers(t *testing.T) {
	h := newHub(10, t0)
	_, b, ta, _ := pair(t, h)
	c := client(h, "3.3.3.3:7000", 3)
	if p, _ := c.play(ta, 10, t0); p != nil {
		t.Fatal("token accepted from another address")
	}
	if p, _ := c.play(make([]byte, 16), 10, t0); p != nil {
		t.Fatal("unknown token answered")
	}
	if p, to := b.play(ta, 10, t0); p != nil {
		t.Fatal("token of the other player accepted", to)
	}
	want(t, c.ask(opJoin, 9, 1, t0), stFull)
	want(t, c.ask(opCreate, 9, 1, t0), stTaken)
	want(t, c.ask(opJoin, 8, 1, t0), stNoRoom)
	c.id = 1 // the number of player 1, from elsewhere: no token
	want(t, c.ask(opCreate, 9, 1, t0), stTaken)
}
func TestCookie(t *testing.T) {
	h := newHub(10, t0)
	c := client(h, "1.1.1.1:7000", 1)
	want(t, c.raw(opCreate, 1, 1, t0), stCookie)
	want(t, c.ask(opCreate, 1, 1, t0), stWaiting)
	o := client(h, "4.4.4.4:7000", 4)
	o.cookie = c.cookie
	want(t, o.raw(opCreate, 2, 1, t0), stCookie)
	want(t, c.raw(opCreate, 1, 1, t0.Add(31*time.Second)), stWaiting)
	want(t, c.raw(opCreate, 1, 1, t0.Add(100*time.Second)), stCookie)
	if len(h.rooms) != 1 {
		t.Fatal("room made without a proved address")
	}
}
func TestOtherFiles(t *testing.T) {
	h := newHub(10, t0)
	a, b := client(h, "1.1.1.1:7000", 1), client(h, "2.2.2.2:7000", 2)
	want(t, a.ask(opCreate, 9, 1, t0), stWaiting)
	want(t, b.ask(opJoin, 9, 2, t0), stFiles)
	if p := want(t, a.ask(opCreate, 9, 1, t0), stWaiting); p[49] != flagOtherFiles {
		t.Fatal("player 1 not told")
	}
}
func TestSameHome(t *testing.T) { // or a container whose network hides the addresses
	h := newHub(10, t0)
	a, b := client(h, "1.1.1.1:7000", 1), client(h, "1.1.1.1:7002", 2)
	want(t, a.ask(opCreate, 9, 1, t0), stWaiting)
	tb := want(t, b.ask(opJoin, 9, 1, t0), stPaired)[32:48]
	ta := want(t, a.ask(opCreate, 9, 1, t0), stPaired)[32:48]
	if _, to := a.play(ta, 9, t0); to != b.a {
		t.Fatal(to)
	}
	if _, to := b.play(tb, 9, t0); to != a.a {
		t.Fatal(to)
	}
}
func TestLimits(t *testing.T) {
	h := newHub(6, t0)
	a := client(h, "1.1.1.1:7000", 1)
	for i := byte(0); i < roomsPerIP; i++ {
		want(t, a.ask(opCreate, i, 1, t0), stWaiting)
	}
	want(t, a.ask(opCreate, 99, 1, t0), stBusy)
	c := client(h, "5.5.5.5:7000", 5)
	want(t, c.ask(opCreate, 50, 1, t0), stWaiting)
	want(t, c.ask(opCreate, 51, 1, t0), stWaiting)
	want(t, c.ask(opCreate, 52, 1, t0), stBusy)
	g, answers := client(h, "6.6.6.6:7000", 6), 0
	for i := 0; i < 3000; i++ { // a minute of guessing
		if g.ask(opJoin, 200, 1, t0.Add(time.Duration(i)*20*time.Millisecond)) != nil {
			answers++
		}
	}
	if answers > 165 {
		t.Fatal("codes can be guessed too fast", answers)
	}
}
func TestFlood(t *testing.T) {
	h := newHub(6, t0)
	a, _, ta, _ := pair(t, h)
	n := 0
	for i := 0; i < 60000; i++ { // one minute, 1000 large packets per second
		if p, _ := a.play(ta, 1400, t0.Add(time.Duration(i)*time.Millisecond)); p != nil {
			n += len(p)
		}
	}
	if n > burstBytes+61*rateBytes {
		t.Fatal(n)
	}
}
func TestEnd(t *testing.T) {
	h := newHub(6, t0)
	a, b, ta, tb := pair(t, h)
	h.sweep(t0.Add(11 * time.Minute)) // still loading and waiting
	a.play(ta, 1, t0.Add(11*time.Minute))
	h.sweep(t0.Add(20 * time.Minute))
	b.play(tb, 1, t0.Add(20*time.Minute))
	h.sweep(t0.Add(20*time.Minute + 50*time.Second))
	if len(h.rooms) != 1 {
		t.Fatal("removed too early")
	}
	h.sweep(t0.Add(22 * time.Minute))
	if len(h.rooms)+len(h.tokens) != 0 {
		t.Fatal("match not removed")
	}
	h.sweep(t0.Add(26 * time.Minute))
	if len(h.sources) != 0 {
		t.Fatal("addresses kept")
	}
	want(t, a.ask(opCreate, 3, 1, t0), stWaiting)
	want(t, a.ask(opLeave, 3, 1, t0), stNoRoom)
	if len(h.rooms) != 0 {
		t.Fatal("room not closed")
	}
}
func FuzzPacket(f *testing.F) {
	f.Add([]byte(magic), uint8(1))
	h := newHub(4, t0)
	out := make([]byte, replyLen)
	f.Fuzz(func(t *testing.T, b []byte, n uint8) {
		r := rand.New(rand.NewSource(int64(n)))
		b = append(b, make([]byte, r.Intn(100))...)
		in := len(b)
		if p, _ := h.packet(b, out, netip.AddrPortFrom(netip.AddrFrom4([4]byte{1, 1, 1, n}), 7000), t0); len(p) > in {
			t.Fatal("answer larger than the request")
		}
	})
}
