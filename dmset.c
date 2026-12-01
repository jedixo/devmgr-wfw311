/* dmset.c - DEVMGR.CPL: the settings of a device (the Settings page of its properties).
   Values are in SYSTEM.INI and PROTOCOL.INI; a driver is turned off by putting ";dm " in front
   of its SYSTEM.INI line, and on by taking it away. The first change of a session saves
   SYSTEM.DM and PROTOCOL.DM in the Windows directory. Changes need a restart of Windows. */
#include "dm.h"
#include <string.h>

SETTING FAR *sets;
int nsets;
static HGLOBAL hsets;
BOOL set_changed;

static void winfile(LPSTR p, LPCSTR f)
{
    GetWindowsDirectory(p, 120);
    if (p[lstrlen(p) - 1] != '\\') lstrcat(p, "\\");
    lstrcat(p, f);
}

static BOOL copyf(LPCSTR a, LPCSTR b)
{
    OFSTRUCT of;
    HFILE f, g;
    static char t[1024];
    int n;
    char p[160], q[160];
    winfile(p, a);
    winfile(q, b);
    f = OpenFile(p, &of, OF_READ | OF_SHARE_DENY_NONE);
    if (f == HFILE_ERROR) return FALSE;
    g = _lcreat(q, 0);
    if (g == HFILE_ERROR) { _lclose(f); return FALSE; }
    while ((n = (int)_lread(f, t, sizeof t)) > 0) _lwrite(g, t, n);
    _lclose(f);
    _lclose(g);
    return TRUE;
}

static void backup(void)
{
    static BOOL done;
    if (done) return;
    done = TRUE;
    copyf("SYSTEM.INI", "SYSTEM.DM");
    copyf("PROTOCOL.INI", "PROTOCOL.DM");
}

/* ---- driver lines: "<key>=<file>" in [386Enh], several per key ---- */
static BOOL samefile(LPCSTR v, int n, LPCSTR file)
{
    int i, b = 0;
    for (i = 0; i < n; i++) if (v[i] == '\\' || v[i] == ':') b = i + 1;
    while (n > b && (v[n - 1] == ' ' || v[n - 1] == '\r')) n--;
    if (n - b != lstrlen(file)) return FALSE;
    return !_fstrnicmp(v + b, file, n - b);
}

/* action 0: find (1 on, 2 off, 0 no such line); 1: turn on; 2: turn off */
static int drvline(LPCSTR key, LPCSTR file, int action)
{
    char p[160];
    OFSTRUCT of;
    HFILE f;
    LONG n;
    HGLOBAL h;
    LPSTR d, s, e, v;
    int in = 0, r = 0, off, kl = lstrlen(key);
    WritePrivateProfileString(NULL, NULL, NULL, "SYSTEM.INI");      /* Windows' copy of it goes to disk */
    winfile(p, "SYSTEM.INI");
    f = OpenFile(p, &of, OF_READ | OF_SHARE_DENY_NONE);
    if (f == HFILE_ERROR) return 0;
    n = _llseek(f, 0, 2);
    _llseek(f, 0, 0);
    if (n <= 0 || n > 60000L || !(h = GlobalAlloc(GMEM_MOVEABLE, n + 8))) { _lclose(f); return 0; }
    d = GlobalLock(h);
    _lread(f, d, (UINT)n);
    d[(UINT)n] = 0;
    _lclose(f);
    for (s = d; *s; s = *e ? e + 1 : e) {
        for (e = s; *e && *e != '\n'; e++) ;
        if (*s == '[') { in = !_fstrnicmp(s, "[386Enh]", 8); continue; }
        if (!in) continue;
        off = !_fstrncmp(s, ";dm ", 4);
        v = off ? s + 4 : s;
        if (_fstrnicmp(v, key, kl) || v[kl] != '=' || !samefile(v + kl + 1, (int)(e - (v + kl + 1)), file)) continue;
        r = off ? 2 : 1;
        if ((action == 1 && off) || (action == 2 && !off)) {
            backup();
            f = _lcreat(p, 0);
            if (f == HFILE_ERROR) break;
            _lwrite(f, d, (UINT)(s - d));
            if (action == 2) _lwrite(f, ";dm ", 4);
            _lwrite(f, off ? s + 4 : s, (UINT)(n - ((off ? s + 4 : s) - d)));
            _lclose(f);
            r = action;
        }
        break;
    }
    GlobalUnlock(h);
    GlobalFree(h);
    return r;
}

