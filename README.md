# OpenCore EFI for VAIO VJS123

OpenCore 1.0.8 (DEBUG build) EFI for the VAIO VJS123C11N (Ice Lake), dual-booting **macOS Sonoma 14.8.10** and Windows.

> **Tóm tắt tiếng Việt:** Bộ EFI chạy macOS Sonoma song song Windows trên VAIO VJS123. Trước khi dùng, bạn **phải tạo SMBIOS riêng** (xem mục *Before you use it*). Phần quan trọng nhất là `ReservedMemory`: thiếu nó, máy ghi hỏng dữ liệu một cách ngẫu nhiên và cài macOS sẽ lỗi.

<img src="images/about-this-mac.png" width="300" alt="About This Mac showing VAIO SX12, 2021, Core i7, Iris Plus Graphics, 16 GB, macOS Sonoma 14.8.10; serial number covered">

*Edited picture: the VAIO photo (© VAIO Corporation) was added and the serial number covered. The name is a local setting; macOS itself still shows a MacBook Pro picture.*

## Hardware

| Part | Model |
|---|---|
| CPU / GPU | Core i7-1065G7, Iris Plus (8086:8A52) |
| RAM | 16 GB LPDDR4X, soldered |
| SSD | Hikvision E100N 512 GB, M.2 SATA |
| Wi-Fi / Bluetooth | Intel AX200 |
| LAN | Realtek RTL8168 (rev 15) |
| Audio | Realtek ALC255, layout-id 3 |
| Touchpad | ELAN0902, I2C |
| Screen | BOE 12.5", 1920×1080 |
| SMBIOS | MacBookPro16,2 |

## Status

| Feature | State |
|---|---|
| Graphics acceleration, brightness device | Detected, Metal 3 |
| Wi-Fi | Works, also after sleep (patched AirportItlwm, Sonoma 14.4+ build) |
| iMessage | Works over Wi-Fi with your own SMBIOS |
| Bluetooth | Works with a Logitech MX Anywhere 3, also after sleep with the helper in `bluetooth/`; Bluetooth headphones work |
| Touchpad, keyboard, all USB ports | Work, also after sleep |
| Brightness keys (F5/F6) | Work |
| Battery percentage and charging | Works |
| HiDPI | Works, see `display/` |
| Speakers, microphone, camera, wired headphones | Work |
| LAN | Works at 1 Gbps; not tested after sleep. A poor cable that still gave 100 Mbps in Windows got no link in macOS |
| Sleep / wake | Works from the menu, when idle and by closing the lid, on AC power and on battery |
| SD card reader (10ec:522a) | Works: hot-plug, reading (45-50 MB/s), writing and sleep |
| External display | Not tested |
| Fingerprint reader | Does not work |
| AirDrop | Did not work in our test; macOS shows no `awdl0` interface |

## Before you use it

