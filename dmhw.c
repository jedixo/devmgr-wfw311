/* dmhw.c - DEVMGR.CPL: what hardware there is, which driver runs it and with which
   resources. Sources: DEVMGR.386 (loaded VxDs, claimed IRQs, DMA channels and ports, PCI
   configuration space, CPU), USB.386 and WINDISK.386 (their API), FAT32.386 (drive status),
   WINAUDIO.386, SYSTEM.INI, PROTOCOL.INI, NETWORK.INF, and the BIOS data area. */
#include "dm.h"
#include <string.h>
#include <stdarg.h>
#include "windrv.h"

NODE FAR *nodes;
int nnodes;
struct dminfo FAR *info;
struct dmvxd FAR *vxds;
int nvxds;

const char *classnames[NCLASS] = {
    "Computer", "CD-ROM", "Disk drives", "Display adapters", "Floppy disk drives", "Floppy disk controllers",
    "Hard disk controllers", "Keyboard", "Mouse", "Network adapters", "Other devices", "Ports (COM & LPT)",
    "Sound, video and game controllers", "System devices", "Universal Serial Bus controllers", "Human Interface Devices" };

/* ---- texts ---- */
static LPSTR pool;
static WORD poolused;
#define POOLSZ 60000U
LPSTR T(WORD off) { return pool + off; }

static WORD put(LPCSTR s)
{
    WORD o = poolused, n = (WORD)lstrlen(s) + 1;
    if (!*s || poolused + n > POOLSZ) return 0;
    lstrcpy(pool + o, s);
    poolused += n;
    return o;
}

/* a text being put together (lines end with \n) */
static char work[2400];
static void wclear(void) { work[0] = 0; }
static void FAR CDECL wadd(LPCSTR fmt, ...)
{
    static char t[400];
    wvsprintf(t, fmt, (LPSTR)(&fmt + 1));
    if (lstrlen(work) + lstrlen(t) < sizeof work) lstrcat(work, t);
}

/* ---- VxD calls ---- */
static DWORD dm_entry;

static DWORD pm_entry(WORD id)
{
    WORD s = 0, o = 0;
    _asm {
        push di
        push es
        mov ax, 1684h
        mov bx, id
        xor di, di
        mov es, di
        int 2Fh
        mov s, es
        mov o, di
        pop es
        pop di
    }
    return ((DWORD)s << 16) | o;
}

static WORD dm_call(WORD fn, void FAR *p, WORD n)
{
    WORD r = 0;
    DWORD e = dm_entry;
    if (!e) return 0;
    _asm {
        push di
        push es
        mov ax, fn
        mov cx, n
        les di, p
        call dword ptr e
        jnc ok
        xor ax, ax
    ok: mov r, ax
        pop es
        pop di
    }
    return r;
}

static DWORD pci(DWORD a)
{
    DWORD e = dm_entry, r = 0;
    _asm {
        push ebx
        push edx
        mov ebx, a
        mov ax, 3
        call dword ptr e
        mov r, edx
        pop edx
        pop ebx
    }
    return r;
}

BOOL dm_cpu(struct dmcpu FAR *c) { return dm_call(4, c, sizeof(*c)) != 0; }

/* the WINDRV drivers' API (windrv.h): the request and its data in DOS memory */
static WORD dsel, dseg;
char dbgtext[400];
static void dbg(WORD vxd, WORD st, WORD a, WORD b)
{
    char t[48];
    wsprintf(t, "api %04X: step %d, %04X %04X; ", vxd, st, a, b);
    if (lstrlen(dbgtext) < 340) lstrcat(dbgtext, t);
}
static WORD dosbuf;                                  /* bytes of DOS memory there were */
static DWORD drv_call(WORD vxd, WORD fn)
{
    DWORD e = pm_entry(vxd);
    struct drvreq FAR *r = (struct drvreq FAR *)MAKELP(dsel, 0);
    WORD up = 0, sg = dseg;
    if (!e || !dsel) { dbg(vxd, (WORD)(e != 0), dsel, 0); return 0; }
    _asm {
        xor ax, ax
        xor bx, bx
        call dword ptr e
        mov up, bx
    }
    if (!up) { dbg(vxd, 2, dsel, up); return 0; }
    _fmemset(r, 0, sizeof(*r));
    r->fn = fn;
    r->size = dosbuf - 64;
    r->buf = ((DWORD)dseg << 16) | 64;
    _asm {
        mov ax, 3
        mov cx, sg
        xor dx, dx
        call dword ptr e
    }
    dbg(vxd, 3, r->status, (WORD)r->got);
    return r->status ? 0 : r->got;
}
#define DRVBUF ((void FAR *)MAKELP(dsel, 64))

/* FAT32.386's status (ports\fat32) */
#pragma pack(push, 1)
struct dstat { BYTE state, fat, unit, spcshift; DWORD start, total, freec, opens; };
struct fstat { WORD ver, size; BYTE ifsok, swapdrive, swapstate, debug; DWORD swapkb, c[6]; struct dstat d[26]; };
#pragma pack(pop)
static struct fstat fst;
static BOOL havefst;

static void get_fst(void)
{
    DWORD e = pm_entry(0x3F32);
    struct fstat FAR *p = &fst;
    WORD n = sizeof(fst), r = 0;
    havefst = FALSE;
    if (!e) return;
    _asm {
        push di
        push es
        mov ax, 1
        mov cx, n
        les di, p
        call dword ptr e
        jnc ok
        xor ax, ax
    ok: mov r, ax
        pop es
        pop di
    }
    havefst = r != 0;
}