/* ---- the list ---- */
static SETTING FAR *addset(LPCSTR label, int kind, LPCSTR file, LPCSTR sec, LPCSTR key)
{
    SETTING FAR *s;
    if (nsets >= MAXSET) return sets + MAXSET - 1;
    s = sets + nsets++;
    _fmemset(s, 0, sizeof(*s));
    lstrcpy(s->label, label);
    s->kind = (BYTE)kind;
    lstrcpy(s->file, file);
    lstrcpy(s->sec, sec);
    lstrcpy(s->key, key);
    return s;
}

static void ch(SETTING FAR *s, LPCSTR v)
{
    if (lstrlen(s->choices) + lstrlen(v) + 2 > sizeof s->choices) return;
    if (s->choices[0]) lstrcat(s->choices, "|");
    lstrcat(s->choices, v);
}

static void chlist(SETTING FAR *s, LPCSTR v) { lstrcpy(s->choices, v); }

static void drvset(LPCSTR label, LPCSTR key, LPCSTR file)
{
    int st = drvline(key, file, 0);
    SETTING FAR *s;
    if (!st) return;
    s = addset(label, SK_DRIVER, file, "", key);
    chlist(s, "On|Off");
    lstrcpy(s->cur, st == 1 ? "On" : "Off");
}

/* comma-separated field k of a NETWORK.INF value (quotes protect commas) */
static void field(LPCSTR s, int k, LPSTR out, int n)
{
    int q = 0, i = 0;
    for (; *s; s++) {
        if (*s == '"') { q ^= 1; continue; }
        if (*s == ',' && !q) { if (!k--) break; continue; }
        if (!k && i < n - 1 && !(*s == ' ' && !i)) out[i++] = *s;
    }
    out[i] = 0;
}

static LONG num(LPCSTR s)
{
    LONG v = 0;
    int hex = 0;
    if (s[0] == '0' && (s[1] | 32) == 'x') { hex = 1; s += 2; }
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') v = v * (hex ? 16 : 10) + (*s - '0');
        else if (hex && (*s | 32) >= 'a' && (*s | 32) <= 'f') v = v * 16 + ((*s | 32) - 'a' + 10);
        else break;
    }
    return v;
}

