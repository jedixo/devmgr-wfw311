# Device Manager for Windows for Workgroups 3.11

The "System" control panel of Windows 95/98, with its Device Manager, for Windows for Workgroups 3.11.

- **Device Manager:** devices by type or by connection, with status, driver files and their versions, and resources. Devices without a driver are marked. PCI names come from the [PCI ID database](https://pci-ids.ucw.cz/).
- **Resources:** IRQs, DMA channels, I/O ports and loaded VxDs. `DEVMGR.386` starts right after VMM and notes which VxD claims what, so the owners are not guessed.
- **General and Performance:** version, processor, memory, system resources, and how each drive is served.
- **Save report** writes everything to `WINDOWS\DEVICES.TXT`.

## Installing

1. Copy `bin\DEVMGR.386`, `bin\DEVMGR.CPL` and `bin\PCIIDS.DAT` to `WINDOWS\SYSTEM`.
2. Add `device=devmgr.386` to `[386Enh]` in `SYSTEM.INI`, and restart Windows.

USB devices are listed when [USB.386](https://github.com/jedixo/usb-wfw311) is loaded, disks with [WINDISK](https://github.com/ages2001/WINDISK), and drives with [FAT32.386](https://github.com/jedixo/fat32-wfw311). None of them is required.

## Limits

- To change a driver it opens Windows Setup, Network Setup or Control Panel.
- The list is refreshed with the Refresh button.
- Plug and Play resources cannot be changed while Windows runs.
- Tested in QEMU only.

## Building

`build.sh`, in Git Bash on Windows, with Open Watcom v2 (`WATCOM_DIR`, default `C:\WATCOM`), NASM, Python 3 and Pillow.

## License

MIT, except `pci.ids` and `PCIIDS.DAT` made from it: copyright Martin Mares and Albert Pool, used under the 3-clause BSD license (see the head of `pci.ids`).