/* ---- VxDs ---- */
static const struct { const char *name, *what; } vxdwhat[] = {
    { "VMM", "Virtual Machine Manager" }, { "VPICD", "interrupt controller" }, { "VDMAD", "DMA controller" },
    { "VTD", "system timer" }, { "VKD", "keyboard" }, { "VMD", "mouse" }, { "VCD", "COM ports" }, { "VPD", "printer ports" },
    { "VDD", "display" }, { "VFD", "floppy disk" }, { "BLOCKDEV", "block devices" }, { "INT13", "32-bit disk access" },
    { "PAGEFILE", "paging file" }, { "PAGESWAP", "paging" }, { "DOSMGR", "MS-DOS" }, { "IFSMGR", "installable file systems" },
    { "VCACHE", "disk cache" }, { "VSHARE", "file sharing" }, { "VCOMM", "communications" }, { "SERIAL", "COM ports" },
    { "LPT", "printer ports" }, { "FAT32", "FAT, CD and USB file system" }, { "FLOPPY", "floppy disk" },
    { "WINDISK", "32-bit disk access" }, { "WINUSB", "USB" }, { "WINAUDIO", "sound" }, { "VMCPD", "math coprocessor" },
    { "NDIS", "network adapters" }, { "NE2000", "network adapter" }, { "VREDIR", "network client" }, { "VSERVER", "file and printer sharing" },
    { "VDDVBE", "display" }, { "W32S", "Win32s" }, { "EBIOS", "extended BIOS data" }, { "COMBUFF", "COM buffers" }, { "DEVMGR", "Device Manager" } };

LPSTR vxd_name(int i, LPSTR buf)
{
    int k, n;
    if (i < 0 || i >= nvxds) return lstrcpy(buf, "(unknown)");
    _fmemcpy(buf, vxds[i].name, 8);
    buf[8] = 0;
    for (n = 8; n && buf[n - 1] == ' '; n--) buf[n - 1] = 0;
    for (k = 0; k < sizeof vxdwhat / sizeof vxdwhat[0]; k++)
        if (!lstrcmpi(buf, vxdwhat[k].name)) { lstrcat(buf, " ("); lstrcat(buf, vxdwhat[k].what); lstrcat(buf, ")"); break; }
    return buf;
}

int vxd_find(LPCSTR name)
{
    char b[10];
    int i, n;
    for (i = 0; i < nvxds; i++) {
        _fmemcpy(b, vxds[i].name, 8);
        for (n = 8, b[8] = 0; n && b[n - 1] == ' '; n--) b[n - 1] = 0;
        if (!lstrcmpi(b, name)) return i;
    }
    return -1;
}

static BOOL loaded(LPCSTR name) { return !info || vxd_find(name) >= 0; }

/* ---- nodes ---- */
static NODE FAR *add(int cls, LPCSTR name)
{
    NODE FAR *n;
    if (nnodes >= MAXNODE) return nodes + MAXNODE - 1;
    n = nodes + nnodes++;
    _fmemset(n, 0, sizeof(*n));
    n->cls = (BYTE)cls;
    n->parent = -1;
    n->name = put(name);
    return n;
}

static void addirq(NODE FAR *n, int irq) { if (n->nirq < 2) n->irq[n->nirq++] = (BYTE)irq; }

static void res_irq(int irq) { wadd("Interrupt request\t%02d\n", irq); }
static void res_io(WORD a, WORD b) { if (a == b) wadd("Input/Output port\t%04X\n", a); else wadd("Input/Output range\t%04X - %04X\n", a, b); }
static void res_dma(int d) { wadd("Direct memory access\t%02d\n", d); }

