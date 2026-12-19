# YoungJu Tracker V0.1

Board target: `senotracker_1_0_0/nrf52840`.

This configuration is for the **ProMicro/SuperMini nRF52840 clone** with an
ICM-45686 on I2C. It is not the MDBT50Q-ATMS board or a genuine nice!nano.
The starting firmware is SlimeVR upstream `cbfff16ebed1659d4c0e9f361ded0030fb66855a`.
The ESB protocol and packet format are unchanged from that upstream revision;
use a matching current receiver, not the old 2025 receiver compatibility patch.

## Wiring

| Signal | nRF52840 pin | Configuration |
| --- | --- | --- |
| ICM-45686 SDA | P0.06 | I2C0 TWIM, external 4.7 kohm pull-up |
| ICM-45686 SCL | P0.08 | 400 kHz, external 4.7 kohm pull-up |
| ICM-45686 INT1 | P0.17 | Active low |
| ICM-45686 CLKIN / LSCO | **P1.00** | PWM1 channel 0, 32.000 kHz, 50% duty |
| Built-in status LED | P0.15 | PWM0 channel 0, active high |
| IMU supply | VCC / +3V3 | SuperMini regulator enable P0.13 pulled high |
| Battery sense | Internal VDDH/5 | SAADC input 12, divider ratio 5:1 |

**The supplied schematic labels LSCO as P0.00. The user corrected the intended
connection to P1.00. Check continuity from the actual P1.00 pad to IMU pin 9;
a PCB wired to P0.00 needs a wiring change or a matching DTS change.**

OSC1 must remain unpopulated. Do not connect an oscillator output to the same
net while MCU PWM is driving it. There is no external-oscillator enable GPIO.

The ICM-45686 supports a 20-40 kHz input and uses 32.000 kHz as its nominal
reference. The 16 MHz PWM clock divides by 500 with a 250-cycle high time.
`clock-frequency = <32000>` also supplies the IMU driver's rate calculation
through `set_sensor_clock()`. Boards without that property keep their existing
requested rate. Accuracy still depends on the MCU high-frequency clock.

The LED GPIO, PWM pin, alias, and polarity all agree. The old DTS had LED PWM
on P1.00, no PWM LED alias, a disconnected clock PWM, and an active-low LED
GPIO. P1.00 is now exclusively the IMU clock.

There is no GPIO user button or magnetometer. The physical reset button remains
available for bootloader double-reset entry. IMU wake-up, automatic shutdown,
activity timeout, and multi-press actions are disabled by default. Sensor
rotation is 0 degrees, matching the identity correction quaternion in the old
application's `src/globals.h`; verify this against the assembled tracker orientation.

Battery sensing retains the old SuperMini VDDH/5 and buck mapping. The DTS uses
the nRF52840 internal selector value 132 (`128 + 4`) for VDDH/5. A genuine
nice!nano instead uses a battery divider on P0.04/AIN2 and requires another
configuration. The carrier does not expose charger status pins.

## BNO085 Build

The optional BNO085 image uses the same board and UF2 bootloader. It reads the
sensor's 100 Hz AR/VR stabilized game rotation vector and linear acceleration
through CEVA SH-2, following the SlimeVR ESP report setup. The sensor handles
fusion and calibration internally. The tracker ZRO, six-side calibration and
IMU wake-on-motion are unavailable in this build.

| BNO085 I2C breakout | YoungJuTracker |
| --- | --- |
| SDA | P0.06 |
| SCL | P0.08 |
| INT (active low, required) | P0.17 |
| Power / GND | 3.3 V / GND on a compatible breakout |

Set the breakout to I2C mode and address 0x4A. For 0x4B, change the child
node's unit address and `reg` in `bno085.overlay`. Use I2C pull-ups to 3.3 V.
The application sends a software reset at startup. No PWM clock is needed.
Install one IMU. Check sensor rotation for the mounting of the BNO085.

Use these options with NCS 3.2.4 in a separate application build:

```sh
west build --no-sysbuild -b senotracker_1_0_0/nrf52840 -d build_youngju_bno085 . -- -DBOARD_ROOT=. \
  -DEXTRA_CONF_FILE=boards/Factoryal_YoungjuLab/senotracker_1_0_0/bno085.conf \
  "-DDTC_OVERLAY_FILE=socs/nrf52840.overlay;boards/Factoryal_YoungjuLab/senotracker_1_0_0/bno085.overlay"
```

Flash `build_youngju_bno085/zephyr/zephyr.uf2` and check for
`BNO085 ready at 0x4a, reports at 100 Hz` in the USB console. Then check
orientation and motion in SlimeVR Server. The default board build uses ICM45686.

## Bootloader And Flash

Installed bootloader: `nice_nano_bootloader-0.11.0_s140_6.1.1.hex`.
Flash ranges below use an exclusive end address.

| Region | Start | End | Size |
| --- | --- | --- | --- |
| Nordic MBR, preserved | 0x00000 | 0x01000 | 4 KiB |
| Zephyr application | 0x01000 | 0xEA000 | 932 KiB |
| Additional UF2 app-data reservation | 0xEA000 | 0xF0000 | 24 KiB |
| NVS pairing/calibration storage | 0xF0000 | 0xF4000 | 16 KiB |
| Adafruit bootloader, config and settings | 0xF4000 | 0x100000 | 48 KiB |

