/* dmcpl.c - DEVMGR.CPL: the System control panel of Windows 95/98 for WfW 3.11: General,
   Device Manager and Performance. The hardware comes from dmhw.c. */
#include "dm.h"
#include "dmcpl.h"
#include <string.h>

#define CPL_INIT 1
#define CPL_GETCOUNT 2
#define CPL_INQUIRE 3
#define CPL_DBLCLK 5
typedef struct { int idIcon, idName, idInfo; LONG lData; } CPLINFO;

HINSTANCE hinst;
static HBITMAP hbm;
static HWND hmain, hpane;
static int curtab;
static BOOL done;
static DWORD usbsig;

/* ---- the tabs (Windows 3.1 has no such control): class DMTabs, titles separated by tabs in
   the window text; the parent gets WM_COMMAND (id, new tab in the high word) ---- */
#define TABH(h) 20
static int tabcount(HWND h, LPSTR t) { int n = 1; GetWindowText(h, t, 120); while (*t) if (*t++ == '\t') n++; return n; }

static void tabrect(HWND h, HDC dc, int i, RECT FAR *r)
{
    static char t[122];
    char *p = t, *q;
    int x = 2, k, w;
    GetWindowText(h, t, 120);
    for (k = 0; ; k++) {
        for (q = p; *q && *q != '\t'; q++) ;
        w = LOWORD(GetTextExtent(dc, p, (int)(q - p))) + 16;
        if (k == i) { r->left = x; r->right = x + w; r->top = 2; r->bottom = TABH(h); return; }
        x += w;
        if (!*q) break;
        p = q + 1;
    }
    SetRectEmpty(r);
}

static void edge(HDC dc, int x1, int y1, int x2, int y2, COLORREF c)
{
    HPEN p = CreatePen(PS_SOLID, 1, c), o = SelectObject(dc, p);
    MoveTo(dc, x1, y1);
    LineTo(dc, x2, y2);
    SelectObject(dc, o);
    DeleteObject(p);
}