/* a driver file: its full name, size, date and version */
static void drvfile(LPCSTR f)
{
    static char p[160], s[160];
    OFSTRUCT of;
    HFILE h;
    LPCSTR q, base = f;
    if (!*f || *f == '*') { if (*f) wadd("%s  (built into WIN386.EXE)\n", f); return; }
    for (q = f; *q; q++) if (*q == '\\' || *q == ':') base = q + 1;
    GetSystemDirectory(p, 120);
    lstrcat(p, "\\");
    lstrcat(p, base);
    h = OpenFile(base != f ? f : (LPCSTR)p, &of, OF_READ | OF_SHARE_DENY_NONE);
    if (h == HFILE_ERROR) {
        GetWindowsDirectory(p, 120);
        lstrcat(p, "\\");
        lstrcat(p, base);
        h = OpenFile(p, &of, OF_READ | OF_SHARE_DENY_NONE);
    }
    if (h == HFILE_ERROR) { wadd("%s  (not found)\n", f); return; }
    wadd("%s  (%ld bytes)\n", (LPSTR)of.szPathName, _llseek(h, 0, 2));
    _lclose(h);
    {   /* the version resource, if VER.DLL finds one */
        HINSTANCE v = LoadLibrary("VER.DLL");
        if ((UINT)v >= 32) {
            DWORD (FAR PASCAL *gsize)(LPCSTR, DWORD FAR *) = (DWORD (FAR PASCAL *)(LPCSTR, DWORD FAR *))GetProcAddress(v, "GetFileVersionInfoSize");
            BOOL (FAR PASCAL *ginfo)(LPCSTR, DWORD, DWORD, void FAR *) = (BOOL (FAR PASCAL *)(LPCSTR, DWORD, DWORD, void FAR *))GetProcAddress(v, "GetFileVersionInfo");
            BOOL (FAR PASCAL *quer)(const void FAR *, LPCSTR, void FAR * FAR *, UINT FAR *) =
                (BOOL (FAR PASCAL *)(const void FAR *, LPCSTR, void FAR * FAR *, UINT FAR *))GetProcAddress(v, "VerQueryValue");
            DWORD hv = 0, n;
            if (gsize && ginfo && quer && (n = gsize(of.szPathName, &hv)) != 0 && n < 8192) {
                HGLOBAL g = GlobalAlloc(GHND, n);
                void FAR *d = GlobalLock(g);
                DWORD FAR *tr;
                LPSTR val;
                UINT len;
                if (d && ginfo(of.szPathName, hv, n, d)) {
                    WORD lang = 0x0409, cp = 0x04E4;
                    if (quer(d, "\\VarFileInfo\\Translation", (void FAR * FAR *)&tr, &len) && len >= 4) { lang = LOWORD(*tr); cp = HIWORD(*tr); }
                    wsprintf(s, "\\StringFileInfo\\%04X%04X\\FileVersion", lang, cp);
                    if (quer(d, s, (void FAR * FAR *)&val, &len) && len) wadd("      version %s\n", val);
                    wsprintf(s, "\\StringFileInfo\\%04X%04X\\CompanyName", lang, cp);
                    if (quer(d, s, (void FAR * FAR *)&val, &len) && len) wadd("      %s\n", val);
                }
                if (d) GlobalUnlock(g);
                GlobalFree(g);
            }
            FreeLibrary(v);
        }
    }
}

static void sysini(LPCSTR sec, LPCSTR key, LPSTR out, int n) { GetPrivateProfileString(sec, key, "", out, n, "SYSTEM.INI"); }

/* ---- PCI ---- */
static HFILE hids = HFILE_ERROR;

static void ids_open(void)
{
    static char p[160];
    OFSTRUCT of;
    int i;
    GetModuleFileName(hinst, p, 140);
    for (i = lstrlen(p); i && p[i - 1] != '\\'; i--) ;
    lstrcpy(p + i, "PCIIDS.DAT");
    hids = OpenFile(p, &of, OF_READ | OF_SHARE_DENY_NONE);
}

static char ib[1024];
static int ibn, ibp;
static int ids_c(void)
{
    if (ibp >= ibn) { ibn = (int)_lread(hids, ib, sizeof ib); ibp = 0; if (ibn <= 0) { ibn = 0; return -1; } }
    return (BYTE)ib[ibp++];
}
static void ids_s(LPSTR d, int n)
{
    int c, k = 0;
    while ((c = ids_c()) > 0) if (k < n - 1) d[k++] = (char)c;
    d[k] = 0;
}
static WORD ids_w(void) { WORD a = (WORD)ids_c(); return a | ((WORD)ids_c() << 8); }

/* vendor and device names; empty when unknown */
static void ids_find(WORD ven, WORD dev, LPSTR vn, LPSTR dn)
{
    WORD cnt, lo, hi, m, w;
    DWORD off = 0;
    *vn = *dn = 0;
    if (hids == HFILE_ERROR) return;
    _llseek(hids, 4, 0);
    _lread(hids, (LPSTR)&cnt, 2);
    for (lo = 0, hi = cnt; lo < hi; ) {
        m = (lo + hi) / 2;
        _llseek(hids, 6 + (LONG)m * 6, 0);
        _lread(hids, (LPSTR)&w, 2);
        if (w == ven) { _lread(hids, (LPSTR)&off, 4); break; }
        if (w < ven) lo = m + 1; else hi = m;
    }
    if (!off) return;
    _llseek(hids, off, 0);
    ibn = ibp = 0;
    cnt = ids_w();
    ids_s(vn, 48);
    while (cnt--) {
        w = ids_w();
        ids_s(dn, 64);
        if (w == dev) return;
    }
    *dn = 0;
}

static int pcicls(DWORD c)      /* class, subclass, interface */
{
    BYTE b = (BYTE)(c >> 16), s = (BYTE)(c >> 8);
    switch (b) {
    case 0x00: return s == 1 ? C_DISPLAY : C_OTHER;
    case 0x01: return C_HDC;
    case 0x02: return C_NET;
    case 0x03: return C_DISPLAY;
    case 0x04: return C_SOUND;
    case 0x05: case 0x06: case 0x08: return C_SYSTEM;
    case 0x07: return C_PORTS;
    case 0x0C: return s == 3 ? C_USB : C_SYSTEM;
    }
    return C_OTHER;
}

static const char *pciclsname(DWORD c)
{
    switch ((WORD)(c >> 8)) {
    case 0x0101: return "IDE controller";
    case 0x0106: return "SATA (AHCI) controller";
    case 0x0108: return "NVMe controller";
    case 0x0100: case 0x0107: return "SCSI controller";
    case 0x0200: return "Ethernet controller";
    case 0x0280: return "Wireless network controller";
    case 0x0300: return "VGA-compatible display adapter";
    case 0x0401: return "Sound controller";
    case 0x0403: return "HD Audio controller";
    case 0x0600: return "Host bridge";
    case 0x0601: return "ISA bridge";
    case 0x0604: return "PCI-to-PCI bridge";
    case 0x0680: return "System bridge";
    case 0x0C03: return "USB controller";
    case 0x0C05: return "SMBus controller";
    }
    return "PCI device";
}

