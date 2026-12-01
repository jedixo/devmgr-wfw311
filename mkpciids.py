"""mkpciids.py pci.ids PCIIDS.DAT: the PCI vendor and device names (pci-ids.ucw.cz, 3-clause
BSD or GPL) in a form DEVMGR.CPL reads with two seeks:
  'PCID', count (word), then per vendor, sorted: ID (word), file offset (dword)
  at the offset: device count (word), vendor name \\0, then per device: ID (word), name \\0"""
import sys, struct
def clean(s, n):
    s = s.encode('latin1', 'replace').decode('latin1').replace('?', '')
    return s[:n].strip().encode('latin1') + b'\0'
v = {}
cur = None
for l in open(sys.argv[1], encoding='utf-8', errors='replace'):
    l = l.rstrip('\n')
    if not l or l[0] == '#':
        continue
    if l.startswith('C '):
        break                                       # the device classes follow
    if l[0] != '\t':
        cur = v.setdefault(int(l[:4], 16), [l[6:], {}])
    elif l[1] != '\t':
        cur[1][int(l[1:5], 16)] = l[7:]
blocks, off = [], 6 + 6 * len(v)
idx = b''
for k in sorted(v):
    name, devs = v[k]
    b = struct.pack('<H', len(devs)) + clean(name, 46)
    for d in sorted(devs):
        b += struct.pack('<H', d) + clean(devs[d], 60)
    idx += struct.pack('<HI', k, off)
    off += len(b)
    blocks.append(b)
open(sys.argv[2], 'wb').write(b'PCID' + struct.pack('<H', len(v)) + idx + b''.join(blocks))
print('%d vendors, %d devices, %d bytes' % (len(v), sum(len(x[1]) for x in v.values()), off))
