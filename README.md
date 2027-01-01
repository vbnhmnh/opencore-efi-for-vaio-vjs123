# OpenCore EFI for VAIO SX 12 (VJS123)

OpenCore 1.0.8 EFI for the VAIO SX12 (VJS123C11N, Ice Lake), running **macOS Sonoma 14.8.10** alongside Windows.

> **Tóm tắt tiếng Việt:** Bộ EFI chạy macOS Sonoma song song Windows trên VAIO SX12 (VJS123). Trước khi dùng, bạn **phải tạo SMBIOS riêng** và chỉnh BIOS theo mục *Installation*. Đừng xoá `ReservedMemory` trong config: thiếu nó, dữ liệu có thể bị ghi hỏng.

<img src="images/about-this-mac.png" width="300" alt="About This Mac showing VAIO SX12, 2021, Core i7, Iris Plus Graphics, 16 GB, macOS Sonoma 14.8.10; serial number covered">

*Edited picture; laptop photo © VAIO Corporation.*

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
| Graphics acceleration (Metal 3), HiDPI | ✅ |
| Wi-Fi, iMessage | ✅ |
| Bluetooth | ✅ |
| LAN | ✅ |
| Speakers, microphone, camera, headphones | ✅ |
| Keyboard, touchpad, brightness keys | ✅ |
| USB ports, SD card reader | ✅ |
| Battery status, sleep and wake | ✅ |
| HDMI port | ❌ Not supported by the macOS Ice Lake graphics driver |
| USB-C display, up to 4K 60 Hz | ✅ No sound over the display; it can go black for 5–10 seconds after waking or closing the lid |
| VGA | Not tested |
| AirDrop | ❌ |
| Fingerprint reader | ❌ |

## Installation

1. **Back up** your data and the EFI partition, and keep a bootable USB copy.
2. **Generate your own SMBIOS** for `MacBookPro16,2` with [GenSMBIOS](https://github.com/corpnewt/GenSMBIOS). Put the serial, MLB, UUID and ROM in `PlatformInfo > Generic`; the values here are placeholders.
3. **BIOS:** turn off Secure Boot, network (PXE) boot and *Intel Virtualization Technology* (Wi-Fi disappeared with VT-d on).
4. Copy the contents of `EFI/` to the EFI partition or a FAT32 USB drive, including the hidden `.contentVisibility` files. Do not overwrite the `Microsoft` folder.
5. Optional, in macOS:
   - `sudo sh display/install-hidpi.sh` adds HiDPI sizes; restart afterwards.
   - `sudo sh bluetooth/restart-on-wake.sh` makes Bluetooth devices reconnect faster after sleep.

   Add `undo` to either command to remove it.

The boot picker waits for a choice. Press the space bar to show Recovery and Reset NVRAM.

## Keep these settings

| Setting | Why |
|---|---|
| `UEFI > ReservedMemory` (`0x3000–0x9EFFF`) | **Prevents random data corruption.** Measured on one machine; compare with your own memory map |
| Booter quirks | Prevent a hang at `EXITBS:START` |
| `SSDT-RHUB`, `SSDT-RHUB-TXHC` | USB ports |
| `SSDT-TPDX`, `-vi2c-force-polling` | Touchpad |
| `SSDT-BATT` and the `_BIF` patch | Battery status |
| `SSDT-BRT` and the `_Q8E`, `_Q8F`, `_Q94` patches | Brightness keys |
| `SSDT-GPRW` and the `GPRW` patch | Stops the machine from waking at once. USB devices cannot wake it |
| `-noDC9`, `ps2kbdonly=1`, `SSDT-PS2K` | Sleep, and the keyboard after waking |
| `AAPL,ig-platform-id` `0200518A` | Picture after waking |
| `AAPL,GfxYTile` `01000000` | Stops HiDPI flicker |
| `ICLTypeCHPD.kext` | USB-C display, including sleep with it connected |
| `No-hda-gfx` on the audio device | Prevents a crash when a USB-C DisplayPort monitor is connected |
| NVRAM `bluetoothExternalDongleFailed`, `bluetoothInternalControllerInfo` | Bluetooth |

## Notes

- **Use macOS Sonoma 14.4 or a later 14.x.** The Wi-Fi kext is built for those versions only.
- `AirportItlwm` is the [DexterSLamb build](https://github.com/DexterSLamb/itlwm/releases/tag/v2.3.0), needed for iMessage over Wi-Fi.
- `IntelBTPatcher` and `IntelBluetoothFirmware` are the [lshbluesky builds](https://github.com/lshbluesky/IntelBluetoothFirmware/releases/tag/v2.5.3), needed for Bluetooth LE mice. Shut down fully after changing them.
- `ICLTypeCHPD` is a small Lilu plugin written for this laptop and tested on 14.8.10 only. Its source is in `display/ICLTypeCHPD`; the boot argument `-iclhpdoff` turns it off. To build it, run `build.sh` with the paths to Lilu's `Contents/Resources` and [MacKernelSDK](https://github.com/acidanthera/MacKernelSDK).
- If `Fn`+`F5`/`F6` stops working after waking, press and release `Fn` once. Seen once, after a long sleep with the lid closed; the cause is not known.
- The scripts in `tools/` rebuild the custom SSDTs from your own `DSDT.aml` and stop if the firmware differs.

## Credits

[Picker images and fonts (OcBinaryData), OpenCore, Lilu, VirtualSMC, WhateverGreen, AppleALC, RestrictEvents, VoodooPS2, BrcmPatchRAM](https://github.com/acidanthera) by acidanthera · [VoodooI2C](https://github.com/VoodooI2C/VoodooI2C) · [AirportItlwm and IntelBluetoothFirmware](https://github.com/OpenIntelWireless) by OpenIntelWireless, link quality fix by [DexterSLamb](https://github.com/DexterSLamb/itlwm), Bluetooth LE fix and newer firmware by [lshbluesky](https://github.com/lshbluesky/IntelBluetoothFirmware) and contributors · [RealtekRTL8111](https://github.com/Mieze/RTL8111_driver_for_OS_X) by Mieze · [RealtekCardReader and RealtekCardReaderFriend](https://github.com/0xFireWolf/RealtekCardReader) by 0xFireWolf · [Ice Lake notes](https://github.com/m0d16l14n1/icelake-hackintosh) by m0d16l14n1

The kexts and OpenCore remain under their authors' licenses. This is a personal setup shared as is, with no warranty. You can lose data; back up first.