static char dispdrv[80];
static int audiodevs;

static void pci_func(int bus, int dev, int fn, DWORD id, int depth);
static void pci_bus(int bus, int depth)
{
    int d, f;
    DWORD id, hdr;
    for (d = 0; d < 32; d++) {
        id = pci(0x80000000UL | ((DWORD)bus << 16) | ((DWORD)d << 11));
        if (LOWORD(id) == 0xFFFF || !LOWORD(id)) continue;
        hdr = pci(0x8000000CUL | ((DWORD)bus << 16) | ((DWORD)d << 11));
        pci_func(bus, d, 0, id, depth);
        if (hdr & 0x00800000UL)
            for (f = 1; f < 8; f++) {
                id = pci(0x80000000UL | ((DWORD)bus << 16) | ((DWORD)d << 11) | (f << 8));
                if (LOWORD(id) != 0xFFFF && LOWORD(id)) pci_func(bus, d, f, id, depth);
            }
    }
}

static void pci_func(int bus, int dev, int fn, DWORD id, int depth)
{
    static char vn[52], dn[68], nm[130];
    DWORD a = 0x80000000UL | ((DWORD)bus << 16) | ((DWORD)dev << 11) | ((DWORD)fn << 8), c, l, b, hdr;
    NODE FAR *n;
    int i, cls;
    BOOL bridge;
    c = pci(a | 8) >> 8;
    hdr = pci(a | 0x0C);
    bridge = ((hdr >> 16) & 0x7F) == 1;
    ids_find(LOWORD(id), HIWORD(id), vn, dn);
    cls = pcicls(c);
    if (dn[0]) lstrcpy(nm, dn);
    else wsprintf(nm, "%s (%04X:%04X)", (LPSTR)pciclsname(c), LOWORD(id), HIWORD(id));
    n = add(cls, nm);
    n->bus = 1;
    n->pci = a;
    n->share = 1;
    n->mfr = put(vn[0] ? vn : "(unknown)");
    wsprintf(nm, "PCI bus %d, device %d, function %d  (%04X:%04X, class %02X%02X)", bus, dev, fn, LOWORD(id), HIWORD(id),
             (int)(c >> 16) & 0xFF, (int)(c >> 8) & 0xFF);
    n->loc = put(nm);
    /* resources: the IRQ line and the base addresses the BIOS set */
    wclear();
    l = pci(a | 0x3C);
    if ((BYTE)(l >> 8) && (BYTE)l && (BYTE)l < 16) { res_irq((BYTE)l); addirq(n, (BYTE)l); }
    for (i = 0; i < (bridge ? 2 : 6); i++) {
        b = pci(a | (0x10 + i * 4));
        if (!b) continue;
        if (b & 1) wadd("Input/Output base\t%04X\n", (WORD)(b & 0xFFFC));
        else {
            wadd("Memory base\t%08lX\n", b & 0xFFFFFFF0UL);
            if ((b & 6) == 4) i++;
        }
    }
    n->res = put(work);
    /* its driver */
    wclear();
    switch (cls) {
    case C_USB:
        if (loaded("WINUSB")) { if (info) drvfile("USB.386"); }
        else n->prob = P_NODRIVER;
        break;
    case C_HDC:
        if (loaded("WINDISK")) drvfile("WINDISK\\WINDISK.386");
        else n->prob = P_REALMODE;
        break;
    case C_DISPLAY:
        drvfile(dispdrv);
        { char v[60]; sysini("386Enh", "display", v, sizeof v); drvfile(v); sysini("boot", "386grabber", v, sizeof v); drvfile(v); }
        break;
    case C_SOUND:
        if (audiodevs) { drvfile("WINAUDIO.386"); drvfile("WINSOUND.DRV"); }
        else n->prob = P_NODRIVER;
        break;
    case C_SYSTEM:
        break;
    default:
        n->prob = P_NODRIVER;
    }
    if (work[0]) n->drv = put(work);
    if (bridge && depth < 8) {
        int sec = (int)(pci(a | 0x18) >> 8) & 0xFF;
        if (sec > bus) pci_bus(sec, depth + 1);
    }
}

static int pci_node(DWORD loc)          /* bus << 8 | devfn */
{
    DWORD a = 0x80000000UL | ((loc & 0xFFFF) << 8);
    int i;
    for (i = 0; i < nnodes; i++) if (nodes[i].pci == a) return i;
    return -1;
}

/* ---- USB ---- */
static HGLOBAL husb;
static struct usbrec FAR *usb_nodes(int *n)
{
    DWORD e = pm_entry(VXD_USB);
    struct drvreq FAR *r;
    void FAR *p;
    WORD stat = 0xFFFF;
    *n = 0;
    if (!e || !(husb = GlobalAlloc(GHND, 32768UL))) return NULL;
    r = (struct drvreq FAR *)GlobalLock(husb);
    r->fn = REQ_USBTREE;
    r->size = 32768UL - 64;
    p = r;
    _asm {
        push es
        push edi
        xor edi, edi
        les di, p
        mov ax, 5
        call dword ptr e
        mov stat, ax
        pop edi
        pop es
    }
    if (!stat) *n = (int)(r->got / sizeof(struct usbrec));
    return (struct usbrec FAR *)((LPSTR)r + 64);
}

