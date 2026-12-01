/* devmgr.c - DEVMGR.386: what the System control panel (DEVMGR.CPL) needs from ring 0.

   Initialized right after VMM, it hooks the services through which VxDs claim IRQs
   (VPICD_Virtualize_IRQ), DMA channels (VDMAD_Virtualize_Channel) and I/O ports
   (Install_IO_Handler, Install_Mult_IO_Handlers) and notes every call with the procedure the
   VxD gave (the caller is often initialization code, gone afterwards). The owner is the VxD
   whose block that procedure lies in: VMM loads a VxD's locked code as one block, with its
   control procedure and its DDB in it, so it is the VxD whose control procedure and DDB
   enclose the address, or else the one nearest to it. */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
#include "devmgr.h"

struct ddb {
    struct ddb *next;
    u16 sdk, id;
    u8 vmaj, vmin;
    u16 flags;
    char name[8];
    u32 order, ctrl, v86, pm, v86csip, pmcsip, ref, svc, nsvc;
};
extern struct ddb dm_ddb;
extern u32 __cdecl vpicd_status(u32 irq);
extern u32 __cdecl pci_read(u32 a);
extern u32 __cdecl has_cpuid(void);
extern void __cdecl cpu_id(u32 leaf, u32 *out);

static struct dmirq irqs[DM_IRQ];
static struct dmdma dmas[DM_DMA];
static struct dmio ios[DM_IO];
static u32 nirq, ndma, nio;

static void mset(void *d, int c, u32 n) { u8 *p = d; while (n--) *p++ = (u8)c; }
static void mcpy(void *d, const void *s, u32 n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; }

void __cdecl dm_crit_init(void)
{
    /* the loader does not zero the data of a VxD when Windows is started again */
    nirq = ndma = nio = 0;
    mset(irqs, 0, sizeof(irqs));
    mset(dmas, 0, sizeof(dmas));
    mset(ios, 0, sizeof(ios));
}

/* EDI -> VID: IRQ number (word), options (word), procedures */
void __cdecl dm_irq(u16 *vid, u32 addr, u32 flags)
{
    u32 proc = *(u32 *)(vid + 2);
    struct dmirq *r;
    if (nirq >= DM_IRQ) return;
    r = &irqs[nirq++];
    r->irq = (u8)vid[0];
    r->opt = (u8)vid[1];
    r->ok = (u8)!(flags & 1);
    r->vxd = DM_NOVXD;
    r->addr = proc ? proc : addr;
}

void __cdecl dm_dma(u32 chan, u32 addr, u32 flags)
{
    struct dmdma *r;
    if (ndma >= DM_DMA) return;
    r = &dmas[ndma++];
    r->chan = (u8)chan;
    r->ok = (u8)!(flags & 1);
    r->vxd = DM_NOVXD;
    r->addr = addr;
}

void __cdecl dm_io(u32 port, u32 addr, u32 flags)
{
    u32 i;
    struct dmio *r;
    for (i = 0; i < nio; i++) if (ios[i].port == (u16)port && ios[i].addr == addr) return;
    if (nio >= DM_IO) return;
    r = &ios[nio++];
    r->port = (u16)port;
    r->ok = (u8)!(flags & 1);
    r->vxd = DM_NOVXD;
    r->addr = addr;
}

#define MAXVXD 120
static u32 lo[MAXVXD], hi[MAXVXD];
static u32 nbase;

/* the devices after this one in VMM's list (VMM itself, in front of it, is entry 0) */
static void bases(void)
{
    struct ddb *d;
    nbase = 1;
    lo[0] = hi[0] = 0;
    for (d = &dm_ddb; d && nbase < MAXVXD; d = d->next) {
        u32 a = (u32)d, c = d->ctrl ? d->ctrl : a;
        lo[nbase] = a < c ? a : c;
        hi[nbase] = a < c ? c : a;
        nbase++;
    }
}