LRESULT FAR PASCAL __export TabProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    static char t[122];
    int n, i, cur = GetWindowWord(h, 0);
    RECT r, c;
    HFONT f = (HFONT)GetWindowWord(h, 2);
    HDC dc;
    switch (msg) {
    case WM_SETFONT: SetWindowWord(h, 2, (WORD)wp); return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, NULL, TRUE); return 0;
    case WM_USER:                                       /* select tab wp */
        SetWindowWord(h, 0, (WORD)wp);
        InvalidateRect(h, NULL, TRUE);
        SendMessage(GetParent(h), WM_COMMAND, GetWindowWord(h, GWW_ID), MAKELPARAM(h, wp));
        return 0;
    case WM_KEYDOWN:
        n = tabcount(h, t);
        if (wp == VK_LEFT && cur > 0) SendMessage(h, WM_USER, cur - 1, 0);
        if (wp == VK_RIGHT && cur < n - 1) SendMessage(h, WM_USER, cur + 1, 0);
        return 0;
    case WM_LBUTTONDOWN:
        dc = GetDC(h);
        if (f) SelectObject(dc, f);
        n = tabcount(h, t);
        for (i = 0; i < n; i++) {
            tabrect(h, dc, i, &r);
            if (PtInRect(&r, MAKEPOINT(lp))) break;
        }
        ReleaseDC(h, dc);
        if (i < n && i != cur) SendMessage(h, WM_USER, i, 0);
        SetFocus(h);
        return 0;
    case WM_ERASEBKGND: {
        HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        GetClientRect(h, &c);
        FillRect((HDC)wp, &c, b);
        DeleteObject(b);
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        COLORREF hi = GetSysColor(COLOR_BTNHIGHLIGHT), sh = GetSysColor(COLOR_BTNSHADOW), bk = RGB(0, 0, 0);
        dc = BeginPaint(h, &ps);
        if (f) SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        GetClientRect(h, &c);
        /* the page */
        edge(dc, 0, TABH(h), c.right - 1, TABH(h), hi);
        edge(dc, 0, TABH(h), 0, c.bottom - 1, hi);
        edge(dc, 1, c.bottom - 2, c.right - 1, c.bottom - 2, sh);
        edge(dc, c.right - 2, TABH(h) + 1, c.right - 2, c.bottom - 1, sh);
        edge(dc, 0, c.bottom - 1, c.right, c.bottom - 1, bk);
        edge(dc, c.right - 1, TABH(h), c.right - 1, c.bottom, bk);
        n = tabcount(h, t);
        {
            char *p = t, *q;
            for (i = 0; i < n; i++) {
                int up = i == cur ? 2 : 0;
                for (q = p; *q && *q != '\t'; q++) ;
                tabrect(h, dc, i, &r);
                if (up) {
                    HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
                    r.left -= 2; r.right += 2; r.top -= 2; r.bottom += 1;
                    FillRect(dc, &r, b);
                    DeleteObject(b);
                }
                edge(dc, r.left, r.top + 2, r.left, r.bottom, hi);
                edge(dc, r.left + 1, r.top + 1, r.left + 2, r.top + 1, hi);
                edge(dc, r.left + 2, r.top, r.right - 2, r.top, hi);
                edge(dc, r.right - 2, r.top + 1, r.right - 2, r.bottom, sh);
                edge(dc, r.right - 1, r.top + 2, r.right - 1, r.bottom, bk);
                r.bottom -= up ? 2 : 0;
                DrawText(dc, p, (int)(q - p), &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (up && GetFocus() == h) { InflateRect(&r, -4, -3); DrawFocusRect(dc, &r); }
                p = *q ? q + 1 : q;
            }
        }
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProc(h, msg, wp, lp);
}

static void drawicon(HDC dc, int x, int y, int cls)
{
    HDC m = CreateCompatibleDC(dc);
    HBITMAP o = SelectObject(m, hbm);
    BitBlt(dc, x, y, 16, 16, m, cls * 16, 0, SRCCOPY);
    SelectObject(m, o);
    DeleteDC(m);
}

/* the yellow circle with ! */
static void drawmark(HDC dc, int x, int y)
{
    HBRUSH b = CreateSolidBrush(RGB(255, 255, 0)), o = SelectObject(dc, b);
    HPEN p = SelectObject(dc, GetStockObject(BLACK_PEN));
    Ellipse(dc, x, y, x + 11, y + 11);
    edge(dc, x + 5, y + 2, x + 5, y + 6, RGB(0, 0, 0));
    edge(dc, x + 5, y + 7, x + 5, y + 9, RGB(0, 0, 0));
    SelectObject(dc, p);
    SelectObject(dc, o);
    DeleteObject(b);
}

/* ---- problems ---- */
static void problem(NODE FAR *n, LPSTR out)
{
    switch (n->prob) {
    case P_NODRIVER: lstrcpy(out, "There is no driver for this device. (Code 28)\n\nWindows for Workgroups cannot use it."); break;
    case P_NOTLOADED: lstrcpy(out, "The driver for this device is not loaded. (Code 2)\n\nLook at its lines in SYSTEM.INI, and restart Windows."); break;
    case P_IRQREFUSED: lstrcpy(out, "The driver could not get this device's interrupt request (IRQ). (Code 12)\n\nAnother device or driver has it: set the device to another IRQ."); break;
    case P_CONFLICT: wsprintf(out, "This device uses the same interrupt request (IRQ) as another device:\n%s\n\nIf both are used at the same time, one of them may not work.", T(n->note)); break;
    case P_REALMODE: lstrcpy(out, "This device works through MS-DOS and the BIOS (real mode), not through a 32-bit driver."); break;
    default:
        lstrcpy(out, n->drv || n->bus != 1 ? "This device is working properly." : "This device is working properly. It needs no driver.");
    }
}

/* ---- the tree ---- */
typedef struct { BYTE kind, depth, box, last; int idx; } VIS;      /* kind 0 computer, 1 class, 2 device, 3 bus */
#define MAXVIS 200
static VIS vis[MAXVIS];
static int nvis, byconn;
static BYTE copen[NCLASS], bopen[3] = { 1, 1, 1 };
static HWND htree;
static const char *busnames[3] = { "System board", "PCI bus", "Universal Serial Bus" };

static void addvis(int kind, int idx, int depth, int box)
{
    if (nvis >= MAXVIS) return;
    vis[nvis].kind = (BYTE)kind;
    vis[nvis].idx = idx;
    vis[nvis].depth = (BYTE)depth;
    vis[nvis].box = (BYTE)box;      /* 0 none, 1 +, 2 - */
    nvis++;
}

static void conn_children(int parent, int depth)
{
    int i;
    for (i = 0; i < nnodes; i++) if (nodes[i].parent == parent) {
        addvis(2, i, depth, 0);
        conn_children(i, depth + 1);
    }
}

static void build(void)
{
    int c, i, n, top;
    nvis = 0;
    addvis(0, 0, 0, 0);
    if (!byconn) {
        for (c = 1; c < NCLASS; c++) {
            for (n = i = 0; i < nnodes; i++) if (nodes[i].cls == c) { n++; if (nodes[i].prob && nodes[i].prob != P_REALMODE) copen[c] |= 2; }
            if (!n) continue;
            addvis(1, c, 1, copen[c] ? 2 : 1);
            if (copen[c]) for (i = 0; i < nnodes; i++) if (nodes[i].cls == c) addvis(2, i, 2, 0);
        }
    } else {
        for (c = 0; c < 2; c++) {
            for (n = i = 0; i < nnodes; i++) if (nodes[i].bus == c) n++;
            if (!n) continue;
            addvis(3, c, 1, bopen[c] ? 2 : 1);
            if (bopen[c]) for (i = 0; i < nnodes; i++) if (nodes[i].bus == c && nodes[i].parent < 0) {
                addvis(2, i, 2, 0);
                conn_children(i, 3);
            }
        }
        for (i = 0; i < nnodes; i++) if (nodes[i].bus == 2 && nodes[i].parent < 0) { addvis(2, i, 1, 0); conn_children(i, 2); }
    }
    top = (int)SendMessage(htree, LB_GETTOPINDEX, 0, 0);
    i = (int)SendMessage(htree, LB_GETCURSEL, 0, 0);
    SendMessage(htree, WM_SETREDRAW, FALSE, 0);
    SendMessage(htree, LB_RESETCONTENT, 0, 0);
    for (c = 0; c < nvis; c++) SendMessage(htree, LB_ADDSTRING, 0, (LPARAM)(LPSTR)(DWORD)c);
    SendMessage(htree, LB_SETCURSEL, i < 0 ? 0 : i < nvis ? i : nvis - 1, 0);
    SendMessage(htree, LB_SETTOPINDEX, top, 0);
    SendMessage(htree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(htree, NULL, TRUE);
}

static void toggle(int v)
{
    if (v < 0 || v >= nvis || !vis[v].box) return;
    if (vis[v].kind == 1) copen[vis[v].idx] = (BYTE)(copen[vis[v].idx] ? 0 : 1);
    else if (vis[v].kind == 3) bopen[vis[v].idx] ^= 1;
    build();
}

static void drawitem(DRAWITEMSTRUCT FAR *di)
{
    RECT r = di->rcItem, t;
    HDC dc = di->hDC;
    VIS *v;
    LPCSTR s;
    int x, cls, y = r.top, mid = r.top + 8, i = (int)di->itemID;
    BOOL mark = FALSE;
    if (i < 0 || i >= nvis) return;
    v = &vis[i];
    FillRect(dc, &r, GetStockObject(WHITE_BRUSH));
    x = r.left + 4 + v->depth * 18;
    if (v->depth) {
        edge(dc, x - 10, i == nvis - 1 || v->depth > 1 ? r.top : r.top, x - 10, i < nvis - 1 && vis[i + 1].depth >= v->depth ? r.bottom : mid, RGB(128, 128, 128));
        edge(dc, x - 10, mid, x - 1, mid, RGB(128, 128, 128));
        if (v->box) {
            RECT b;
            SetRect(&b, x - 14, mid - 4, x - 5, mid + 5);
            FillRect(dc, &b, GetStockObject(WHITE_BRUSH));
            FrameRect(dc, &b, GetStockObject(GRAY_BRUSH));
            edge(dc, x - 12, mid, x - 7, mid, RGB(0, 0, 0));
            if (v->box == 1) edge(dc, x - 10, mid - 2, x - 10, mid + 3, RGB(0, 0, 0));
        }
    }
    switch (v->kind) {
    case 0: cls = C_COMPUTER; s = "Computer"; break;
    case 1: cls = v->idx; s = classnames[v->idx]; break;
    case 3: cls = v->idx == 2 ? C_USB : C_SYSTEM; s = busnames[v->idx]; break;
    default:
        cls = nodes[v->idx].cls;
        s = T(nodes[v->idx].name);
        mark = nodes[v->idx].prob && nodes[v->idx].prob != P_REALMODE;
    }
    drawicon(dc, x, y, cls);
    if (mark) drawmark(dc, x + 6, y + 5);
    t = r;
    t.left = x + 20;
    t.right = t.left + LOWORD(GetTextExtent(dc, s, lstrlen(s))) + 4;
    SetBkMode(dc, TRANSPARENT);
    if (di->itemState & ODS_SELECTED) {
        HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_HIGHLIGHT));
        FillRect(dc, &t, b);
        DeleteObject(b);
        SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
    } else SetTextColor(dc, RGB(0, 0, 0));
    TextOut(dc, t.left + 2, t.top + 1, s, lstrlen(s));
    if (di->itemState & ODS_FOCUS) DrawFocusRect(dc, &t);
}