DWORD usb_sig(void)
{
    int n, i;
    struct usbrec FAR *u = usb_nodes(&n);
    DWORD s = n;
    for (i = 0; i < n; i++, u++) s = (s << 5 | s >> 27) ^ ((DWORD)u->id << 16 | (u->type << 8) | u->driver) ^ ((DWORD)u->vid << 8);
    if (husb) { GlobalUnlock(husb); GlobalFree(husb); husb = 0; }
    return s;
}

static void usb_tree(void)
{
    int n;
    struct usbrec FAR *u = usb_nodes(&n);
    static int map[64];
    static WORD ids[64];
    static const char *sp[] = { "low speed (1.5 Mb/s)", "full speed (12 Mb/s)", "high speed (480 Mb/s)", "super speed (5 Gb/s)", "super speed+" };
    int i, k, cnt = 0;
    static char nm[120];
    for (i = 0; i < n && cnt < 64; i++, u++) {
        NODE FAR *d;
        int cls = C_USB, par = -1;
        if (u->type == USB_HC) {
            k = pci_node(u->pci);
            ids[cnt] = u->id;
            map[cnt++] = k;
            continue;
        }
        if (u->type != USB_DEV) continue;
        for (k = 0; k < cnt; k++) if (ids[k] == u->parent) par = map[k];
        switch (u->driver) {
        case UD_KBD: cls = C_KEYBOARD; break;
        case UD_MOUSE: case UD_TABLET: cls = C_MOUSE; break;
        case UD_BOT: case UD_UAS: cls = C_DISK; break;
        case UD_HIDOTHER: cls = C_HID; break;
        case UD_AUDIO: case UD_MIDI: case UD_VIDEO: cls = C_SOUND; break;
        }
        if (u->product[0]) lstrcpy(nm, u->product);
        else wsprintf(nm, "USB device %04X:%04X", u->vid, u->pid);
        if (u->driver == UD_HUB && !u->product[0]) lstrcpy(nm, "USB hub");
        d = add(cls, nm);
        d->bus = 2;
        d->parent = par;
        d->mfr = put(u->manuf[0] ? u->manuf : "(unknown)");
        wsprintf(nm, "USB port %d, %s  (%04X:%04X)", u->port, (LPSTR)sp[u->speed < 5 ? u->speed : 4], u->vid, u->pid);
        d->loc = put(nm);
        wclear();
        wadd("USB address\t%d\nMaximum power\t%d mA\n", u->addr, u->mamp);
        if (u->serial[0]) wadd("Serial number\t%s\n", (LPSTR)u->serial);
        d->res = put(work);
        wclear();
        if (u->driver != UD_NONE) drvfile("USB.386");
        else if (u->cls != 9) d->prob = P_NODRIVER;
        if (work[0]) d->drv = put(work);
        ids[cnt] = u->id;
        map[cnt++] = nnodes - 1;
    }
    if (husb) { GlobalUnlock(husb); GlobalFree(husb); husb = 0; }
}

/* ---- disks ---- */
int drive_line(int i, LPSTR out)
{
    char root[4];
    UINT t = GetDriveType(i);
    const char *m;
    if (!t || t == 1) return 0;
    wsprintf(root, "%c:", 'A' + i);
    if (t == DRIVE_REMOTE && !(havefst && fst.d[i].state)) m = "network or MSCDEX (real mode)";
    else if (havefst && fst.d[i].state == 1)
        m = fst.d[i].fat == 0xCD || fst.d[i].fat == 0xDF ? "32-bit (FAT32.386, CD/DVD)" : fst.d[i].unit >= 0x60 && fst.d[i].unit < 0x70 ? "32-bit (FAT32.386, USB)" : "32-bit (FAT32.386)";
    else if (havefst && fst.d[i].state == 3) m = "32-bit (VFAT.386) or MS-DOS";
    else m = "MS-DOS (real mode)";
    wsprintf(out, "%s  %s", (LPSTR)root, (LPSTR)m);
    return 1;
}

static void disks(void)
{
    DWORD len = drv_call(VXD_DISK, REQ_DISKS);
    struct diskrec FAR *d = (struct diskrec FAR *)DRVBUF;
    static const char *kinds[] = { "", "SATA (AHCI)", "NVMe", "USB", "IDE", "SD card", "eMMC" };
    int n = (int)(len / sizeof(*d)), i;
    static char t[120];
    for (i = 0; i < n; i++, d++) {
        NODE FAR *x;
        if (!d->present) continue;
        for (lstrcpy(t, d->model); lstrlen(t) && t[lstrlen(t) - 1] == ' '; ) t[lstrlen(t) - 1] = 0;
        x = add(d->ssize == 2048 ? C_CDROM : C_DISK, t[0] ? t : "Disk drive");
        x->mfr = put("(standard drive)");
        wsprintf(t, "%s controller, WINDISK drive %d", (LPSTR)kinds[d->kind < 7 ? d->kind : 0], d->index);
        x->loc = put(t);
        wclear();
        if (d->ssize != 2048) wadd("Size\t%lu MB\n", (DWORD)((d->sectors_hi << 21) | (d->sectors_lo >> 11)));
        if (d->serial[0]) wadd("Serial number\t%s\n", (LPSTR)d->serial);
        wadd("Sectors read\t%lu\nSectors written\t%lu\nErrors\t%lu\n", d->reads, d->writes, d->errors);
        x->res = put(work);
        wclear();
        drvfile("WINDISK\\WINDISK.386");
        drvfile("FAT32.386");
        x->drv = put(work);
    }
    if (!n) {                           /* no 32-bit disk driver: the BIOS's drives */
        BYTE FAR *bda = (BYTE FAR *)MAKELP(LOWORD((DWORD)GetProcAddress(GetModuleHandle("KERNEL"), "__0040H")), 0);
        for (i = 0; i < bda[0x75] && i < 8; i++) {
            NODE FAR *x;
            wsprintf(t, "Hard disk %d (BIOS drive %02Xh)", i + 1, 0x80 + i);
            x = add(C_DISK, t);
            x->mfr = put("(standard drive)");
            x->prob = P_REALMODE;
        }
    }
}