static void network(void)
{
    static char l[160], key[40], sec[40], v[200], nif[40], typ[12], spec[160], t[16], a[16], inf[140];
    static const struct { const char *k, *label; } r[3] = { { "irq", "Interrupt (IRQ)" }, { "io", "Base I/O port" }, { "mem", "Base memory address" } };
    int i, k;
    LONG lo, hi, st, x;
    SETTING FAR *s;
    LPSTR p;
    GetSystemDirectory(inf, 120);
    lstrcat(inf, "\\NETWORK.INF");
    GetPrivateProfileString("network.setup", "netcard", "", l, sizeof l, "PROTOCOL.INI");
    if (!l[0]) return;
    field(l, 0, key, sizeof key);
    field(l, 2, sec, sizeof sec);
    GetPrivateProfileString("netcard", key, "", v, sizeof v, inf);
    field(v, 6, nif, sizeof nif);
    for (i = 0; i < 3 && nif[0]; i++) {
        GetPrivateProfileString(nif, r[i].k, "", v, sizeof v, inf);
        if (!v[0]) continue;
        field(v, 0, t, sizeof t);
        field(v, 2, typ, sizeof typ);
        field(v, 3, spec, sizeof spec);
        s = addset(r[i].label, SK_VALUE, "PROTOCOL.INI", sec, t);
        GetPrivateProfileString(sec, t, "", s->cur, sizeof s->cur, "PROTOCOL.INI");
        if (!s->cur[0]) field(v, 4, s->cur, sizeof s->cur);
        if (lstrcmpi(typ, "text")) {
            field(spec, 0, a, sizeof a); lo = num(a);
            field(spec, 1, a, sizeof a); hi = num(a);
            field(spec, 2, a, sizeof a); st = num(a);
            for (x = lo; st > 0 && x <= hi; x += st) {
                if (!lstrcmpi(typ, "hex")) wsprintf(a, "0x%lX", x); else wsprintf(a, "%ld", x);
                ch(s, a);
            }
        } else
            for (p = spec, k = 0; ; k++) {
                field(spec, k, a, sizeof a);
                if (!a[0] || k > 40) break;
                ch(s, a);
            }
    }
    GetPrivateProfileString("386Enh", "netcard3", "", v, sizeof v, "SYSTEM.INI");
    if (v[0]) drvset("Adapter driver", "netcard3", v);
    else {
        /* turned off: the driver the adapter's section in NETWORK.INF names */
        GetPrivateProfileString("netcard", key, "", v, sizeof v, inf);
        field(v, 5, nif, sizeof nif);
        GetPrivateProfileString(nif, "ndis3", "", v, sizeof v, inf);
        for (p = v; *p && *p != ':'; p++) ;
        if (*p) drvset("Adapter driver", "netcard3", p + 1);
    }
}

static void display(void)
{
    char d[40];
    SETTING FAR *s;
    static const char sec[] = "VBESVGA.DRV";
    GetPrivateProfileString("boot", "display.drv", "", d, sizeof d, "SYSTEM.INI");
    if (lstrcmpi(d, "vbesvga.drv")) return;
    s = addset("Screen size", SK_MODE, "SYSTEM.INI", sec, "");
    chlist(s, "Automatic|640x480|800x600|1024x768|1152x864|1280x720|1280x1024|1366x768|1600x1200|1920x1080");
    GetPrivateProfileString(sec, "Width", "", d, sizeof d, "SYSTEM.INI");
    if (!d[0]) lstrcpy(s->cur, "Automatic");
    else {
        lstrcpy(s->cur, d);
        GetPrivateProfileString(sec, "Height", "", d, sizeof d, "SYSTEM.INI");
        lstrcat(s->cur, "x");
        lstrcat(s->cur, d);
    }
    s = addset("Color depth (bits)", SK_VALUE, "SYSTEM.INI", sec, "Depth");
    chlist(s, "8|15|16|24");
    GetPrivateProfileString(sec, "Depth", "8", s->cur, sizeof s->cur, "SYSTEM.INI");
}

void set_list(NODE FAR *n)
{
    SETTING FAR *s;
    char k[12], t[40];
    int i;
    if (!hsets) { hsets = GlobalAlloc(GHND, (DWORD)MAXSET * sizeof(SETTING)); if (!hsets) return; sets = (SETTING FAR *)GlobalLock(hsets); }
    nsets = 0;
    switch (n->cls) {
    case C_NET:
        if (!n->bus) network();
        break;
    case C_DISPLAY:
        display();
        break;
    case C_PORTS: {
        LPSTR p = T(n->name);
        while (*p && _fstrncmp(p, "(COM", 4)) p++;
        if (!*p) break;
        i = p[4] - '0';
        wsprintf(k, "COM%dIrq", i);
        s = addset("Interrupt (IRQ)", SK_VALUE, "SYSTEM.INI", "386Enh", k);
        chlist(s, "3|4|5|7|10|11|12|15|-1");
        wsprintf(t, "%d", i & 1 ? 4 : 3);
        GetPrivateProfileString("386Enh", k, t, s->cur, sizeof s->cur, "SYSTEM.INI");
        wsprintf(k, "COM%dFIFO", i);
        s = addset("Use the FIFO (16550A)", SK_VALUE, "SYSTEM.INI", "386Enh", k);
        chlist(s, "1|0");
        GetPrivateProfileString("386Enh", k, "1", s->cur, sizeof s->cur, "SYSTEM.INI");
        break;
    }
    case C_USB: case C_HID:
        drvset("USB driver", "device", "usb.386");
        s = addset("Drive letters for USB disks", SK_VALUE, "SYSTEM.INI", "FAT32", "USB");
        chlist(s, "1|0");
        GetPrivateProfileString("FAT32", "USB", "1", s->cur, sizeof s->cur, "SYSTEM.INI");
        break;
    case C_SOUND:
        if (n->bus != 2) drvset("Sound driver", "device", "winaudio.386");
        break;
    case C_FDC: case C_FLOPPY:
        drvset("32-bit floppy driver", "device", "floppy.386");
        break;
    case C_CDROM:
        s = addset("32-bit CD/DVD access (1 on, 0 off)", SK_VALUE, "SYSTEM.INI", "FAT32", "CD");
        chlist(s, "1|0");
        GetPrivateProfileString("FAT32", "CD", "1", s->cur, sizeof s->cur, "SYSTEM.INI");
        break;
    }
    for (i = 0; i < nsets; i++) lstrcpy(sets[i].val, sets[i].cur);
}