/* ---- a text's lines into a list box ---- */
static void lines(HWND lb, LPSTR s)
{
    static char l[260];
    int k = 0, w = 0, e;
    HDC dc = GetDC(lb);
    HFONT f = (HFONT)SendMessage(lb, WM_GETFONT, 0, 0);
    if (f) SelectObject(dc, f);
    SendMessage(lb, LB_RESETCONTENT, 0, 0);
    for (; ; s++) {
        if (*s && *s != '\n') { if (k < sizeof l - 1) l[k++] = *s; continue; }
        l[k] = 0;
        if (k) {
            SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(LPSTR)l);
            e = LOWORD(GetTextExtent(dc, l, k));
            if (e > w) w = e;
        }
        k = 0;
        if (!*s) break;
    }
    ReleaseDC(lb, dc);
    SendMessage(lb, LB_SETHORIZONTALEXTENT, w + 8, 0);
}

/* ---- a device's properties ---- */
static int propnode;
static const int page1[] = { IDC_L1, IDC_TYPE, IDC_L2, IDC_MFR, IDC_L3, IDC_LOC, IDC_GROUP, IDC_STATUS, 0 };
static const int page2[] = { IDC_LFILES, IDC_FILES, IDC_CHANGE, 0 };
static const int page4[] = { IDC_LSET, IDC_SLIST, IDC_LVAL, IDC_SVAL, IDC_SNOTE, 0 };
static const int page3[] = { IDC_LRES, IDC_RES, IDC_LCONF, IDC_CONF, 0 };

static void showctl(HWND d, const int *p, int on) { for (; *p; p++) ShowWindow(GetDlgItem(d, *p), on ? SW_SHOW : SW_HIDE); }

static const char *changecmd(int cls)
{
    switch (cls) {
    case C_DISPLAY: case C_KEYBOARD: case C_MOUSE: return "WINSETUP.EXE";
    case C_NET: return "WINSETUP.EXE /Z";
    case C_SOUND: return "CONTROL.EXE DRIVERS";
    case C_PORTS: return "CONTROL.EXE PORTS";
    }
    return NULL;
}

static void setline(HWND d, int i, int replace)
{
    static char t[90];
    HWND lb = GetDlgItem(d, IDC_SLIST);
    wsprintf(t, "%s\t%s", (LPSTR)sets[i].label, (LPSTR)sets[i].val);
    if (replace) { SendMessage(lb, WM_SETREDRAW, FALSE, 0); SendMessage(lb, LB_DELETESTRING, i, 0); }
    SendMessage(lb, LB_INSERTSTRING, i, (LPARAM)(LPSTR)t);
    if (replace) { SendMessage(lb, LB_SETCURSEL, i, 0); SendMessage(lb, WM_SETREDRAW, TRUE, 0); InvalidateRect(lb, NULL, TRUE); }
}

