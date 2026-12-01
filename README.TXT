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
Not done: changing a driver's settings itself (it starts Windows Setup, Network Setup or
Control Panel), refreshing by itself when a USB device comes or goes.
