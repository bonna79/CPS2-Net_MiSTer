// SPDX-License-Identifier: GPL-3.0-or-later

// cps2opennet-server: rooms with a code and relay for CPS2 Open Net. One UDP port, nothing stored on disk.
// A player never receives the address of the other one. The server never receives the code of the room or the key of the match, only a number derived from the code.
package main

import (
	"flag"
	"log"
	"net"
	"net/netip"
	"os"
	"os/signal"
	"syscall"
	"time"
)

var version = "1"

func main() {
	listen := flag.String("listen", "0.0.0.0:7100", "UDP address")
	rooms := flag.Int("rooms", 200, "largest number of rooms and matches at the same time")
	show := flag.Bool("version", false, "print the version and leave")
	flag.Parse()
	if *show {
		println(version)
		return
	}
	a, err := net.ResolveUDPAddr("udp4", *listen)
	if err != nil {
		log.Fatal(err)
	}
	c, err := net.ListenUDP("udp4", a)
	if err != nil {
		log.Fatal(err)
	}
	c.SetReadBuffer(4 << 20)
	c.SetWriteBuffer(4 << 20)
	h := newHub(*rooms, time.Now())
	log.SetFlags(log.LstdFlags | log.LUTC)
	log.Printf("cps2opennet-server %s ready on UDP %s, at most %d rooms. Player addresses are never written here", version, c.LocalAddr(), *rooms)
	stop := make(chan os.Signal, 1)
	signal.Notify(stop, os.Interrupt, syscall.SIGTERM)
	go func() { <-stop; c.Close() }()
	go func() {
		last := ""
		for now := range time.Tick(5 * time.Second) {
			if s := h.sweep(now); s != last {
				log.Print(s)
				last = s
			}
		}
	}()
	buf, out := make([]byte, 2048), make([]byte, replyLen)
	for {
		n, from, err := c.ReadFromUDPAddrPort(buf)
		if err != nil {
			if opErr, ok := err.(*net.OpError); ok && opErr.Err.Error() == "use of closed network connection" {
				return
			}
			continue
		}
		from = netip.AddrPortFrom(from.Addr().Unmap(), from.Port())
		if p, to := h.packet(buf[:n], out, from, time.Now()); p != nil {
			c.WriteToUDPAddrPort(p, to)
		}
	}
}