static void setvalues(HWND d)           /* the choices of the selected setting */
{
    int i = (int)SendDlgItemMessage(d, IDC_SLIST, LB_GETCURSEL, 0, 0), k = 0, sel = -1;
    static char t[44];
    LPSTR p;
    HWND c = GetDlgItem(d, IDC_SVAL);
    SendMessage(c, CB_RESETCONTENT, 0, 0);
    if (i < 0 || i >= nsets) { EnableWindow(c, FALSE); return; }
    EnableWindow(c, TRUE);
    for (p = sets[i].choices; *p; k++) {
        int n = 0;
        while (*p && *p != '|') { if (n < 42) t[n++] = *p; p++; }
        t[n] = 0;
        if (*p) p++;
        SendMessage(c, CB_ADDSTRING, 0, (LPARAM)(LPSTR)t);
        if (!lstrcmpi(t, sets[i].val)) sel = k;
    }
    if (sel < 0) { SendMessage(c, CB_ADDSTRING, 0, (LPARAM)(LPSTR)sets[i].val); sel = k; }
    SendMessage(c, CB_SETCURSEL, sel, 0);
}

BOOL FAR PASCAL __export PropProc(HWND d, UINT msg, WPARAM wp, LPARAM lp)
{
    NODE FAR *n = nodes + propnode;
    static char t[400];
    switch (msg) {
    case WM_INITDIALOG: {
        static int tabs[] = { 84 };
        HWND c;
        SendDlgItemMessage(d, IDC_RES, LB_SETTABSTOPS, 1, (LPARAM)(int FAR *)tabs);
        wsprintf(t, "%s Properties", T(n->name));
        SetWindowText(d, t);
        SetDlgItemText(d, IDC_NAME, T(n->name));
        SetDlgItemText(d, IDC_TYPE, classnames[n->cls]);
        SetDlgItemText(d, IDC_MFR, n->mfr ? T(n->mfr) : (LPSTR)"(unknown)");
        SetDlgItemText(d, IDC_LOC, n->loc ? T(n->loc) : (LPSTR)"System board");
        problem(n, t);
        SetDlgItemText(d, IDC_STATUS, t);
        if (n->drv) lines(GetDlgItem(d, IDC_FILES), T(n->drv));
        else SendDlgItemMessage(d, IDC_FILES, LB_ADDSTRING, 0, (LPARAM)(LPSTR)(n->prob == P_NODRIVER ? "No driver for this device" : "No driver files are needed for this device"));
        if (n->res) lines(GetDlgItem(d, IDC_RES), T(n->res));
        else SendDlgItemMessage(d, IDC_RES, LB_ADDSTRING, 0, (LPARAM)(LPSTR)"This device uses no resources");
        SetDlgItemText(d, IDC_CONF, n->prob == P_CONFLICT ? T(n->note) : n->prob == P_IRQREFUSED ? (LPSTR)"The IRQ is taken by another device or driver." : (LPSTR)"No conflicts.");
        if (!changecmd(n->cls) || n->bus) EnableWindow(GetDlgItem(d, IDC_CHANGE), FALSE);
        {
            static int stabs[] = { 130 };
            int i;
            SendDlgItemMessage(d, IDC_SLIST, LB_SETTABSTOPS, 1, (LPARAM)(int FAR *)stabs);
            set_list(n);
            for (i = 0; i < nsets; i++) setline(d, i, 0);
            if (!nsets) SendDlgItemMessage(d, IDC_SLIST, LB_ADDSTRING, 0, (LPARAM)(LPSTR)"This device has no settings here");
            else SendDlgItemMessage(d, IDC_SLIST, LB_SETCURSEL, 0, 0);
            setvalues(d);
        }
        c = GetDlgItem(d, IDC_TABS);
        SetWindowPos(c, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        ShowWindow(GetDlgItem(d, IDC_LOGO), SW_HIDE);
        SendMessage(c, WM_USER, 0, 0);
        return TRUE;
    }
    case WM_CTLCOLOR:
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(d, &ps);
        EndPaint(d, &ps);
        return FALSE;
    }
    case WM_COMMAND:
        if (wp == IDC_TABS) {
            int p = HIWORD(lp);
            showctl(d, page1, p == 0);
            showctl(d, page2, p == 1);
            showctl(d, page3, p == 2);
            showctl(d, page4, p == 3);
            return TRUE;
        }
        if (wp == IDC_SLIST && HIWORD(lp) == LBN_SELCHANGE) { setvalues(d); return TRUE; }
        if (wp == IDC_SVAL && HIWORD(lp) == CBN_SELCHANGE) {
            int i = (int)SendDlgItemMessage(d, IDC_SLIST, LB_GETCURSEL, 0, 0), k = (int)SendDlgItemMessage(d, IDC_SVAL, CB_GETCURSEL, 0, 0);
            if (i >= 0 && i < nsets && k >= 0) {
                SendDlgItemMessage(d, IDC_SVAL, CB_GETLBTEXT, k, (LPARAM)(LPSTR)t);
                if (lstrlen(t) < sizeof sets[0].val) lstrcpy(sets[i].val, t);
                setline(d, i, 1);
            }
            return TRUE;
        }
        if (wp == IDC_CHANGE) {
            const char *c = changecmd(n->cls);
            if (c) WinExec(c, SW_SHOWNORMAL);
            return TRUE;
        }
        if (wp == IDOK) { set_apply(); EndDialog(d, 1); return TRUE; }
        if (wp == IDCANCEL) { EndDialog(d, 0); return TRUE; }
        break;
    }
    return FALSE;
}

