# SpiralDrive — Custom Optical Drive Firmware

SpiralDrive is custom optical drive firmware that gives the host direct control over the pickup and returns everything the drive reads from the disc spiral as a raw, ungated stream. It is developed alongside [redumper](https://github.com/superg/redumper) for disc preservation.

This repository holds two separate things:

- **SpiralDrive**, the custom firmware with its own operations, currently available for the PLEXTOR PX-W5224A, with a port for the PX-755A and PX-760A in progress
- **Firmware fixes**, small standalone patches that correct or extend the stock firmware of other drives without adding SpiralDrive operations

For now both cover PLEXTOR drives.

> [!NOTE]
> The project is in active development. Operations, their parameters, and their behavior change between versions, and more operations and drives will be added.

## SpiralDrive

SpiralDrive adds the vendor-specific SCSI command `C4` on top of the stock firmware. All stock commands keep working as before. It runs on the PX-W5224A with stock firmware MONT 1.04 and reports revision G104.

| Operation | Description |
|---|---|
| `SEEK` | Moves the pickup by a signed raw displacement |
| `READ` | Returns raw main data, C2, and subchannel for every frame at the current pickup position, including lead-in, lead-out, and damaged areas |
| `DREAMCAST` | Adds the GD-ROM HD area to the TOC as session 2, which makes it readable with regular commands |
| `REWIND` | Moves the pickup to the earliest readable point of the disc |
| `Q_WOBBLE` | Returns the Q packet and the wobble envelope for every frame, which carries the PlayStation SCEx string |

The capture operations never reposition, retry, or filter based on what is read. The host decides where to move and what to do with the data.

The PX-755A (stock 1.08, revision G108) and PX-760A (stock 1.07, revision G107) port supports `SEEK`, `READ`, `REWIND` and `DREAMCAST` on CD media. `Q_WOBBLE` is not available there and reports ILLEGAL REQUEST.

## Firmware fixes

These patches are independent of SpiralDrive. Each one changes a few bytes of the stock firmware to fix or extend an existing command, and the drive otherwise behaves like stock.

| Drive | Stock firmware | Patched revision | Changes |
|---|---|---|---|
| PX-W4824A | YORK 1.07 | G107 | Preserves negative lead-in positions when reusing buffered data |
| PX-W2410A | WINCHES 1.04 | G104 | D8 with C2 and subchannel, D8 on data tracks |
| PX-W1610A | SEATTLE 1.05 | G105 | D8 with C2 and subchannel, D8 on data tracks |
| PX-S88T | OTTAWA 1.06 | G106 | D8 with C2 and subchannel, D8 on data tracks, lead-in acquisition capped at 4x |

Each fix is described by a JSON file under [`firmware/<model>/`](firmware/) and applies to one exact stock image, identified by its SHA-1.

## Downloads

Ready-to-flash firmware images are available at <https://archive.org/download/spiral-drive-firmware/>. This is a temporary location, and images for other drives are added there over time.

> [!NOTE]
> Only the PX-W5224A image is the full SpiralDrive firmware. The images for the other drives carry the [firmware fixes](#firmware-fixes), which let redumper fully support more PLEXTOR drives.

## Building

Run all commands from the repository root. Original firmware images are not part of the repository.

### Firmware fixes

A firmware fix needs only the `fwpatch-plextor` patcher from this repository, which builds with Rust 1.85 or newer:

```console
cargo build --release --locked --manifest-path tools/fwpatch-plextor/Cargo.toml
```

Pass it the original firmware image and the patch description:

```console
tools/fwpatch-plextor/target/release/fwpatch-plextor York_107.bin firmware/px-w4824a/york-107.json
```

This writes `York_107_patched.bin` to the current directory.

### SpiralDrive

SpiralDrive is compiled code, and the PX-W5224A controller is an 80251. Building it requires [Keil C251](https://www.keil.com/c251/), a commercial compiler for Windows, in addition to CMake 3.21 or newer and Rust 1.85 or newer.

Place the original firmware at `data/px-w5224a/MONT_104.bin`, `data/px-755a/ess_108.bin` and `data/px-760a/eme_107.bin`, then configure and build:

```console
cmake -S firmware/spiraldrive -B build/spiraldrive
cmake --build build/spiraldrive --config Release
```

The build compiles the firmware and the patcher and writes `build/spiraldrive/px-w5224a/MONT_104_patched.bin`, `build/spiraldrive/px-755a/ess_108_patched.bin` and `build/spiraldrive/px-760a/eme_107_patched.bin`. Keep the build directory as shown, because the patch description refers to the compiled files in it.

Keil is expected in `C:/Keil_v5/C251`. For another installation add `-DKEIL_C251_ROOT=<path>` to the first command.

## Flashing

Flash a downloaded or built image with redumper:

```console
redumper flash::plextor --drive=<drive> --firmware=<firmware.bin>
```

> [!WARNING]
> Firmware flashing is inherently dangerous and can permanently brick a drive. Use only an image built for the exact drive model, keep the drive connected throughout the operation, and keep the original firmware image for recovery.

## Author

SpiralDrive is created and maintained by [Hennadiy Brych](https://github.com/superg). Discord: **supermegag**.

## License

SpiralDrive is free software licensed under the [GNU General Public License, version 3](LICENSE).