static void floppies(void)
{
    int i, ty;
    static const char *ft[] = { "Floppy disk drive", "360 KB 5.25\" floppy disk drive", "1.2 MB 5.25\" floppy disk drive",
                                "720 KB 3.5\" floppy disk drive", "1.44 MB 3.5\" floppy disk drive", "2.88 MB 3.5\" floppy disk drive", "2.88 MB 3.5\" floppy disk drive" };
    NODE FAR *x;
    for (i = 0; i < 2; i++) {
        if (GetDriveType(i) != DRIVE_REMOVABLE || (havefst && fst.d[i].state && fst.d[i].unit >= 0x60)) continue;
        ty = 0;
        _asm {
            push es
            push di
            mov ah, 8
            mov dl, byte ptr i
            xor bx, bx
            int 13h
            jc no
            xor bh, bh
            mov ty, bx
        no: pop di
            pop es
        }
        x = add(C_FLOPPY, ft[ty >= 0 && ty < 7 ? ty : 0]);
        x->mfr = put("(standard floppy disk drives)");
        x->loc = put(i ? "Drive B:" : "Drive A:");
        wclear();
        if (loaded("FLOPPY") && info) { drvfile("FLOPPY.386"); drvfile("FAT32.386"); }
        else x->prob = P_REALMODE;
        if (work[0]) x->drv = put(work);
    }
    x = add(C_FDC, "Standard floppy disk controller");
    x->mfr = put("(standard system devices)");
    wclear();
    res_irq(6);
    res_dma(2);
    res_io(0x3F0, 0x3F5);
    res_io(0x3F7, 0x3F7);
    x->res = put(work);
    addirq(x, 6);
    wclear();
    if (info && loaded("FLOPPY")) drvfile("FLOPPY.386"); else drvfile("*vfd");
    x->drv = put(work);
}

/* ---- the PC's own devices ---- */
static void board(void)
{
    static const struct { int cls; const char *name; int irq; WORD a, b, a2, b2; int dma; const char *drv; } t[] = {
        { C_SYSTEM, "Programmable interrupt controller", 2, 0x20, 0x21, 0xA0, 0xA1, -1, "*vpicd" },
        { C_SYSTEM, "Direct memory access controller", -1, 0x00, 0x0F, 0xC0, 0xDF, 4, "*vdmad" },
        { C_SYSTEM, "System timer", 0, 0x40, 0x43, 0, 0, -1, "*vtd" },
        { C_SYSTEM, "System CMOS/real time clock", 8, 0x70, 0x71, 0, 0, -1, "" },
        { C_SYSTEM, "System speaker", -1, 0x61, 0x61, 0, 0, -1, "" },
        { C_SYSTEM, "Numeric data processor", 13, 0xF0, 0xFF, 0, 0, -1, "*vmcpd" } };
    static char s[128], d[80];
    WORD sel;
    WORD FAR *bda;
    NODE FAR *x;
    int i;
    for (i = 0; i < sizeof t / sizeof t[0]; i++) {
        x = add(t[i].cls, t[i].name);
        x->mfr = put("(standard system devices)");
        wclear();
        if (t[i].irq >= 0) { res_irq(t[i].irq); addirq(x, t[i].irq); }
        res_io(t[i].a, t[i].b);
        if (t[i].a2) res_io(t[i].a2, t[i].b2);
        if (t[i].dma >= 0) res_dma(t[i].dma);
        x->res = put(work);
        wclear();
        drvfile(t[i].drv);
        if (work[0]) x->drv = put(work);
    }
    /* keyboard, mouse, display from SYSTEM.INI */
    sysini("boot.description", "keyboard.typ", s, sizeof s);
    x = add(C_KEYBOARD, s[0] ? s : "Keyboard");
    x->mfr = put("(standard keyboards)");
    wclear();
    res_irq(1);
    res_io(0x60, 0x60);
    res_io(0x64, 0x64);
    x->res = put(work);
    addirq(x, 1);
    wclear();
    sysini("boot", "keyboard.drv", d, sizeof d);
    drvfile(d);
    sysini("keyboard", "keyboard.dll", d, sizeof d);
    drvfile(d);
    sysini("386Enh", "keyboard", d, sizeof d);
    drvfile(d);
    x->drv = put(work);
    sysini("boot.description", "mouse.drv", s, sizeof s);
    x = add(C_MOUSE, s[0] ? s : "Mouse");
    x->mfr = put("(standard mouse types)");
    wclear();
    if (info && (info->irqstat[12] & 0x80000000UL)) { res_irq(12); addirq(x, 12); }
    if (work[0]) x->res = put(work);
    wclear();
    sysini("boot", "mouse.drv", d, sizeof d);
    drvfile(d);
    sysini("386Enh", "mouse", d, sizeof d);
    drvfile(d);
    x->drv = put(work);
    /* COM and LPT ports: the BIOS data area */
    sel = LOWORD((DWORD)GetProcAddress(GetModuleHandle("KERNEL"), "__0040H"));
    bda = (WORD FAR *)MAKELP(sel, 0);
    for (i = 0; i < 4; i++) {
        int irq = i & 1 ? 3 : 4;
        char k[12];
        if (!bda[i]) continue;
        wsprintf(s, "Communications Port (COM%d)", i + 1);
        x = add(C_PORTS, s);
        x->mfr = put("(standard port types)");
        wsprintf(k, "COM%dIrq", i + 1);
        irq = GetPrivateProfileInt("386Enh", k, irq, "SYSTEM.INI");
        wclear();
        if (irq > 0 && irq < 16) { res_irq(irq); addirq(x, irq); }
        res_io(bda[i], bda[i] + 7);
        x->res = put(work);
        wclear();
        drvfile("SERIAL.386");
        sysini("boot", "comm.drv", d, sizeof d);
        drvfile(d);
        x->drv = put(work);
    }
    for (i = 4; i < 7; i++) {
        if (!bda[i]) continue;
        wsprintf(s, "Printer Port (LPT%d)", i - 3);
        x = add(C_PORTS, s);
        x->mfr = put("(standard port types)");
        wclear();
        res_io(bda[i], bda[i] + 7);
        x->res = put(work);
        wclear();
        drvfile("LPT.386");
        x->drv = put(work);
    }
    /* without PCI information the display is known from SYSTEM.INI only */
    if (!info) {
        sysini("boot.description", "display.drv", s, sizeof s);
        x = add(C_DISPLAY, s[0] ? s : "Display adapter");
        wclear();
        drvfile(dispdrv);
        x->drv = put(work);
    }
}

