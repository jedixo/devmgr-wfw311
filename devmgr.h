/* devmgr.h - what DEVMGR.386 and DEVMGR.CPL share.

   PM API of DEVMGR.386 (INT 2Fh AX=1684h, BX=3F36h). AX = function:
     0  AX = version (0100h)
     1  ES:DI = struct dminfo, CX = its size: AX = bytes; carry: error
     2  ES:DI = struct dmvxd[], CX = size: AX = entries
     3  EBX = PCI configuration address (80000000h | bus << 16 | dev << 11 | fn << 8 | reg):
        EDX = the register
     4  ES:DI = struct dmcpu */
#ifndef DEVMGR_H
#define DEVMGR_H

#pragma pack(push, 1)
#define DM_IRQ 32
#define DM_DMA 16
#define DM_IO 320
#define DM_NOVXD 0xFF

struct dmirq {                  /* a VPICD_Virtualize_IRQ call */
    unsigned char  irq, vxd;    /* vxd: index of the caller in the dmvxd array, DM_NOVXD unknown */
    unsigned char  ok, opt;     /* opt bit 1: can share */
    unsigned long  addr;
};
struct dmdma { unsigned char chan, vxd, ok, rsv; unsigned long addr; };
struct dmio { unsigned short port; unsigned char vxd, ok; unsigned long addr; };
struct dminfo {
    unsigned short ver, size;
    unsigned short nirq, ndma, nio, nvxd;
    unsigned long  irqstat[16]; /* bit 31: virtualized by a VxD */
    struct dmirq   irq[DM_IRQ];
    struct dmdma   dma[DM_DMA];
    struct dmio    io[DM_IO];
};
struct dmvxd {                  /* a loaded VxD, in initialization order (0 = VMM) */
    char           name[8];
    unsigned short id;
    unsigned char  vmaj, vmin;
    unsigned long  ddb, ctrl, order;
};
struct dmcpu {
    char           vendor[16];
    char           brand[52];
    unsigned long  sig, feat;
    unsigned char  cpuid, rsv[3];
};
#pragma pack(pop)
#endif
