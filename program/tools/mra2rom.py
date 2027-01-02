#!/usr/bin/env python3
"""Builds the ROM image that the MiSTer would build from an MRA file, and checks every ROM: mra2rom.py file.mra <directory of the zips> [out.rom]"""
import sys, os, re, zipfile, zlib, xml.etree.ElementTree as X
mra, zips = sys.argv[1:3]; rom = [r for r in X.parse(mra).getroot().iter('rom') if r.get('index') == '0'][0]; files = {}; bad = 0
for z in rom.get('zip').split('|'):
    p = os.path.join(zips, z)
    if not os.path.exists(p): print('missing zip', z); bad += 1; continue
    for i in zipfile.ZipFile(p).infolist(): files[i.CRC] = (p, i.filename)
def part(p):
    global bad
    if not p.get('name'): return bytes.fromhex(re.sub(r'\s', '', p.text or '')) * int(p.get('repeat', '1'), 0)
    c = int(p.get('crc'), 16)
    if c not in files: print('missing ROM', p.get('name'), p.get('crc')); bad += 1; return b''
    b = zipfile.ZipFile(files[c][0]).read(files[c][1]); assert zlib.crc32(b) == c
    o = int(p.get('offset', '0'), 0); return b[o:o + int(p.get('length'), 0)] if p.get('length') else b[o:]
out = bytearray()
for e in rom:
    if e.tag == 'part': out += part(e)
    elif e.tag == 'interleave':
        w = int(e.get('output')) // 8; ps = [(part(p), p.get('map')) for p in e]
        if bad: continue
        used = [max(map(int, m)) for _, m in ps]; n = len(ps[0][0]) // used[0]; b = bytearray(n * w); assert all(len(d) == n * u for (d, _), u in zip(ps, used)), 'parts of different sizes'
        for (d, m), u in zip(ps, used):
            for k, ch in enumerate(reversed(m)):                 # the last digit is the first byte of the word, and the digit is the byte of the part
                if ch != '0': b[k::w] = d[int(ch) - 1::u]
        out += b
    elif isinstance(e.tag, str): sys.exit('unknown element ' + e.tag)
if bad: sys.exit(f'{bad} problems')
if len(sys.argv) > 3:
    open(sys.argv[3], 'wb').write(out)
    for r in X.parse(mra).getroot().iter('rom'):                # the first contents of the EEPROM, for the simulator
        if r.get('index') == '2': open(os.path.splitext(sys.argv[3])[0] + '.RAM', 'wb').write(b''.join(part(p) for p in r))
print(f'{len(out)} bytes, CRC32 {zlib.crc32(out):08x}, every ROM has the right CRC')