/* ---- sound ---- */
static void sound(void)
{
    static char t[120];
    DWORD len = drv_call(VXD_AUDIO, REQ_SOUND);
    struct soundrec FAR *a = (struct soundrec FAR *)DRVBUF;
    int n = (int)(len / sizeof(*a)), i;
    audiodevs = n;
    for (i = 0; i < n; i++, a++) {
        NODE FAR *x;
        if (a->gone) continue;
        lstrcpy(t, a->name);
        x = add(C_SOUND, t);
        wclear();
        drvfile("WINAUDIO.386");
        drvfile("WINSOUND.DRV");
        x->drv = put(work);
    }
    if (!n) {
        sysini("drivers", "wave", t, sizeof t);
        if (t[0] && lstrcmpi(t, "winsound.drv")) {
            NODE FAR *x;
            static char d[100];
            GetPrivateProfileString("drivers.desc", t, t, d, sizeof d, "CONTROL.INI");
            x = add(C_SOUND, d);
            wclear();
            drvfile(t);
            x->drv = put(work);
        }
    }
}

/* ---- network: PROTOCOL.INI's adapters ---- */
static void network(void)
{
    static char l[120], key[40], sec[40], d[160], v[40], f[80];
    NODE FAR *x;
    int i, k, irq;
    char FAR *p;
    GetPrivateProfileString("network.setup", "netcard", "", l, sizeof l, "PROTOCOL.INI");
    if (!l[0]) return;
    for (i = 0; l[i] && l[i] != ',' && i < 38; i++) key[i] = l[i];
    key[i] = 0;
    for (k = 0, p = l + i; *p && k < 2; p++) if (*p == ',') k++;
    for (i = 0; p[i] && p[i] != ',' && i < 38; i++) sec[i] = p[i];
    sec[i] = 0;
    GetPrivateProfileString("netcard", key, "", d, sizeof d, "NETWORK.INF");
    if (!d[0]) {
        GetSystemDirectory(f, 60);
        lstrcat(f, "\\NETWORK.INF");
        GetPrivateProfileString("netcard", key, key, d, sizeof d, f);
    }
    if (d[0] == '"') {                              /* "description",id,... */
        for (i = 1; d[i] && d[i] != '"'; i++) d[i - 1] = d[i];
        d[i - 1] = 0;
    } else for (i = 0; d[i]; i++) if (d[i] == ',' || d[i] == '"') { d[i] = 0; break; }
    x = add(C_NET, d[0] ? d : key);
    wsprintf(f, "PROTOCOL.INI [%s]", (LPSTR)sec);
    x->loc = put(f);
    wclear();
    GetPrivateProfileString(sec, "INTERRUPT", "", v, sizeof v, "PROTOCOL.INI");
    if (!v[0]) GetPrivateProfileString(sec, "IRQ", "", v, sizeof v, "PROTOCOL.INI");
    irq = -1;
    if (v[0] >= '0' && v[0] <= '9') {
        irq = v[0] - '0';
        if (v[1] >= '0' && v[1] <= '9') irq = irq * 10 + v[1] - '0';
        res_irq(irq);
        addirq(x, irq);
    }
    GetPrivateProfileString(sec, "IOBASE", "", v, sizeof v, "PROTOCOL.INI");
    if (!v[0]) GetPrivateProfileString(sec, "IOADDRESS", "", v, sizeof v, "PROTOCOL.INI");
    if (v[0]) wadd("Input/Output base\t%s\n", (LPSTR)(v[1] == 'x' || v[1] == 'X' ? v + 2 : v));
    if (work[0]) x->res = put(work);
    wclear();
    sysini("386Enh", "netcard3", v, sizeof v);
    if (!v[0]) sysini("386Enh", "netcard", v, sizeof v);
    for (i = 0; v[i]; i++) if (v[i] == ',') v[i] = 0;
    drvfile(v);
    drvfile("NDIS.386");
    x->drv = put(work);
    /* did its driver get the IRQ? */
    if (info) {
        BOOL ok = FALSE, refused = FALSE;
        for (i = 0; i < (int)info->nirq; i++) if (info->irq[i].irq == irq) { if (info->irq[i].ok) ok = TRUE; else refused = TRUE; }
        for (i = 0; v[i] && v[i] != '.'; i++) ;
        v[i] = 0;
        if (v[0] && vxd_find(v) < 0) x->prob = P_NOTLOADED;
        else if (irq > 0 && refused && !ok) x->prob = P_IRQREFUSED;
    }
}

