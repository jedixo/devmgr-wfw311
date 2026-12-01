/* dm.h - DEVMGR.CPL: the hardware tree, between dmhw.c (collects it) and dmcpl.c (shows it) */
#ifndef DM_H
#define DM_H
#include <windows.h>
#include "devmgr.h"

/* device classes = icons of CLASSES.BMP, in this order */
enum { C_COMPUTER, C_CDROM, C_DISK, C_DISPLAY, C_FLOPPY, C_FDC, C_HDC, C_KEYBOARD, C_MOUSE, C_NET,
       C_OTHER, C_PORTS, C_SOUND, C_SYSTEM, C_USB, C_HID, NCLASS };

/* problems (0: none) */
enum { P_NONE, P_NODRIVER, P_NOTLOADED, P_IRQREFUSED, P_CONFLICT, P_REALMODE, P_NOTPRESENT };

typedef struct {
    BYTE cls, prob, bus, nirq;      /* bus: 0 system board, 1 PCI, 2 USB (under parent) */
    BYTE irq[2], share, open;       /* share: PCI, can share its IRQ */
    int  parent;                    /* index of the device it is plugged into, -1 */
    WORD name, mfr, loc, drv, res, note;    /* texts in the pool (0: none) */
    DWORD pci;                      /* PCI: 80000000h | bus << 16 | dev << 11 | fn << 8 */
} NODE;

#define MAXNODE 160
extern NODE FAR *nodes;
extern int nnodes;
extern struct dminfo FAR *info;     /* NULL: DEVMGR.386 is not loaded */
extern struct dmvxd FAR *vxds;
extern int nvxds;
extern HINSTANCE hinst;

LPSTR T(WORD off);                  /* a text of the pool */
BOOL hw_collect(void);
void hw_free(void);
LPSTR vxd_name(int i, LPSTR buf);   /* the VxD's name and what it is */
int vxd_find(LPCSTR name);          /* index in vxds, -1 */
BOOL dm_cpu(struct dmcpu FAR *c);
DWORD total_ram_kb(void);
int drive_line(int drive, LPSTR out);   /* Performance: how a drive is served; 0: no such drive */
void irq_users(int irq, LPSTR out, int n);
extern const char *classnames[NCLASS];
DWORD usb_sig(void);                /* changes when a USB device comes or goes */

/* dmset.c: settings of a device */
enum { SK_VALUE, SK_DRIVER, SK_MODE };
typedef struct {
    char label[44], file[40], sec[40], key[24], cur[24], val[24], choices[420];
    BYTE kind;
} SETTING;
#define MAXSET 8
extern SETTING FAR *sets;
extern int nsets;
extern BOOL set_changed;
void set_list(NODE FAR *n);
BOOL set_apply(void);
void set_free(void);
#endif