The DTS protects ordinary application builds. The board-specific file in
`pm_static/` supplies the same layout to sysbuild. Four 4 KiB NVS sectors fit
entirely below the bootloader. Adafruit reserves the full 40 KiB below 0xF4000
for application data, so the link limit is 0xEA000, not 0xF4000.

`CONFIG_FLASH_BASE_ADDRESS` stays 0. `CONFIG_USE_DT_CODE_PARTITION=y` sets the
application offset to 0x1000 and the size to 0xE9000. Do not restore the old
`CONFIG_FLASH_BASE_ADDRESS=0x1000` or the old MCUboot slot/scratch partitions.
This board does not use MCUboot or its image header.

The first UF2 upload replaces the S140 SoftDevice with the Zephyr application.
This is intentional: SlimeVR ESB does not use S140. Adafruit 0.11.0 detects the
missing SoftDevice signature and starts the app at 0x1000. The MBR and USB UF2
bootloader remain intact; SoftDevice BLE OTA is no longer available.

The application UF2 family ID must be **0xADA52840**. Never use the separate
bootloader-update family ID or an nRF52833 image for this board.

## Build And Upload

The [SlimeVR build guide](https://docs.slimevr.dev/smol-slimes/firmware/smol-compiling-firmware.html)
recommends **nRF Connect SDK and toolchain 3.1.1** (checked 2026-09-13).
The local build uses the already installed **NCS 3.2.4**, Zephyr 4.2.99,
toolchain bundle `fd21892d0f`; 3.1.1 is not installed on this machine.

In VS Code, add a **new** build configuration with this repository as the
application, this repository as a board root, and
`senotracker_1_0_0/nrf52840` as the board. Use `prj.conf`, enable sysbuild, and
leave additional devicetree overlays empty. The SoC retained-memory overlay
and board-specific partition map are selected automatically. Do not reuse
the MDBT50Q/nRF52833 build directory or its extra config files.

From an activated NCS terminal at the repository root:

```sh
west build --sysbuild -b senotracker_1_0_0/nrf52840 -d build_youngju . -- -DBOARD_ROOT=.
```

The application file is
`build_youngju/SlimeVR-Tracker-nRF-MDBT50Q-ATMS/zephyr/zephyr.uf2`
when the checkout directory has its current name. Double-tap reset to open the
`NICENANO` drive, then drag this UF2 onto it. No J-Link erase or bootloader
reflash is needed for an application update.

After flashing, the USB product is `YoungJu Tracker V0.1`, VID/PID
`1209:7692`, with CDC console and HID interfaces. Use `info`, `battery`, `nvs`,
and `read_config use_sensor_clock` to check the device. A sensor scan should
detect ICM-45686 at I2C address 0x68, log `Sensor clock rate: 32000.00Hz`, and
initialize it successfully. `dfu` returns to the UF2 bootloader.

Saved runtime settings can override Kconfig defaults. If a previous setting
disabled the clock, use `reset_config use_sensor_clock` then `reboot` to restore
the board default. Pairing and calibration data from the old partition layout
are not migrated; re-pair and recalibrate after upgrading.

## Validation

On 2026-09-13, NCS 3.2.4 builds were checked with and without sysbuild.
The sysbuild output is under `build_youngju_v324/` and uses 219448 bytes of
flash and 42752 bytes of RAM. Its UF2 contains 858 blocks and targets
`[0x1000, 0x36A00)`, entirely within the application partition.

The generated DTS pins, clock period and polarity, battery ADC input (selector
132 for VDDH/5), final
Kconfig, NVS boundaries, UF2 block headers/family/addresses, HEX contents,
ELF flash sections and reset vector were checked. The supplied bootloader HEX
also confirms UICR boot address 0xF4000 and MBR parameter page 0xFE000.
No firmware was flashed and no physical USB, radio, LED, battery or clock
waveform measurements were made as part of these build checks.

The upstream repository has no version tags, so its build scripts report
`Unknown Tag/Version` and use a 0.0.0 fallback. NCS 3.2.4 also warns about the
upstream legacy USB stack being deprecated. These warnings do not prevent
the verified builds from completing.

## Sources

- [Nice!Nano LED definition in Adafruit 0.11.0](https://github.com/adafruit/Adafruit_nRF52_Bootloader/blob/0.11.0/src/boards/nice_nano/board.h)
- [Bootloader flash layout and application address selection](https://github.com/adafruit/Adafruit_nRF52_Bootloader/blob/0.11.0/lib/sdk11/components/libraries/bootloader_dfu/dfu_types.h)
- [Bootloader jump implementation](https://github.com/adafruit/Adafruit_nRF52_Bootloader/blob/0.11.0/lib/sdk11/components/libraries/bootloader_dfu/bootloader.c)
- [UF2 accepted application address range](https://github.com/adafruit/Adafruit_nRF52_Bootloader/blob/0.11.0/src/usb/uf2/uf2cfg.h)
- [TDK ICM-45686 external clock guide, section 7](https://invensense.tdk.com/wp-content/uploads/2024/07/AN-000478_ICM-45605-ICM-45686-User-Guide.pdf)