/* the devices and VxDs on an IRQ */
void irq_users(int irq, LPSTR out, int n)
{
    int i, k;
    static char t[64];
    out[0] = 0;
    for (i = 0; i < nnodes; i++)
        for (k = 0; k < nodes[i].nirq; k++)
            if (nodes[i].irq[k] == irq && lstrlen(out) + lstrlen(T(nodes[i].name)) + 4 < n) {
                if (out[0]) lstrcat(out, ", ");
                lstrcat(out, T(nodes[i].name));
            }
    if (info) for (i = 0; i < (int)info->nirq; i++)
        if (info->irq[i].irq == irq && lstrlen(out) + 60 < n) {
            vxd_name(info->irq[i].vxd, t);
            for (k = 0; t[k] && t[k] != ' '; k++) ;
            t[k] = 0;
            lstrcat(out, out[0] ? "  [" : "[");
            lstrcat(out, t);
            lstrcat(out, info->irq[i].ok ? "]" : " refused]");
        }
}

static void conflicts(void)
{
    int i, j;
    for (i = 0; i < nnodes; i++) {
        if (!nodes[i].nirq || nodes[i].prob) continue;
        for (j = 0; j < nnodes; j++)
            if (j != i && nodes[j].nirq && nodes[j].irq[0] == nodes[i].irq[0] && !(nodes[i].share && nodes[j].share) &&
                nodes[i].cls != C_HDC && nodes[j].cls != C_HDC && !(nodes[i].cls == C_PORTS && nodes[j].cls == C_PORTS)) {
                nodes[i].prob = P_CONFLICT;
                nodes[i].note = nodes[j].name;
            }
    }
}

DWORD total_ram_kb(void)
{
    static DWORD m[12];
    DWORD FAR *p = m;
    _fmemset(m, 0xFF, sizeof m);
    _asm {
        push es
        push di
        les di, p
        mov ax, 0500h
        int 31h
        pop di
        pop es
    }
    return m[6] == 0xFFFFFFFFUL ? 0 : m[6] * 4;         /* +18h: physical pages */
}

static HGLOBAL hpool, hnodes, hinfo, hvxds;
void hw_free(void)
{
    if (hpool) { GlobalUnlock(hpool); GlobalFree(hpool); hpool = 0; }
    if (hnodes) { GlobalUnlock(hnodes); GlobalFree(hnodes); hnodes = 0; }
    if (hinfo) { GlobalUnlock(hinfo); GlobalFree(hinfo); hinfo = 0; }
    if (hvxds) { GlobalUnlock(hvxds); GlobalFree(hvxds); hvxds = 0; }
    info = NULL;
}

BOOL hw_collect(void)
{
    DWORD g;
    struct dminfo FAR *pi;
    hw_free();
    hpool = GlobalAlloc(GHND, POOLSZ);
    hnodes = GlobalAlloc(GHND, (DWORD)MAXNODE * sizeof(NODE));
    hinfo = GlobalAlloc(GHND, sizeof(struct dminfo));
    hvxds = GlobalAlloc(GHND, 120L * sizeof(struct dmvxd));
    if (!hpool || !hnodes || !hinfo || !hvxds) { hw_free(); return FALSE; }
    pool = GlobalLock(hpool);
    nodes = (NODE FAR *)GlobalLock(hnodes);
    pi = (struct dminfo FAR *)GlobalLock(hinfo);
    vxds = (struct dmvxd FAR *)GlobalLock(hvxds);
    poolused = 1;
    nnodes = nvxds = 0;
    dm_entry = pm_entry(0x3F36);
    if (dm_entry && dm_call(1, pi, sizeof(*pi))) {
        info = pi;
        nvxds = (int)dm_call(2, vxds, (WORD)(120 * sizeof(struct dmvxd)));
    }
    for (g = 0, dosbuf = 16384; !g && dosbuf >= 2048; dosbuf /= 2) if ((g = GlobalDosAlloc(dosbuf)) != 0) break;
    dsel = LOWORD(g);
    dseg = HIWORD(g);
    get_fst();
    sysini("boot", "display.drv", dispdrv, sizeof dispdrv);
    ids_open();
    sound();
    if (info) pci_bus(0, 0);
    usb_tree();
    disks();
    floppies();
    board();
    network();
    conflicts();
    if (hids != HFILE_ERROR) _lclose(hids);
    hids = HFILE_ERROR;
    if (dsel) GlobalDosFree(dsel);
    dsel = 0;
    return TRUE;
}