1. **Generate your own SMBIOS.** The serial, MLB, UUID and ROM in `config.plist` are placeholders. Create values for `MacBookPro16,2` with [GenSMBIOS](https://github.com/corpnewt/GenSMBIOS) and put them in `PlatformInfo > Generic`.
2. **BIOS:** Secure Boot off, network (PXE) boot off, *Intel Virtualization Technology* disabled. With VT-d on, this config made Wi-Fi disappear.
3. Check that your firmware memory map matches before relying on `ReservedMemory`. It was measured on one machine.
4. Keep a bootable USB copy, and back up the EFI partition before changing it.
5. Stay on Sonoma. The Wi-Fi kext here is built for it.

The boot picker is graphical and waits for a choice (`Timeout` = 0). Press the space bar to show Recovery and Reset NVRAM. To see the boot log, add `-v` to `boot-args`. Keep `-vi2c-force-polling`: the touchpad needs it.

## Fixes specific to this machine

### Random data corruption: `UEFI > ReservedMemory`
Data that devices (SSD and USB) wrote into some RAM pages below 1 MB came back as zeros, while the CPU could use the same pages normally. Memtest86+ found nothing, but the macOS installer failed and file checksums changed on every read. Reserving `0x3000–0x9EFFF` (624 KB) fixed it: 6 of 6 read rounds had errors before, 0 of 6 after.

Likely cause, not proven: three PCIe root ports report an empty prefetch window at address 0, so they may claim device writes to that range.

### Hang at `EXITBS:START`: Booter quirks
`SetupVirtualMap` and `EnableWriteUnprotector` on; `RebuildAppleMemoryMap` and `SyncRuntimePermissions` off.

### USB ports without devices: `SSDT-RHUB`, `SSDT-RHUB-TXHC`
Hide the firmware's USB root hub descriptions from macOS so it finds the ports itself.

### Touchpad: `SSDT-TPDX`
Two problems at once. The firmware leaves out the I2C address unless it sees Windows 8 or later, and macOS does not run the table-level statement that marks the touchpad as present. The table adds a macOS-only copy of the device with both conditions fixed.

### Battery: `SSDT-BATT` and the `_BIF` to `XBIF` patch
The firmware's `_BIF` uses a 16-bit embedded controller access that macOS rejects, so the battery looked absent. The replacement reads the capacity values directly and skips the serial number. Other systems still get the original method.

### Brightness keys: `SSDT-BRT` and the `_Q8E`, `_Q8F`, `_Q94` renames
The firmware handles the brightness key events only when the system reports itself as Windows 8 or newer, so macOS never got them. On macOS the replacement methods send the events to VoodooPS2Keyboard as brightness down/up. Other systems still get the original methods.

### Bluetooth: two NVRAM values
BlueToolFixup 2.7 and later needs `bluetoothExternalDongleFailed` and `bluetoothInternalControllerInfo`.

### Bluetooth mouse: newer Intel kexts and a wake helper
With the official IntelBluetoothFirmware 2.4.0, a Logitech MX Anywhere 3 would not pair. This EFI uses `IntelBTPatcher` and `IntelBluetoothFirmware` 2.5.3 from the [lshbluesky fork](https://github.com/lshbluesky/IntelBluetoothFirmware/releases/tag/v2.5.3).

- The patcher alone made pairing possible, but the link dropped 12 times before it held, and the mouse did not come back after sleep.
- With the newer AX200 firmware as well, it connected on the first try. We unplugged a 2.4 GHz USB receiver at the same time, so we cannot say which of the two helped. The firmware file inside the kext is identical to the one in linux-firmware.
- Shut down fully after changing the firmware kext. A restart can leave the old firmware running.
- We skipped 2.5.4 because it adds USB idle suspend, which we have not tested with sleep on this machine.

After waking, macOS drops the Bluetooth USB device and `bluetoothd` can hold on to the dead one until it aborts, about 40 to 100 seconds later. `sudo sh bluetooth/restart-on-wake.sh` installs a small background job that restarts `bluetoothd` after each wake; the mouse then came back in 8 seconds. All Bluetooth devices reconnect at that moment. `undo` removes it.

### Flicker in HiDPI: `AAPL,GfxYTile`
Moving the pointer in a HiDPI size caused `Display Pipe Underrun` errors. Setting this iGPU property to `01000000` stopped them in our test.

### Sleep: four separate problems
1. **Woke up at once.** USB, LAN, audio and Wi-Fi share wake event `0x6D`. `SSDT-GPRW` and the `GPRW` to `XPRW` patch stop that event from waking macOS, so USB keyboards and mice cannot wake it either.
2. **Panic `Cannot allow DC9 without disallowing DC6`.** Fixed with the boot argument `-noDC9` ([same CPU, same panic](https://github.com/acidanthera/bugtracker/issues/1207)).
3. **Black screen after waking, `Timeout waiting for HPD` in the log.** Fixed by using `AAPL,ig-platform-id` `0200518A` (0x8A510002) instead of the default 0x8A520000.
4. **Keyboard died a few seconds after waking.** Fixed with `ps2kbdonly=1`. Likely cause, not proven: the touchpad is also wired to the PS/2 controller, and its unread data blocks the keyboard. `SSDT-PS2K` also makes the keyboard driver wait 500 ms on wake; it did not fix this alone and may not be needed.

### iMessage: patched `AirportItlwm`
On macOS 14.4 and newer, the official AirportItlwm 2.3.0 leaves the Wi-Fi link quality at -2. Apple push then refuses to use Wi-Fi, and iMessage keeps spinning while it registers. This EFI uses the [2.3.0 build from DexterSLamb](https://github.com/DexterSLamb/itlwm/releases/tag/v2.3.0) (`51543d6`), which reports the link quality. The change is proposed in [itlwm PR 1056](https://github.com/OpenIntelWireless/itlwm/pull/1056) and was not merged when this was written. To check yours, use the name of your Wi-Fi interface:

```
echo "show State:/Network/Interface/en1/LinkQuality" | scutil
```

### TRIM
macOS leaves TRIM off for this SATA SSD. We turned it on with `sudo trimforce enable`, after a backup. It is a macOS setting, not part of this EFI, and Apple gives no guarantee for third-party SSDs.

## Folders

- `EFI/` – copy to the EFI partition or a FAT32 USB drive. Include the hidden `.contentVisibility` files; without the one in `EFI/OC`, OpenCore lists itself in the picker as "NO NAME"
- `bluetooth/` – optional macOS helper that restarts Bluetooth after waking
- `display/` – HiDPI sizes for the built-in panel: `sudo sh display/install-hidpi.sh`, then restart (`undo` removes it)
- `tools/` – scripts that check your own `DSDT.aml` and rebuild `SSDT-TPDX`, `SSDT-BATT`, `SSDT-GPRW`, `SSDT-PS2K` and `SSDT-BRT`; they stop if the firmware differs

## Credits

[Picker images and fonts (OcBinaryData), OpenCore, Lilu, VirtualSMC, WhateverGreen, AppleALC, RestrictEvents, VoodooPS2, BrcmPatchRAM](https://github.com/acidanthera) by acidanthera · [VoodooI2C](https://github.com/VoodooI2C/VoodooI2C) · [AirportItlwm and IntelBluetoothFirmware](https://github.com/OpenIntelWireless) by OpenIntelWireless, link quality fix by [DexterSLamb](https://github.com/DexterSLamb/itlwm), Bluetooth LE fix and newer firmware by [lshbluesky](https://github.com/lshbluesky/IntelBluetoothFirmware) and contributors · [RealtekRTL8111](https://github.com/Mieze/RTL8111_driver_for_OS_X) by Mieze · [RealtekCardReader and RealtekCardReaderFriend](https://github.com/0xFireWolf/RealtekCardReader) by 0xFireWolf · [Ice Lake notes](https://github.com/m0d16l14n1/icelake-hackintosh) by m0d16l14n1

The kexts and OpenCore remain under their authors' licenses. This is a personal setup shared as is, with no warranty. You can lose data; back up first.