/* ---- the computer's properties: resources by type ---- */
static void reslist(HWND d, int which, HFILE f)
{
    HWND lb = d ? GetDlgItem(d, IDC_LIST) : NULL;
    static char t[320], u[220], nm[64];
    int i, k;
    static const char *dmauses[] = { "", "", "Standard floppy disk controller", "", "Direct memory access controller (cascade)", "", "", "" };
#define OUT(s) do { if (lb) SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(LPSTR)(s)); else { _lwrite(f, "  ", 2); _lwrite(f, s, lstrlen(s)); _lwrite(f, "\r\n", 2); } } while (0)
    if (lb) SendMessage(lb, LB_RESETCONTENT, 0, 0);
    if (!info && which != IDC_IRQ) { OUT("DEVMGR.386 is not loaded."); return; }
    switch (which) {
    case IDC_IRQ:
        for (i = 0; i < 16; i++) {
            irq_users(i, u, sizeof u);
            wsprintf(t, "%02d\t%s", i, (LPSTR)(u[0] ? u : info && (info->irqstat[i] & 0x80000000UL) ? "(a Windows driver)" : "-"));
            OUT(t);
        }
        break;
    case IDC_DMA:
        for (i = 0; i < 8; i++) {
            lstrcpy(u, dmauses[i]);
            for (k = 0; k < (int)info->ndma; k++) if (info->dma[k].chan == i) {
                vxd_name(info->dma[k].vxd, nm);
                if (u[0]) lstrcat(u, ", ");
                lstrcat(u, nm);
                if (!info->dma[k].ok) lstrcat(u, " refused");
            }
            wsprintf(t, "%02d\t%s", i, (LPSTR)(u[0] ? u : "-"));
            OUT(t);
        }
        break;
    case IDC_IO: {
        WORD cur = 0, best;
        int bi;
        /* in order of port; a run of ports of one owner on one line */
        for (;;) {
            for (bi = -1, best = 0xFFFF, i = 0; i < (int)info->nio; i++)
                if (info->io[i].port >= cur && info->io[i].port <= best) { best = info->io[i].port; bi = i; }
            if (bi < 0) break;
            for (k = best; ; k++) {
                for (i = 0; i < (int)info->nio; i++) if (info->io[i].port == (WORD)(k + 1) && info->io[i].vxd == info->io[bi].vxd) break;
                if (i == (int)info->nio) break;
            }
            if (info->io[bi].vxd == DM_NOVXD && ((best & 0xFEF8) == 0x2F8 || (best & 0xFEF8) == 0x2E8)) lstrcpy(nm, "VCD (COM ports)");
            else vxd_name(info->io[bi].vxd, nm);
            wsprintf(t, "%04X - %04X\t%s%s", best, k, (LPSTR)nm, (LPSTR)(info->io[bi].ok ? "" : "  refused"));
            OUT(t);
            if (k >= 0xFFFE) break;
            cur = (WORD)(k + 1);
        }
        break;
    }
    case IDC_VXD:
        for (i = 0; i < nvxds; i++) {
            vxd_name(i, nm);
            if (vxds[i].id) wsprintf(t, "%04X\t%s\t%d.%02d", vxds[i].id, (LPSTR)nm, vxds[i].vmaj, vxds[i].vmin);
            else wsprintf(t, "\t%s\t%d.%02d", (LPSTR)nm, vxds[i].vmaj, vxds[i].vmin);
            OUT(t);
        }
        break;
    }
}

BOOL FAR PASCAL __export ResProc(HWND d, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        static int tabs[] = { 48, 176 };
        SendDlgItemMessage(d, IDC_LIST, LB_SETTABSTOPS, 2, (LPARAM)(int FAR *)tabs);
        SendDlgItemMessage(d, IDC_LIST, LB_SETHORIZONTALEXTENT, 900, 0);
        CheckRadioButton(d, IDC_IRQ, IDC_VXD, IDC_IRQ);
        reslist(d, IDC_IRQ, 0);
        return TRUE;
    }
    case WM_COMMAND:
        if (wp >= IDC_IRQ && wp <= IDC_VXD) { reslist(d, wp, 0); return TRUE; }
        if (wp == IDOK || wp == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}

static void properties(void)
{
    int v = (int)SendMessage(htree, LB_GETCURSEL, 0, 0);
    if (v < 0 || v >= nvis) return;
    if (vis[v].kind == 0) DialogBox(hinst, MAKEINTRESOURCE(DLG_RES), hmain, (DLGPROC)ResProc);
    else if (vis[v].kind == 2) {
        propnode = vis[v].idx;
        DialogBox(hinst, MAKEINTRESOURCE(DLG_PROP), hmain, (DLGPROC)PropProc);
    } else toggle(v);
}