static u8 owner(u32 addr)
{
    u32 i, best = 0xFFFFFFFFUL, bi = DM_NOVXD, d;
    for (i = 1; i < nbase; i++) {
        d = addr < lo[i] ? lo[i] - addr : addr > hi[i] ? addr - hi[i] : 0;
        /* inside two: the smaller block */
        if (d < best || (!d && !best && hi[i] - lo[i] < hi[bi] - lo[bi])) { best = d; bi = i; }
    }
    return (u8)(best < 0x8000UL ? bi : DM_NOVXD);
}

static void getinfo(struct dminfo *o)
{
    u32 i;
    bases();
    mset(o, 0, sizeof(*o));
    o->ver = 0x0100;
    o->size = sizeof(*o);
    o->nirq = (u16)nirq;
    o->ndma = (u16)ndma;
    o->nio = (u16)nio;
    o->nvxd = (u16)nbase;
    for (i = 0; i < 16; i++) o->irqstat[i] = vpicd_status(i);
    mcpy(o->irq, irqs, sizeof(irqs));
    mcpy(o->dma, dmas, sizeof(dmas));
    mcpy(o->io, ios, sizeof(ios));
    for (i = 0; i < nirq; i++) o->irq[i].vxd = owner(irqs[i].addr);
    for (i = 0; i < ndma; i++) o->dma[i].vxd = owner(dmas[i].addr);
    for (i = 0; i < nio; i++) o->io[i].vxd = owner(ios[i].addr);
}

static u32 getvxds(struct dmvxd *o, u32 max)
{
    struct ddb *d;
    u32 n = 0;
    if (n < max) {
        mset(o, 0, sizeof(*o));
        mcpy(o->name, "VMM     ", 8);
        o->id = 1;
        n++;
    }
    for (d = &dm_ddb; d && n < max && n < MAXVXD; d = d->next, n++) {
        mcpy(o[n].name, d->name, 8);
        o[n].id = d->id;
        o[n].vmaj = d->vmaj;
        o[n].vmin = d->vmin;
        o[n].ddb = (u32)d;
        o[n].ctrl = d->ctrl;
        o[n].order = d->order;
    }
    return n;
}

static void getcpu(struct dmcpu *o)
{
    u32 r[4], i;
    mset(o, 0, sizeof(*o));
    if (!has_cpuid()) return;
    o->cpuid = 1;
    cpu_id(0, r);
    mcpy(o->vendor, &r[1], 4);
    mcpy(o->vendor + 4, &r[3], 4);
    mcpy(o->vendor + 8, &r[2], 4);
    if (!r[0]) return;
    cpu_id(1, r);
    o->sig = r[0];
    o->feat = r[3];
    cpu_id(0x80000000UL, r);
    if (r[0] >= 0x80000004UL && r[0] < 0x90000000UL)
        for (i = 0; i < 3; i++) {
            cpu_id(0x80000002UL + i, r);
            mcpy(o->brand + i * 16, r, 16);
        }
}

/* client registers: +4 ESI(0: EDI), +10h EBX, +14h EDX, +18h ECX, +1Ch EAX, +2Ch EFLAGS */
void __cdecl dm_api(u32 *client, u32 lin)
{
    u32 *ebx = client + 4, *edx = client + 5, *ecx = client + 6, *eax = client + 7, *efl = client + 11;
    u32 n = *ecx & 0xFFFF;
    *efl &= ~1UL;
    switch (*eax & 0xFFFF) {
    case 0:
        *eax = (*eax & 0xFFFF0000UL) | 0x0100;
        return;
    case 1:
        if (lin == 0xFFFFFFFFUL || n < sizeof(struct dminfo)) break;
        getinfo((struct dminfo *)lin);
        *eax = (*eax & 0xFFFF0000UL) | sizeof(struct dminfo);
        return;
    case 2:
        if (lin == 0xFFFFFFFFUL) break;
        *eax = (*eax & 0xFFFF0000UL) | getvxds((struct dmvxd *)lin, n / sizeof(struct dmvxd));
        return;
    case 3:
        *edx = pci_read(*ebx & 0x80FFFFFCUL);
        return;
    case 4:
        if (lin == 0xFFFFFFFFUL || n < sizeof(struct dmcpu)) break;
        getcpu((struct dmcpu *)lin);
        return;
    }
    *efl |= 1;
}
