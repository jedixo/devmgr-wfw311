/* windrv.h - the part of the WINDRV drivers' interface (WINUSB / USB.386, WINDISK, WINAUDIO:
   INT 2Fh AX=1684h with the device ID, PM API) that Device Manager uses: numbers and record
   layouts, written down for this program. */
#ifndef WINDRV_H
#define WINDRV_H

#define VXD_DISK   0x3D33
#define VXD_USB    0x3D34
#define VXD_AUDIO  0x3D35

#define REQ_USBTREE  0x0010     /* array of usbrec */
#define REQ_DISKS    0x0020     /* array of diskrec */
#define REQ_SOUND    0x0050     /* array of soundrec */

#pragma pack(push, 1)
struct drvreq {                 /* 32 bytes; its data follows at +64 */
    unsigned short fn, status;
    unsigned long  arg[3];
    unsigned long  size;        /* room for data */
    unsigned long  got;         /* bytes of data */
    unsigned long  buf;         /* real-mode address of the data */
    unsigned long  rsv;
};

struct usbrec {                 /* 156 bytes */
    unsigned char  type;        /* 1 controller, 2 device, 3 empty port */
    unsigned char  depth, speed, port;
    unsigned short id, parent, vid, pid, bcd, usb;
    unsigned char  cls, sub, proto, addr;
    unsigned char  nports, driver, hctype, config;
    unsigned short mamp, nif;
    unsigned long  status, errors, xfers;
    unsigned long  pci;         /* controllers: bus << 8 | device << 3 | function */
    unsigned long  mmio;
    unsigned char  irq, luns, slot, rsv;
    char           letters[8], manuf[32], product[40], serial[24];
};
#define USB_HC      1
#define USB_DEV     2
enum { UD_NONE, UD_HUB, UD_KBD, UD_MOUSE, UD_BOT, UD_UAS, UD_HIDOTHER, UD_AUDIO, UD_MIDI, UD_TABLET, UD_VIDEO };

struct diskrec {                /* 106 bytes */
    unsigned char  index, kind, present, shared;
    unsigned long  sectors_lo, sectors_hi, ssize, key, reads, writes, errors;
    char           model[41], serial[21], letters[10];
    unsigned short usbdev;
};

struct soundrec {               /* 64 bytes */
    unsigned char  id, type, caps, insrcs;
    unsigned long  rate;
    unsigned short vid, pid;
    unsigned char  insrc, hwvol, gone, rsv;
    char           name[48];
};
#pragma pack(pop)
#endif