/* writes the values that were changed; TRUE if any */
BOOL set_apply(void)
{
    int i;
    BOOL any = FALSE;
    for (i = 0; i < nsets; i++) {
        SETTING FAR *s = sets + i;
        if (!lstrcmp(s->cur, s->val)) continue;
        any = TRUE;
        backup();
        switch (s->kind) {
        case SK_VALUE:
            WritePrivateProfileString(s->sec, s->key, s->val, s->file);
            break;
        case SK_MODE: {
            char w[16];
            LPSTR p;
            lstrcpy(w, s->val);
            for (p = w; *p && *p != 'x'; p++) ;
            if (*p) {
                *p = 0;
                WritePrivateProfileString(s->sec, "Width", w, s->file);
                WritePrivateProfileString(s->sec, "Height", p + 1, s->file);
            } else {
                WritePrivateProfileString(s->sec, "Width", NULL, s->file);
                WritePrivateProfileString(s->sec, "Height", NULL, s->file);
            }
            break;
        }
        case SK_DRIVER:
            drvline(s->key, s->file, s->val[1] == 'n' ? 1 : 2);
            if (!lstrcmpi(s->file, "usb.386")) {        /* its mouse driver goes with it */
                char m[40];
                GetPrivateProfileString("boot", "mouse.drv", "", m, sizeof m, "SYSTEM.INI");
                if (s->val[1] != 'n' && !lstrcmpi(m, "winmouse.drv")) {
                    WritePrivateProfileString("boot", "mouse.drv", "mouse.drv", "SYSTEM.INI");
                    WritePrivateProfileString("boot.description", "mouse.drv", "Microsoft, or IBM PS/2", "SYSTEM.INI");
                    WritePrivateProfileString("DeviceManager", "WinMouse", "1", "SYSTEM.INI");
                } else if (s->val[1] == 'n' && GetPrivateProfileInt("DeviceManager", "WinMouse", 0, "SYSTEM.INI") && !lstrcmpi(m, "mouse.drv")) {
                    WritePrivateProfileString("boot", "mouse.drv", "winmouse.drv", "SYSTEM.INI");
                    WritePrivateProfileString("boot.description", "mouse.drv", "USB or PS/2 mouse (WINMOUSE)", "SYSTEM.INI");
                    WritePrivateProfileString("DeviceManager", "WinMouse", NULL, "SYSTEM.INI");
                }
            }
            break;
        }
        lstrcpy(s->cur, s->val);
    }
    if (any) {
        WritePrivateProfileString(NULL, NULL, NULL, "SYSTEM.INI");
        WritePrivateProfileString(NULL, NULL, NULL, "PROTOCOL.INI");
        set_changed = TRUE;
    }
    return any;
}

void set_free(void)
{
    if (hsets) { GlobalUnlock(hsets); GlobalFree(hsets); hsets = 0; }
    nsets = 0;
}