/* ---- General and Performance ---- */
static void commas(char *out, DWORD v)
{
    char tmp[16];
    int i = 0, k = 0, n;
    do { tmp[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    for (n = i; n--; ) { out[k++] = tmp[n]; if (n && n % 3 == 0) out[k++] = ','; }
    out[k] = 0;
}

static void cpuname(LPSTR t)
{
    struct dmcpu FAR *c;
    HGLOBAL g = GlobalAlloc(GHND, sizeof(struct dmcpu));
    DWORD wf = GetWinFlags();
    c = (struct dmcpu FAR *)GlobalLock(g);
    if (dm_cpu(c) && c->cpuid) {
        LPSTR b = c->brand;
        while (*b == ' ') b++;
        if (*b) lstrcpy(t, b);
        else wsprintf(t, "%s Family %d Model %d", (LPSTR)c->vendor, (int)(c->sig >> 8) & 15, (int)(c->sig >> 4) & 15);
    } else lstrcpy(t, wf & WF_CPU486 ? "80486 processor" : "80386 processor");
    GlobalUnlock(g);
    GlobalFree(g);
}

static void general(HWND d)
{
    static char t[260], a[80], k[20];
    HINSTANCE u = GetModuleHandle("USER");
    WORD v = LOWORD(GetVersion()), dv = HIWORD(GetVersion());
    if (v == 0x0A03) wsprintf(t, "Microsoft Windows for Workgroups\n3.11\nMS-DOS %d.%02d", HIBYTE(dv), LOBYTE(dv));   /* GetVersion says 3.10 */
    else wsprintf(t, "Microsoft Windows\n%d.%02d\nMS-DOS %d.%02d", LOBYTE(v), HIBYTE(v), HIBYTE(dv), LOBYTE(dv));
    SetDlgItemText(d, IDC_VER, t);
    t[0] = 0;
    LoadString(u, 514, t, 80);
    LoadString(u, 515, a, sizeof a);
    while (lstrlen(t) && t[lstrlen(t) - 1] == ' ') t[lstrlen(t) - 1] = 0;
    lstrcat(t, "\n");
    lstrcat(t, a);
    SetDlgItemText(d, IDC_OWNER, t);
    cpuname(t);
    commas(k, total_ram_kb());
    lstrcat(t, "\n");
    lstrcat(t, k);
    lstrcat(t, " KB RAM");
    SetDlgItemText(d, IDC_CPU, t);
}

static void perf(HWND lb, HFILE f)
{
    static char t[160], a[20], u[120];
    static int tabs[] = { 90 };
    int i, swap = 0;
    DWORD e;
#define PUTL(s) do { if (lb) SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(LPSTR)(s)); else { _lwrite(f, "  ", 2); _lwrite(f, s, lstrlen(s)); _lwrite(f, "\r\n", 2); } } while (0)
    if (lb) { SendMessage(lb, LB_RESETCONTENT, 0, 0); SendMessage(lb, LB_SETTABSTOPS, 1, (LPARAM)(int FAR *)tabs); }
    commas(a, total_ram_kb());
    wsprintf(t, "Memory:\t%s KB of RAM", (LPSTR)a);
    PUTL(t);
    wsprintf(t, "System resources:\t%d%% free", GetFreeSystemResources(0));
    PUTL(t);
    commas(a, GetFreeSpace(0) / 1024);
    wsprintf(t, "Free for programs:\t%s KB", (LPSTR)a);
    PUTL(t);
    for (i = 0; i < 26; i++) if (drive_line(i, u)) { wsprintf(t, "%s\t%s", (LPSTR)(swap++ ? "" : "File system:"), (LPSTR)u); PUTL(t); }
    GetPrivateProfileString("386Enh", "32BitDiskAccess", "off", a, sizeof a, "SYSTEM.INI");
    wsprintf(t, "32-bit disk access:\t%s", (LPSTR)(a[0] == 'o' && a[1] == 'n' ? "on" : a[0] == 'O' && (a[1] | 32) == 'n' ? "on" : "off"));
    PUTL(t);
    {
        char w[144];
        OFSTRUCT of;
        GetWindowsDirectory(w, 120);
        lstrcat(w, "\\SPART.PAR");
        wsprintf(t, "Virtual memory:\t%s swap file", (LPSTR)(OpenFile(w, &of, OF_EXIST) != HFILE_ERROR ? "permanent" : "temporary"));
        PUTL(t);
    }
    e = GetWinFlags();
    wsprintf(t, "Windows mode:\t%s", (LPSTR)(e & WF_ENHANCED ? "386 enhanced" : "standard"));
    PUTL(t);
    if (!info) PUTL("DEVMGR.386 is not loaded: the device list is not complete.");
    for (swap = i = 0; i < nnodes; i++) if (nodes[i].prob) {
        wsprintf(t, "%s\t%s%s", (LPSTR)(swap++ ? "" : "Look at:"), T(nodes[i].name), (LPSTR)(nodes[i].prob == P_REALMODE ? " (real mode)" : nodes[i].prob == P_NODRIVER ? " (no driver)" : ""));
        PUTL(t);
    }
}

/* ---- the report: DEVICES.TXT in the Windows directory, shown in Notepad ---- */
static void wl(HFILE f, LPCSTR s) { _lwrite(f, s, lstrlen(s)); _lwrite(f, "\r\n", 2); }
static void wtext(HFILE f, LPCSTR head, LPSTR s)
{
    char c;
    wl(f, head);
    _lwrite(f, "      ", 6);
    for (; *s; s++) {
        c = *s;
        if (c == '\n') { _lwrite(f, "\r\n", 2); if (s[1]) _lwrite(f, "      ", 6); }
        else if (c == '\t') _lwrite(f, "  ", 2);
        else _lwrite(f, &c, 1);
    }
}

static void report(void)
{
    static char p[160], t[400];
    HFILE f;
    int c, i, k;
    static const struct { int id; const char *h; } rs[] = { { IDC_IRQ, "IRQ" }, { IDC_DMA, "DMA channels" }, { IDC_IO, "I/O ports (trapped by Windows drivers)" }, { IDC_VXD, "Virtual device drivers" } };
    GetWindowsDirectory(p, 120);
    lstrcat(p, "\\DEVICES.TXT");
    f = _lcreat(p, 0);
    if (f == HFILE_ERROR) return;
    wl(f, "Device Manager report");
    wl(f, "=====================");
    cpuname(t);
    wl(f, t);
    perf(NULL, f);
    for (c = 1; c < NCLASS; c++) for (k = i = 0; i < nnodes; i++) if (nodes[i].cls == c) {
        if (!k++) { wl(f, ""); wl(f, classnames[c]); }
        wsprintf(t, "  %s", T(nodes[i].name));
        wl(f, t);
        if (nodes[i].mfr) { wsprintf(t, "    Manufacturer: %s", T(nodes[i].mfr)); wl(f, t); }
        if (nodes[i].loc) { wsprintf(t, "    Location: %s", T(nodes[i].loc)); wl(f, t); }
        if (nodes[i].prob) { problem(nodes + i, t); wtext(f, "    PROBLEM:", t); wl(f, ""); }
        if (nodes[i].res) wtext(f, "    Resources:", T(nodes[i].res));
        if (nodes[i].drv) wtext(f, "    Driver files:", T(nodes[i].drv));
    }
    for (i = 0; i < 4; i++) { wl(f, ""); wl(f, rs[i].h); reslist(NULL, rs[i].id, f); }
    if (GetPrivateProfileInt("DeviceManager", "Debug", 0, "SYSTEM.INI")) { extern char dbgtext[]; wl(f, dbgtext); }
    if (info && GetPrivateProfileInt("DeviceManager", "Debug", 0, "SYSTEM.INI")) {
        char nm[64];
        for (i = 0; i < (int)info->nirq; i++) { wsprintf(t, "  irq %d ok %d opt %d addr %08lX owner %s", info->irq[i].irq, info->irq[i].ok, info->irq[i].opt, info->irq[i].addr, vxd_name(info->irq[i].vxd, nm)); wl(f, t); }
        for (i = 0; i < (int)info->ndma; i++) { wsprintf(t, "  dma %d ok %d addr %08lX owner %s", info->dma[i].chan, info->dma[i].ok, info->dma[i].addr, vxd_name(info->dma[i].vxd, nm)); wl(f, t); }
        for (i = 0; i < nvxds; i++) { wsprintf(t, "  %s order %08lX ddb %08lX ctrl %08lX", vxd_name(i, nm), vxds[i].order, vxds[i].ddb, vxds[i].ctrl); wl(f, t); }
    }
    _lclose(f);
    wsprintf(t, "NOTEPAD.EXE %s", (LPSTR)p);
    WinExec(t, SW_SHOWNORMAL);
}

BOOL FAR PASCAL __export PaneProc(HWND d, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        if (curtab == 0) { ShowWindow(GetDlgItem(d, IDC_LOGO), SW_HIDE); general(d); }
        else if (curtab == 1) {
            htree = GetDlgItem(d, IDC_TREE);
            CheckRadioButton(d, IDC_BYTYPE, IDC_BYCONN, byconn ? IDC_BYCONN : IDC_BYTYPE);
            build();
        } else perf(GetDlgItem(d, IDC_LIST), 0);
        return FALSE;
    case WM_PAINT:
        if (curtab == 0) {                              /* a monitor */
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(d, &ps), m = CreateCompatibleDC(dc);
            HBITMAP o = SelectObject(m, hbm);
            RECT r;
            GetWindowRect(GetDlgItem(d, IDC_LOGO), &r);
            ScreenToClient(d, (POINT FAR *)&r.left);
            ScreenToClient(d, (POINT FAR *)&r.right);
            SetStretchBltMode(dc, COLORONCOLOR);
            StretchBlt(dc, r.left, r.top, r.right - r.left, r.right - r.left, m, 0, 0, 16, 16, SRCAND);
            SelectObject(m, o);
            DeleteDC(m);
            EndPaint(d, &ps);
            return TRUE;
        }
        break;
    case WM_MEASUREITEM: ((MEASUREITEMSTRUCT FAR *)lp)->itemHeight = 17; return TRUE;
    case WM_DRAWITEM: drawitem((DRAWITEMSTRUCT FAR *)lp); return TRUE;
    case WM_VKEYTOITEM: {
        int i = (int)HIWORD(lp);
        if (wp == VK_RIGHT && i < nvis && vis[i].box == 1) { toggle(i); return -2; }
        if (wp == VK_LEFT && i < nvis && vis[i].box == 2) { toggle(i); return -2; }
        if (wp == VK_SPACE) { properties(); return -2; }
        return -1;
    }
    case WM_COMMAND:
        switch (wp) {
        case IDC_BYTYPE: case IDC_BYCONN:
            byconn = wp == IDC_BYCONN;
            build();
            return TRUE;
        case IDC_PROP: properties(); return TRUE;
        case IDC_REPORT: report(); return TRUE;
        case IDC_REFRESH: {
            HCURSOR c = SetCursor(LoadCursor(NULL, IDC_WAIT));
            hw_collect();
            build();
            SetCursor(c);
            return TRUE;
        }
        case IDC_TREE:
            if (HIWORD(lp) == LBN_DBLCLK) properties();
            else if (HIWORD(lp) == LBN_SELCHANGE) {     /* a click on + or - */
                int i = (int)SendMessage(htree, LB_GETCURSEL, 0, 0);
                POINT p;
                GetCursorPos(&p);
                ScreenToClient(htree, &p);
                if (GetKeyState(VK_LBUTTON) & 0x8000 && i >= 0 && vis[i].box) {
                    int x = 4 + vis[i].depth * 18;
                    if (p.x >= x - 14 && p.x < x - 4) toggle(i);
                }
            }
            return TRUE;
        case IDOK: properties(); return TRUE;
        }
        break;
    }
    return FALSE;
}

static void showpane(int i)
{
    RECT r;
    static const int dlg[3] = { DLG_GENERAL, DLG_DEVICES, DLG_PERF };
    if (hpane) DestroyWindow(hpane);
    curtab = i;
    hpane = CreateDialog(hinst, MAKEINTRESOURCE(dlg[i]), hmain, (DLGPROC)PaneProc);
    GetWindowRect(GetDlgItem(hmain, IDC_PANE), &r);
    ScreenToClient(hmain, (POINT FAR *)&r.left);
    SetWindowPos(hpane, HWND_TOP, r.left, r.top, 0, 0, SWP_NOSIZE);
    ShowWindow(hpane, SW_SHOW);
    if (IsWindowVisible(hmain)) SetFocus(i == 1 ? htree : i == 2 ? GetDlgItem(hpane, IDC_LIST) : GetDlgItem(hmain, IDC_TABS));
}

/* keys in a page (a dialog inside the dialog: the dialog manager only knows the outer one) */
static BOOL pagekey(MSG *m)
{
    if (!hpane || m->message < WM_KEYFIRST || m->message > WM_KEYLAST || GetActiveWindow() != hmain) return FALSE;
    if (m->message == WM_KEYDOWN && m->wParam == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendDlgItemMessage(hmain, IDC_TABS, WM_USER, (curtab + (GetKeyState(VK_SHIFT) & 0x8000 ? 2 : 1)) % 3, 0);
        return TRUE;
    }
    if (IsChild(hpane, m->hwnd)) {
        if ((m->message == WM_KEYDOWN || m->message == WM_CHAR) && (m->wParam == VK_RETURN || m->wParam == VK_ESCAPE)) return FALSE;
        if (m->message == WM_KEYDOWN && m->wParam == VK_TAB) {          /* out of the page at its ends */
            HWND f = GetNextDlgTabItem(hpane, GetFocus(), GetKeyState(VK_SHIFT) & 0x8000 ? 1 : 0);
            HWND first = GetNextDlgTabItem(hpane, NULL, FALSE);
            (void)first;
            if (f) { SetFocus(f); return TRUE; }
        }
        return IsDialogMessage(hpane, m);
    }
    if (m->message == WM_SYSCHAR) {                                     /* the page's shortcuts from the frame's buttons */
        MSG c = *m;
        c.hwnd = GetWindow(hpane, GW_CHILD);
        return IsDialogMessage(hpane, &c);
    }
    return FALSE;
}

BOOL FAR PASCAL __export MainProc(HWND d, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER:
        if (hpane && curtab == 1 && GetActiveWindow() == hmain && usb_sig() != usbsig) {
            hw_collect();
            usbsig = usb_sig();
            build();
        }
        return TRUE;
    case WM_INITDIALOG:
        usbsig = usb_sig();
        SetTimer(d, 1, 2000, NULL);
        hmain = d;
        hpane = NULL;
        ShowWindow(GetDlgItem(d, IDC_PANE), SW_HIDE);
        SetWindowPos(GetDlgItem(d, IDC_TABS), HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SendDlgItemMessage(d, IDC_TABS, WM_USER, 1, 0);
        PostMessage(d, WM_USER + 1, 0, 0);
        return TRUE;
    case WM_USER + 1:
        SetFocus(htree);
        return TRUE;
    case WM_COMMAND:
        if (wp == IDC_TABS) { showpane(HIWORD(lp)); return TRUE; }
        if (wp == IDOK && hpane && curtab == 1 && GetFocus() == htree) { properties(); return TRUE; }
        if (wp == IDOK || wp == IDCANCEL) { done = TRUE; return TRUE; }
        break;
    }
    return FALSE;
}

static void run(HWND parent)
{
    HCURSOR c = SetCursor(LoadCursor(NULL, IDC_WAIT));
    WNDCLASS wc;
    if (!GetClassInfo(hinst, "DMTabs", &wc)) {
        _fmemset(&wc, 0, sizeof wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = TabProc;
        wc.cbWndExtra = 4;
        wc.hInstance = hinst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpszClassName = "DMTabs";
        RegisterClass(&wc);
    }
    hbm = LoadBitmap(hinst, MAKEINTRESOURCE(IDB_CLASSES));
    if (!hw_collect()) {
        SetCursor(c);
        MessageBox(parent, "There is not enough memory for Device Manager.", "System", MB_OK | MB_ICONSTOP);
    } else {
        MSG m;
        SetCursor(c);
        done = FALSE;
        if (CreateDialog(hinst, MAKEINTRESOURCE(DLG_MAIN), parent, (DLGPROC)MainProc)) {
            EnableWindow(parent, FALSE);
            ShowWindow(hmain, SW_SHOW);
            SetFocus(htree);
            while (!done && GetMessage(&m, NULL, 0, 0)) {
                if (pagekey(&m) || IsDialogMessage(hmain, &m)) continue;
                TranslateMessage(&m);
                DispatchMessage(&m);
            }
            KillTimer(hmain, 1);
            EnableWindow(parent, TRUE);
            DestroyWindow(hmain);
            SetActiveWindow(parent);
        }
        hpane = NULL;
    }
    hw_free();
    set_free();
    DeleteObject(hbm);
    if (set_changed) {
        set_changed = FALSE;
        if (MessageBox(parent, "The new settings take effect when Windows is restarted.\n\nRestart Windows now?", "System Settings Change", MB_YESNO | MB_ICONQUESTION) == IDYES)
            ExitWindows(EW_RESTARTWINDOWS, 0);
    }
}

LONG FAR PASCAL __loadds __export CPlApplet(HWND hcpl, UINT msg, LPARAM l1, LPARAM l2)
{
    (void)l1;
    switch (msg) {
    case CPL_INIT: return 1;
    case CPL_GETCOUNT: return 1;
    case CPL_INQUIRE: {
        CPLINFO FAR *ci = (CPLINFO FAR *)l2;
        ci->idIcon = ID_ICON;
        ci->idName = IDS_NAME;
        ci->idInfo = IDS_INFO;
        ci->lData = 0;
        return 0;
    }
    case CPL_DBLCLK:
        run(hcpl);
        return 0;
    }
    return 0;
}

int FAR PASCAL LibMain(HINSTANCE h, WORD ds, WORD heap, LPSTR cmd)
{
    (void)ds; (void)heap; (void)cmd;
    hinst = h;
    return 1;
}
