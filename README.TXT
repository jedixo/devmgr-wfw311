Device Manager for Windows for Workgroups 3.11
=============================================

DEVMGR.CPL is the "System" control panel of Windows 95/98 (General, Device Manager,
Performance); DEVMGR.386 (device=devmgr.386) gives it what only ring 0 has.

  devmgr.c, dment.asm  DEVMGR.386 (device 3F36h): initialized right after VMM, it notes the
                       IRQs, DMA channels and I/O ports every VxD claims and finds the owner
                       by the procedure given; loaded VxDs; PCI configuration space; CPUID
  devmgr.h             its PM API and structures
  dmhw.c               collects the hardware: PCI (names from PCIIDS.DAT), USB (USB.386),
                       disks (WINDISK), drives (FAT32.386), sound (WINAUDIO), network
                       (PROTOCOL.INI), the PC's own devices, SYSTEM.INI
  dmcpl.c, dmcpl.rc    the panel; tabs, tree and page keyboard are its own (Windows 3.1 has none)
  mkpciids.py          pci.ids (pci-ids.ucw.cz, BSD or GPL) -> PCIIDS.DAT
  dmicons.py           the icons

"Save report" writes WINDOWS\DEVICES.TXT. SYSTEM.INI [DeviceManager] Debug=1 adds the
addresses and load order of all VxDs to it.

Settings (dmset.c): the Settings page of a device's properties changes SYSTEM.INI and
PROTOCOL.INI: network adapter IRQ, I/O port and memory (choices from NETWORK.INF), the
VBESVGA screen size and colors, COM port IRQ and FIFO, and drivers on or off (network, USB,
sound, floppy). A driver is turned off by putting ";dm " in front of its SYSTEM.INI line. The
first change of a session saves SYSTEM.DM and PROTOCOL.DM in the Windows directory. Changes
need a restart of Windows; the panel offers one. If Windows no longer starts, copy SYSTEM.DM
over SYSTEM.INI (and PROTOCOL.DM over PROTOCOL.INI) at the MS-DOS prompt.

The list refreshes by itself when a USB device comes or goes.
