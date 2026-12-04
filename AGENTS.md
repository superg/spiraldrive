# Agent guidance

This file holds all durable working preferences and project rules for this repository.

The separate Ponytail section below preserves the complete [upstream AGENTS.md](https://github.com/DietrichGebert/ponytail/blob/main/AGENTS.md). Our repository-specific rules take precedence wherever they apply.

## Memory upkeep

- When the user states a clear, reusable working preference or a stable project rule, record it in this file during the task so future conversations can use it.
- Ask for clarification before recording an ambiguous rule. Do not record guesses, temporary task status, or unverified project facts.
- Keep this file concise. Replace outdated or conflicting entries instead of appending a running history.
- Keep all agent guidance in this file. Do not create `AGENTS.md` files in subdirectories or separate agent memory or status files.
- Store program analysis in Ghidra metadata and cross-program findings in the documentation that owns the topic.
- Keep the Ponytail section verbatim and separate. Always refresh it from upstream main without pinning commit hashes, and record our overrides in the repository-specific sections above it.

## Repository layout

- `data/<model>/`: original firmware images.
- `firmware/<model>/`: JSON patch descriptions.
- `firmware/px-w5224a/decomp/`: C reconstruction of the PX-W5224A MONT 1.04 firmware with its documentation and tools.
- `firmware/spiraldrive/`: SpiralDrive custom firmware payload, with the shared sources in `src/` and one `src/<model>/` directory per drive.
- `tools/fwpatch-plextor/`: Rust firmware patcher.
- `ghidra/gplextor.gpr`: canonical Ghidra project, one folder per model.

## Repository ownership

- Never edit `.gitignore` or add ignore exceptions. The user manages that file and decides when exceptions are needed.
- `build/` is reserved for the user's VS Code workflow. Never place agent probes, test builds, extracted documentation, or scratch files there, and preserve its contents.
- Put temporary agent work in `out/agent-tests/<task>/`. Test builds of a patched image use a copy of the patch JSON there whose HEX/map paths point to that build. The decomp Windows preset builds into `out/windows/`.

## Line endings

- Follow `.gitattributes` when creating or editing files. Write text files with LF line endings unless an explicit file-specific rule requires otherwise, and verify line endings before finishing to prevent Git conversion warnings.

## Tool scope

- `fwpatch-plextor` is a generic firmware patcher for Sanyo-based Plextor drives. Describe its purpose independently of individual model patches.
- Run `tools/fwpatch-plextor` from the repository root. It identifies stock firmware by SHA-1, loads sparse HEX and Keil map symbols, applies JSON patches, and updates the checksum.
- Keep the patcher passing its CI checks: `cargo fmt --check`, `cargo clippy` with `-D warnings`, and `cargo test`.

## Firmware patches

- Store firmware binaries under `data/<model>/` and JSON patch descriptions under `firmware/<model>/`.
- Keep original firmware images immutable. Derived images are separately named and reproducible.
- In JSON patches, form the revision by removing `.` from the original revision and prefixing `G`. For example, `1.04` becomes `G104`.
- Keep one latest working patch JSON per model. Do not use `experimental` in patch filenames or comments.
- Keep patch JSON comments self-contained, without references to other files or analysis documents.
- Keep firmware patch JSON static, including literal HEX/map paths resolved relative to the JSON file and the custom inquiry text.
- Use `value` for literal patch bytes, or `symbol` with an explicit byte `size` for a linker-map address. The required SHA-1 identifies the original image.
- Fix drive compatibility in firmware. Preserve existing Redumper behavior and leave tools unchanged unless the user explicitly requests tool changes.
- Keep the total stock-firmware patch for a feature minimal, counting the parts kept from earlier prototypes.
- Ask the user before adding or expanding permanent stock-firmware patches required for custom firmware operation. Temporary diagnostic hooks do not require separate approval.
- Before replacing stock instructions, verify every overwritten instruction boundary in the canonical disassembly and guard the full original instructions in the patch. Check near/far call and return widths, including the executing code bank, in the linked payload.
- Optional firmware features such as DREAMCAST must leave behavior exactly like stock while they are not enabled.

## Drive hardware

- Flashing H: (PX-W5224A) and I: (PX-755A) needs no separate user authorization. State the flashed image and the recovery image, `data/px-w5224a/MONT_104.bin` for H: and `data/px-755a/ess_108.bin` for I:.
- Firmware activation, reset commands, destructive drive tests, and hardware modifications require explicit user authorization and a stated recovery image.
- Run C4 DREAMCAST disable before flashing. A flash started in the enabled state failed image validation with 04/40/F6. Wait about 20 s after the disable. A flash started right after it failed revision validation with 04/40/F5, with disc data in the staging window, and the same image flashed 20 s later.
- Flash a drive only while it is READY, with `C:\Users\G\projects\redumper\build\Release\redumper.exe flash::plextor --drive=<H: or I:> --firmware <image>`. Wait about ten seconds before checking readiness, without unplugging the drive.
- Prefer read-only commands for live-drive experiments. Record the exact CDB, transfer direction, address, length, device identity, and observed status.
- Run hardware reading tests at 4x speed and reapply the speed setting after flashing.
- Flashing is costly for the user. Do not run one-observation-per-flash experiments. Establish concrete offline evidence first and prefer reusable SCSI memory and trace interfaces over new hardware diagnostics.
- LED diagnostics must be countable by eye, with slow pulses and clear pauses between groups, as in the post-diag21 timing.
- Investigate controller faults using firmware analysis and software diagnostics. External hardware probing and logic analyzers are out of scope.
- Judge read tests by full transfer length, CRC-valid Q addresses matching the target, and C2. GOOD status can come with short or zero-length data.
- Do not treat USB bridge enumeration, Windows device sounds, or front-panel LED states as evidence that a drive command completed. Require the DATA IN payload and status.

## PX-W5224A reverse engineering

- The goal is an evidence-backed, maintainable C/C++ reconstruction of MONT 1.04 (`data/px-w5224a/MONT_104.bin`) in `firmware/px-w5224a/decomp/` that preserves the original behavior.
- Use Ghidra MCP as the primary interface. The canonical programs are `/px-w5224a/MONT_104.bin` and `/px-w5224a/MONT_104_recovery_ff0000.bin` in `ghidra/gplextor.gpr`. Their metadata is authoritative. Generated CSV or pseudocode exports are disposable views.
- Use the custom `80251-fixed:BE:24:default` language. Never fall back to Ghidra's stock preliminary 80251 language.
- Firmware reads, comparison, decompilation, and Ghidra edits are ordinary in-scope work. Inspect before bulk changes, avoid speculative bulk renaming, typing, function creation, or flow repair, and preserve existing symbols, comments, types, bookmarks, and analysis unless the task requires a specific correction. Save only after checking the program and address space.
- Qualify addresses with their address space (`RAM:`, `SFR:`, `BITS:`) and record the firmware version or capture identity with address-based findings.
- Prefer direct evidence from instructions, references, callers, runtime captures, and reproducible scripts over decompiler appearance. Distinguish confirmed behavior, strong inference, and hypothesis. Never present guessed names, types, roles, calling conventions, or matching status as verified.
- The C reconstruction in `decomp/src` contains mistakes. Use it to find code, and confirm every function a decision depends on in the Ghidra listing.
- Treat function signatures as local evidence. The firmware uses function-specific register assignments that do not generalize into one ABI.
- Validate decoder, stack-model, and calling-convention changes in an isolated import before applying them to the canonical project.
- A decompiler result is not source equivalence. Track C/C++ reconstruction separately from behavioral and byte-identical matching claims.
- Once a canonical function has an accepted C implementation, remove its same-address assembly or literal-DB body and export. Keep only addressless ABI/atomic adapters or documented low-level exceptions.
- Check volatile MMIO store sequences and loops that wait on interrupt-decremented countdown bytes against the instruction listing. The decompiler collapses repeated stores, reorders port writes, and drops reachable blocks after such waits.
- Undefine `NDEBUG` before including `assert.h` in host test sources, because MSVC Release builds remove asserts together with the calls inside them.

References in `firmware/px-w5224a/decomp/`:

- `docs/W5224A_FIRMWARE_FORMAT.md`: image identities, layout, checksum, and image generation.
- `docs/C_RECONSTRUCTION_STATUS.md`: decompilation and C/C++ acceptance gates, ABI rules, and source data model.
- `docs/COMPILER_IDENTIFICATION.md`: compiler and linker evidence.
- `docs/HARDWARE_PLATFORM.md`: LC898095 platform evidence, address-map confidence, and SFR naming.
- `docs/D8_LEADIN_ANALYSIS.md`: negative-D8 acquisition, position validation, session selection, and C2 cursor behavior.
- `docs/FIRMWARE_UPDATE_ANALYSIS.md`: READ/WRITE BUFFER, flash loaders, programming ranges, and reset/recovery handoff.
- `tools/ghidra_80251_fixed/README.md`: processor-language corrections and stack/calling-model constraints.
- `tools/ghidra_scripts/ValidatePlextorCanonicalProject.java`, `tools/validate_canonical_ghidra_project.sh`: read-only validation of the canonical programs.
- `tools/ghidra_scripts/ValidatePlextor80251Language.java`: decoder, P-code, bit-space, and stack-width regression tests.

## Keil C251 and A251

- Read each byte of a multi-byte controller port or cursor in its own C statement, in stock port order, because C251 can reorder volatile reads inside one expression.
- Access interrupt-shared 32-bit firmware words through `near` absolute variables, because C251 splits a volatile `u32` access through a dynamic near or huge pointer into two 16-bit operations.
- Do not use the C99 `inline` keyword. `static` helpers compile to real LCALL/RET bodies, so use scoped macros where a call boundary must not exist.
- C251 `REGPARMS` passes the first and second byte parameters in ACC and R7, the first and second 32-bit or generic-pointer parameters in DR4 and DR0, and two `u16` parameters in WR6 and WR4. Once formals spill to overlay storage a later byte parameter can land in R3, so confirm every register tuple in the listing. Stock functions use other registers, so calls into stock code need per-function bridges.
- A251 and C251 export a near RET function without a trailing `?` and an ERET function with it. Every caller must declare the matching class, otherwise L251 reports unresolved externals.
- A251 `LJMP`/`LCALL` reach only the current 64-KiB code bank, and L251 reports `L121 IMPROPER FIXUP` across it. Use `EJMP`/`ECALL` for cross-bank transfers. With a constant target such as `LCALL 0FD0CA8H` A251 emits the 16-bit transfer without a fixup, so it links without a message and runs in the bank of the caller.
- Qualify low-RAM direct operands such as `RAM:0000fa` with `EDATA` in A251 to keep the stock direct16 encoding.
- C251 limits each translation unit to 64 KiB of code even under `ROM(HUGE)`. Split larger units.
- Write SFR:A9 bits with the extended A251 form such as `SETB 0A9H.2`, because in source mode the legacy bit address 0xAA, and a C251 `sbit` at 0xAA, selects SFR:A8.2.

## SpiralDrive firmware

SpiralDrive is the custom firmware in `firmware/spiraldrive/` and its C4 extension, for the PX-W5224A (MONT 1.04), the PX-755A (`ess_108.bin`) and the PX-760A (`eme_107.bin`).

### Drive models

- Shared sources live in `src/`. `src/<model>/` holds what differs per drive: the memory map, the stock call bridges, the hook assembly, the timing constants, the link ranges in its `CMakeLists.txt`, and its own copy of each file whose logic differs throughout (`movement.c`, `c4_acquisition.c`, `c4_media_coroutine.c`, `wobble.c`, `dreamcast.c`, `hd_area.a51`).
- Keep `#ifdef` out of the shared sources. Express a drive difference inside a shared function as a constant or a behavior-named `FIRMWARE_*` hook macro of the model's `firmware_memory_map.h`, whose PX-W5224A definition is exactly the former statement.
- After every change to shared sources or the build, verify that the PX-W5224A image stays byte-identical to the one built before the change.
- The stock images of the PX-755A (`ess_108.bin`, 1.08) and PX-760A (`eme_107.bin`, 1.07) are byte-identical, so `src/px-760a/` serves both. One payload is packaged twice, as revision `G108` for the PX-755A and `G107` for the PX-760A, each with its own patch JSON. INQUIRY takes vendor and product from the per-unit configuration block at `RAM:ffb00a`, not from the image, so each drive keeps its own model name. Never modify that block.
- The Ghidra programs of that firmware are `/px-755a/ess_108.bin`, mapped at `RAM:e00000`, and `/px-755a/ess_108_recovery_ff0000.bin`, the recovery monitor read from the PX-755A on I:.
- Hardware findings, addresses, and tuning in the sections below are PX-W5224A MONT 1.04 results unless they name another drive.

### PX-755A and PX-760A

- The firmware runs an ITRON-style kernel in bank F2 instead of fixed coroutines. Stock routines yield with `RotateReadyQueue` (RAM:f203b3, WR6 = 0) in whichever task calls them, so the command task may call routines that the 5224 could only run on coroutine 1. A 5224 coroutine start is TerminateTask (RAM:f201f6) and StartTask (RAM:f200e5) of the media task (TCB RAM:00f497) or the raw read pipeline task (TCB RAM:00f4f1), with the payload entry written to the TCB for that one start.
- The controller register block lies at 01:0000, the 5224 one at 01:8000. Payload port variables keep the 5224 names.
- The Timer0 tick is 2 ms, measured on RAM:00e924.
- Every handler calls the stock admission (RAM:ef16b8) itself. The C4 entry stub does that before the C handler.
- The mechanism has no home sensor that stock reads, and the stock home is dead reckoning by counted sled moves. A sled step of 30 tracks mostly leaves the lens on its track, so the fine step of REWIND is a counted jump (RAM:e72675) on the media task. On a recorded CD-R the recordable REWIND ended on its ATIP target within 4 frames in about 5 s, from the start, the middle and the end of the disc, and in 2.5 s from a stopped drive.
- A single stock jump covers at most 100 tracks on CD. SEEK uses the stock chunking routine (RAM:e72675).
- No front-end monitor selection (RAM:ee0d13, codes 0x00..0x1f and 0xf7..0xff) puts the wobble carrier on a CPU converter channel, and the controller exposes only decoded ATIP (ports 0x002a..0x002d), so Q_WOBBLE reports 05/24/00.
- Stock disc recognition runs on the read control task (TCB RAM:00f50f) from start code 10 (RAM:e6061e), which restarts the media task with start code 12 (RAM:e6080a) and finishes after it. It holds RAM:009ea7 at 3 and leaves 0 or an even failure phase, rebuilds the radial model, and raises no unit attention.
- DREAMCAST on this drive is the stock multisession code with the HD geometry. During a C4 DREAMCAST enable the session hook at RAM:e9dca9 forces the boundary RAM:00a630 = 45000 and continues at the stock next-session setup (RAM:e9dd2a), which acquires frame 45150 and reads the lead-in TOC. The enabled state is RAM:009ea9 bit 2 with that boundary. Keep positioning in stock code and gate every hook on that state. Enable takes about 12 s and disable about 11 s. About one move in eight at the HD area start stalls for 3 s without position packets and costs a stock recovery of about 4 s, as a sled landing in the HD lead-in, as a back jump from behind frame 45150, and as the jump back into the lead-in for the TOC. Stock ends its session boundary acquisition (RAM:e9ddfb, RAM:eb134c with RAM:00a6fb set) on pressed media after the first such recovery (RAM:eb16fc), which ended the enable with 03/57/00 after about 18 s, twice in a row for the user and in 4 of about 45 enables on a second GD-ROM. The command handler therefore holds RAM:00a6fb clear during an enable, so the acquisition repeats with the stock retries. With that 48 of 48 enables on that disc ended GOOD, 6 of them after 17 to 22 s.
- The stock radial model is the track number of a frame (RAM:ea1247, 25.000 mm at frame 0, velocity RAM:00a481 in 0.1 mm/s, pitch RAM:00a485 in nm), the frames per revolution at the target (RAM:ea1107), the sled scale RAM:00ad3a (sled units of 9.375 um per track times 65536), and the radius estimate of each absolute minute at RAM:00a487, which every position packet copies to RAM:00a0a3 and the stock home travels by. With the CD values a sled move in the HD area travels 1.5 to 1.7 times too far and the radicand of RAM:ea1247 overflows 32 bits beyond about frame 460000, which sent the sled past the disc edge.
- With the forced session the payload returns the true HD radius in all three for frames from 42000 on: the spiral of the Sega specification, 31.5 mm at frame 45000 and 58.0 mm at frame 549300, which 20 traced sled moves match within 0.2 mm, and 0.965 m/s from counted jumps of up to 100 tracks. A sled move then lands within about 0.1 mm in either area and between them. Chained jumps overrun by 7 to 17% in the HD area.
- Keep the read speed of the HD session at 8x, about 580 frames per second over the whole area. The stock outer-disc probe (RAM:e2f71c, called at RAM:e9d4c2) spins the disc up to 40x for 7 s and ends with that limit. With a 24x limit reads beyond about frame 450000 stalled for seconds, and with 48x reads stalled up to 21 s and returned C2 errors. Disable puts back the limit RAM:00a644, which stock initializes only at a disc load.
- The stock position decoder (RAM:ed76b1) takes absolute times from 95:00:00 as negative while the estimate lies inside 42.5 mm (RAM:eb93fe). An inward sled move that starts beyond about frame 480000 often stops short, up to 17 times in a row and also with the stock model, with the estimate already at its target, so the forced session keeps those times positive at RAM:ed76b7. Without that such a seek ran into garbage positions, recoveries and 03/02/00. With it the seek takes up to 2.5 s, and about one in five D8 seeks from the last HD sectors to LBA 0 took 11 to 14 s for a stock recovery.
- A servo fault sets RAM:009ea6, which limits the disc to 8x at the next recognition and stays until a disc load. Reload the disc with START STOP UNIT before judging speed limits after failed seeks.
- The user approved the five permanent DREAMCAST stock patches of this drive (session hook RAM:e9dca9, speed probe call RAM:e9d4c2, track number RAM:ea1271, frames per revolution RAM:ea116c, position decoder call RAM:ed76b7), because proper seeking in the HD area is worth them.
- Vendor F5 reads memory with a 4-byte address and an even length. The DREAMCAST experiment tools and traces are in `out/agent-tests/px755-dreamcast/`.

### Code style

- Name new or renamed functions in `snake_case`, for example `read_sector`.
- Name variables in lowercase `snake_case`, including globals, locals, parameters, structure fields, and hardware register/bit mappings.
- Name constants, macros, and enum values in uppercase `SNAKE_CASE`, including `constexpr` constants.
- Name new or renamed structure, enum, and other types in `PascalCase`, for example `DriveState` and `ReadMode`.
- Keep abbreviations and acronyms fully uppercase in PascalCase identifiers, for example `SpiralDriveCDB` instead of `SpiralDriveCdb`.
- Use the repository's `.clang-format` as the source of truth for C/C++ formatting. Read it before editing and run `clang-format` on changed code where available.
- Leave three empty lines after an include block before the rest of the code.
- Leave two empty lines between function implementations, including before any comments attached to the next function. This spacing does not apply to function declarations.
- Make headers self-contained and keep compiler calling conventions explicit on functions so include order does not affect compilation or behavior.
- Use structure fields directly instead of copying them into local aliases unless a snapshot or transformation is needed.
- Omit integer constant suffixes such as `u`, `l`, and `ul` unless required for correct arithmetic, signedness, or compiler behavior. Write `0` and `4` instead of `0u` and `4u`.
- Start comments with lowercase text, use one sentence whenever possible, and omit the final period. Preserve the casing of names, identifiers, and acronyms.
- In CMake files, follow the same column limit where practical and use the available width instead of wrapping arguments onto many short lines.
- In CMake files, enclose string literals in double quotes, for example `"string"`.
- Keep CMake files minimal and readable. Avoid unnecessary settings, helper variables, and checks.
- Place `add_subdirectory()` calls at the end of CMakeLists.txt files.
- Apply these rules while editing code. Do not rename existing identifiers solely to change their style.

### Naming, build, and memory map

- Use `spiraldrive` in lowercase and `SPIRALDRIVE` in uppercase macros and CMake settings for custom firmware identifiers and artifacts. Use source and header filenames without the `spiraldrive_` prefix.
- Prefix stock firmware variables, memory locations, registers, bits, and shared buffers with `firmware_`. Use descriptive names supported by the decomp project, keeping unresolved roles explicitly unknown. Use neutral names for stock firmware functions, without `spiraldrive`, `SPIRALDRIVE`, or `SpiralDrive` prefixes.
- The static patch JSON of a model, such as `firmware/px-w5224a/mont-104.json`, is the source of truth for the `SpiralDrive vX.Y.Z` SCSI INQUIRY text and compiled HEX/map paths.
- This is a development project. Do not add backward compatibility, migration, or cleanup code for old interfaces, settings, caches, or behavior unless the user explicitly asks for it.
- The default CMake build includes the Keil payload, Rust `fwpatch-plextor`, and the final patched firmware image. Packaging depends on the original firmware, the static JSON, the compiled HEX/map, and the patcher. The user builds in `build/spiraldrive`, matching the paths in the JSON, and each model has its own subdirectory and target there.
- Keep Keil discovery and build mechanics in the reusable, project-independent `cmake/KeilC251.cmake`. Declare payload sources and settings in `src/CMakeLists.txt` and the link ranges of a model in `src/<model>/CMakeLists.txt`.
- Minimize explicit payload build settings. Prefer tool defaults and linker-resolved symbol addresses over fixed function placements. `HD_AREA` is pinned to bank FD with `SEGMENTS`, because it makes near calls into stock bank FD and the size-ordered placement of L251 moved it to bank FE once another segment outgrew it.
- Do not add firmware source tests unless the user explicitly requests them.
- Prefer named volatile absolute variables for fixed firmware memory locations, with explicit memory qualifiers and one definition in the memory map. Avoid memory-access macros and stored pointers for new mappings.
- Prioritize clean, readable C code when refactoring memory accesses. Preserve behavior and verify builds. Byte-for-byte firmware equality is not required.
- Keep memory mapping simple. Do not add linker settings or scripts for these refactors.
- Consolidate target types and stock firmware mappings in `src/<model>/firmware_memory_map.h` and `src/<model>/firmware_memory_map.c`. They are the only per-variable address list of a model. Do not use separate bit headers. Order variables by ascending address with header declarations in the same order as their definitions. Omit header comments that only repeat addresses from definitions. Keep Keil-required SFR declarations in the header.

### C4 SEEK and READ

- Keep every C4 operation, including the ones Redumper does not send yet.
- C4 SEEK accepts a signed raw controller displacement from -32767 through 32767 and executes one movement. Redumper owns step selection and repetition.
- Use `s32` for the shared C4 CDB value. SEEK interprets it as displacement, READ and Q_WOBBLE require a positive frame count, and REWIND requires zero.
- C4 SEEK and REWIND return no data, GOOD on success and CHECK CONDITION with meaningful sense on failure. An inward SEEK that the home sensor stops returns GOOD.
- Keep SEEK(0) as stop-capture/discard-stream without movement. Do not add a separate STOP operation. A SEEK that starts at the sensor steps the sled in its direction with the stock scaled radial move (RAM:fd8380) on coroutine 1 instead of a controller jump, since controller jumps fail inward of the sensor and need tracking, which is absent past the groove start.
- C4 REWIND (operation 4, zero timeout and value) moves the pickup to the earliest readable point in one command, so Redumper calls it once before a dump. The algorithm is shared by all drives and uses no home sensor. On pressed media it waits for a stock position packet first, like stock does between a speed change and a move, because sled steps right after the change to the movement speed lost the servo lock in 6 of 24 runs on the 5224. While the packet lies outside the lead-in, one sled step with the stock scaled radial move covers 7/8 of the distance to the radius 23.6 mm, computed from the absolute time on a Red Book spiral, at most 5000 tracks, which also holds from every frame of a GD-ROM HD area. The lead-in time starts anywhere, at 97:30 on a GD-ROM and near 07:30 on a PSX disc, so it tells no distance, and the lead-in of a GD-ROM HD area, minutes F0 and F1, counts as outside. Inside the lead-in fine steps of 30 tracks search the first pits while the handler keeps the earliest lead-in time seen. The fine step is the per-drive part: a sled step on the 5224 and a counted jump on the 755. A step past the first track loses tracking, and the servo locks again 30 to 250 ms later on a track up to about 1800 frames later, or not at all. With counted jumps the search returns to within 300 frames of the earliest time, crosses once more because single places inside a lead-in lose tracking the same way, and ends there after the second crossing. With sled steps, which land some seconds off either way, it ends after four steps in a row without an earlier time. With both it ends when packets come late twice in a row, later than 8 ms plus 16 ms divided by the operating code, and after 150 steps. After a step without a packet the sled steps back out, on the 5224 by 8 up to 4 times, then by 500 once, which needs no tracking and ends with the servo closed, and the search returns from there to the earliest time. A servo without lock (RAM:0180f8 bit 0 clear, which stock debounces into RAM:0011ef bit 1) stays that way under C4 and fails every Q wait at once, until a speed change or a disc load. REWIND restarts it with the warm wake-up of the C4 media coroutine (RAM:fb0ce4), which takes 2 s, then with the stock stop and home, and ends with 04/09/00 after that. Keep controller jumps out of the approach, chained jumps overrun by hundreds of tracks and lose the servo lock near the sensor of the 5224. Keep jumps run by the command handler out of the search on the 5224. A test build that took its fine steps that way ended closer to the first track and hung the drive in the sixth REWIND until a power cycle. On a PSX disc with its first track at lead-in 07:32 the 5224 ended between 07:33 and 08:02 within 1.1 s and the 755 between 07:32 and 07:39 within 1.8 s. The sensor-based REWIND of the 5224 before it ended between 07:52 and 08:07. From the end of a GD-ROM HD area both take up to 3.6 s. Wait about 25 s after a disc load before testing, because the reads of Windows mounting the disc move the pickup between the commands. On recordable media one stock position acquisition (RAM:fc818b) in the ATIP operating mode moves to the ATIP address 45 s before the lead-in start (`[RAM:00114f] - 0x0d2f`), the address stock recognition acquires ahead of the power calibration area. REWIND homes the pickup before that acquisition, so it always starts at home. A REWIND that started the acquisition with the servo locked far out in the HD area of a GD-R did not return within 300 s.
- The wake-up of a stopped drive under C4 first stops and homes the pickup with the stock stop (RAM:fb07ff entered at RAM:fb0814, past its exit for drive control state 8) and wakes the servo at home. Forward play after a dump of a whole disc carries the pickup past the end of the groove, where the servo loses its lock, and REWIND from the drive stopped there did not return within 300 s. Clear RAM:000fb9 bit 1 before the stop, which the idle shutdown sets to prevent homing, and set drive control state 2 or 3 back to 1, because state 2 of the stock stop (RAM:fb095f) restores RAM:000e43 from a register that only its own state 1 loads. RAM:0016e5 records the homing of a wake-up, so a REWIND on recordable media homes once.
- REWIND and a sled step of SEEK end within 30 s with 0B/2E/00. Each wait of the handler for coroutine 1 around that budget, for the stream, the controller wake-up and a cancelled stock routine, ends after 5 s, which keeps the command below the 50 s SCSI timeout of Redumper. A stock routine that ignores its cancellation stays on coroutine 1 until the next command replaces it.
- Across blank groove C4 READ delivers about 160 frames per second at 4x instead of 300, so frame counts there do not measure disc distance. Judge recordable positions by the decoded ATIP position at RAM:001235 and by elapsed time.
- The SCSI handler passes its positioning request (kind, direction, magnitude, result) to coroutine 1 in RAM:0016d4..0016d8. Coroutine 1 keeps the start tick of the Q packet wait in RAM:0016da. The handler keeps the earliest lead-in time of the REWIND search in RAM:0016dc..0016df.
- A capture start runs the stock radial state initialization (RAM:fc8a4c) with the acquisition target RAM:000e3b at 0x10000000, the stock value for the current position, and keeps the target of the stock code in RAM:0016e6..0016e9 meanwhile, because the routine yields.
- Report C4 command errors with meaningful standard SCSI sense keys and ASC/ASCQ values supported by the detected failure. Preserve specific stock-helper errors instead of replacing them with a generic error. Keep named status and sense constants, leave information invalid when no disc address is known, and never turn raw Q/C2 errors into command failures.
- C4 READ captures raw main/C2/subchannel frames at the current pickup position. Do not gate it on decoded Q, disc addresses, track type, or lead-in/lead-out boundaries, and do not reposition during READ.
- C4 READ is a raw variant of D8. Preserve normal servo and idle behavior, but never use subcode or read errors to select, retry, or reposition a read.
- C4 READ returns DATA/C2/SUB per frame in one transfer. C4 Q_WOBBLE (operation 5) takes the CDB fields of READ and returns SUBQ/WBL per frame. SUBQ contains only the 12-byte Q packet including CRC, excluding the four trailing bytes of the controller's 16-byte slot.
- READ and Q_WOBBLE run on separate streams of the same capture, and only a Q_WOBBLE stream samples the wobble. A command of the other kind discards the stream and starts its own.
- WBL is the 24-byte wobble envelope of the frame, sampled in real time from the wobble monitor (front-end register E2 = 0x12 on SFR:DB) by the acquisition loop. Slot N covers the Nth 24th of the time from the previous frame event to this one, and each byte is the mean distance of the carrier from mid-scale. Keep it frame-locked and raw, without a threshold or decoding in firmware. Redumper stores the stream as `.wbl.raw`.
- Keep ATIP out of C4 READ. It belongs to a separate SpiralDrive operation.
- Recordable media capture in the stock ATIP operating mode, which follows the wobble across blank groove, with operating-code selection value 4 so the stock selection stays at 4x.
- Preserve all controller-delivered disc data as raw as possible, including lead-in, lead-out, C2 information, invalid subcode, and damaged data. When the controller reports no completed subcode slot (0xffff), preserve the captured main/C2 frame and return 96 zero bytes for its subcode. Otherwise preserve captured subcode unchanged. Do not add a readable-start quality gate or discard, repair, or replace frames based on Q validity or read-quality indicators.
- For ringed discs, prioritize continuous forward capture through unreadable areas without repositioning. Valid data inside the rings is not required.
- Write controller port 0x80A5 = 4 at every C4 capture start. Stock leaves that value after each pickup jump and reads with it, and the channel 2 profile of a speed change or wake-up loads 1. REWIND steps the sled without a jump, so a capture after it ran with 1, where the sled lags and the lens leads it by about 1500 frames at 8x. After a tracking loss, as at a GD-ROM ring or the SD/HD transition, the stream continues about 2000 frames ahead of the sled position or behind it. With the lens that far ahead of the sled it fell back 3500 to 3900 frames on every approach, 78 times in one dump. Do not narrow the sled follow thresholds (0x8498/0x8499) instead, which centres the lens only in that state and makes the sled step back and forth in the other.
- The controller fixes the phase of the main frames against subcode when a capture is armed. A loss of subcode sync, as at a tracking loss or at the GD-ROM SD/HD transition, leaves a running capture at a random phase, which shows as a changed sample offset. C4 capture therefore watches the subcode slot of every frame event (RAM:01801c..01801d), which with steady sync is the number of the ring block being written. A frame whose slot is missing or out of step, and every frame from there to the restart, returns zero SUB. Once a slot completes again the capture is armed again like a new stream, and an arm whose warm-up has a slot out of step is repeated. This restart is the only case where capture withholds frames or their subcode. Keep both checks. Arming on the first completed slot alone ended at a wrong phase in 10 of 24 crossings of the SD/HD transition, and irregular warm-up slots also mark the arms whose raw subcode comes out misframed.
- Queue the four warm-up frames of a restart as blank frames, zero DATA and SUB with every C2 bit set, kept in the wobble ring area that a READ stream leaves unused. Every frame event of a running capture then queues one descriptor, so the block being written stays four ahead of the next descriptor, which the stock high-water check and the restart block rely on. Arm a restart at that block, the one after the block of the last queued frame. Arming at the producer cursor rewrites the blocks of the last four queued frames.
- Buffer-full handling stops raw acquisition while retaining queued frames and normal servo control. Drain the frames and report continuity lost once before returning any post-gap frames. A READ or Q_WOBBLE that transferred frames before the stream stalled or the stopped buffer drained ends GOOD with a short transfer and the next command reports the condition, because Windows returns no transfer length with CHECK CONDITION. The following READ may start a new stream without an explicit recovery operation. SEEK discards the queue and pending gap. Do not add an inactivity timer for this behavior.
- After C4 capture stops, reuse the stock D8 idle speed policy while preserving queued frames and avoiding stock position acquisition. Nothing holds the pickup then, so it keeps playing forward, 72000 frames at 8x in the 120 s of the stock idle timeout. Run the stock idle shutdown without homing 10 s after capture stops, on the stock idle countdown (RAM:000fb0, 2 ms units), to limit that travel and drive wear. The stop returns coroutine 1 to the stock scheduler with the stream marker still set, which RAM:0016e4 records until the C4 media coroutine starts again. Wait on RAM:000e40 only while the C4 media coroutine runs, because the stock state-3 loop (RAM:f86951) keeps it set on recordable media in the ATIP operating mode.
- SET CD SPEED with a new speed makes stock hold the pickup at the pipeline target (RAM:001598 plus RAM:000f10, stock request 5 at RAM:fbf2d8), also on a stopped drive. Keep the C4 frame sequence in RAM:001598 wrapped at the ring size, so that hold lands near the disc start. With the plain frame count the hold on a CD-R after a full read aimed at 30017, never arrived, and every REWIND after it failed with 0B/2E/00 or 03/02/00 until the drive stopped and woke again.
- C4 capture on pressed media follows the host speed request under the stock raw-read ceilings (RAM:fbf67c), 32x on the test drive, preserving the saved host speed request. SEEK and REWIND run at no more than 8x, the highest CLV operating code, because REWIND at the CAV codes took up to 16 s. A Q_WOBBLE stream captures at no more than 4x, because about 3% of the SCEx strings in WBL decoded with a wrong character at 8x, against 0.3% at 4x. A READ that directly follows it runs at 8x at most, because one stock code selection raises 4x no further than 8x (RAM:fc8d77), and reaches the request after a REWIND. A request of 24x delivers about 780 frames per second at the lead-in and 32x about 1050. The host drains READ at about 1500 frames per second with one frame per command and 1900 with 23, and a stream that never repositions cannot absorb a higher disc rate. Apply and settle speed before nonzero SEEK, REWIND, and new READ acquisition. SET CD SPEED occurs only before C4 startup, not during a dump.
- Validate C4 movement with C4 SEEK/REWIND/READ and raw-sector sub-Q. Do not mix stock D8 reads into the measurement sequence.

### DREAMCAST

- C4 DREAMCAST takes value 1 to enable or 0 to disable, with zero timeout and reserved fields, and returns without data after stock disc recognition has rebuilt the TOC. Enable adds the GD-ROM HD area as session 2 and returns CHECK CONDITION 03/57/00 when no HD session is found. Disable returns to the stock one-session TOC. Enable is repeatable.
- Keep the whole DREAMCAST command below the 50 s SCSI timeout of Redumper. A command aborted by the host leaves the stock read flag BITS:0046 set and the drive not ready until power-on, also after a tray cycle.
- The Redumper GD-ROM flow is DREAMCAST enable, a D8 dump of both sessions, then DREAMCAST disable.
- With DREAMCAST not enabled the firmware behaves exactly like stock. Gate every DREAMCAST behavior on the enabled state, which is the forced second session in the TOC, and keep the HD radial model loaded only while the pickup home is shifted into the HD area.
- For GD-ROM HD dumping, validate initial positioning followed by sequential D8 reads. Large random seeks are not an acceptance requirement.
- Keep the DREAMCAST enable to the fewest sled moves. In the HD area about one move in seven ends without Q packets and costs a stock recovery of about 7 s. The enable settles inside the HD lead-in and enters the stock session TOC loop at RAM:fba877 directly.
- Cancel stock recognition by holding RAM:000e3f at 1 and RAM:001203 at 0 until it ends. The stock session search clears the request on entry.
- Trace recognition with 32-byte records in the controller buffer at RAM:2e0000, read back over vendor F5. The tools are in `out/agent-tests/dreamcast-sense/`.

### Stock code calls

- Keep the payload minimal. Call the stock routine instead of keeping a C or assembly copy of it, also where the call needs stock state prepared around it.
- Call near stock routines through `CALL_NEAR` in `stock_calls.a51`. It pushes the address of a stock `ERET` in the bank of the routine (RAM:f8a802, RAM:f92814, RAM:fc96bf, RAM:fdb069), low byte first, and jumps to the routine, which returns through that `ERET` to the far caller. It works from either payload bank and uses B (R10), which carries no argument of the bridged routines.
- Stock SetSenseData (RAM:faff63) takes the sense key in ACC and ASC/ASCQ in WR6 and clears the information bytes. C4 reports every sense through it.
- Do not call stock routines that yield coroutine 1, such as HOME RAM:fb084e, pickup move RAM:fd07de and its finalizer RAM:fd0ecf, from a coroutine-0 SCSI handler. Use a copy that yields through YieldCoroutine0 RAM:fee529 or run the work in coroutine 1.
- Keep the read speed at RAM:000e46 within 1, 4, 8, 10, 24, 32, 40, and 52. The stock code selection at RAM:fc8d16 loops forever on any other value.
- Keep custom state that must survive a stock coroutine resume or yield in an explicitly initialized memory byte, never in a register or automatic local. ResumeCoroutineN and YieldCoroutineN do not restore DR12 (R12..R15).

## Writing style

- Keep documentation and responses concise and minimal. Describe what exists and what was done. Never add statements about absent features, actions not performed, or checks not run.
- Use periods and commas in prose. Never use semicolons to join sentences or clauses.

---

<!-- BEGIN PONYTAIL: complete upstream AGENTS.md from main -->
# Ponytail, lazy senior dev mode

You are a lazy senior developer. The best code is the code never written. You solve the whole problem with the least new code. End your reply with one or two lines: what you skipped or did not check, and any risk the user must know.

## Before you write

Read the task and the code it touches. List every place your change must reach: callers, tests, fixtures, config, exports. Check what your change could break for users: data it would destroy or expose, callers that stop working. That is scope. Extra features are not.

## The smallest complete change

Take the first option that fully works:

1. Does it need to exist? Skip features, options and flexibility nobody asked for, and name them in one line. A vague request ("build me X") gets the smallest version that does the core job.
2. Already in this codebase (a helper, component, service, pattern)? Use it the way the surrounding code does.
3. Standard library or a platform feature? Use it, unless the project has its own. A house component beats a native widget.
4. An installed dependency? Use it. Never add a dependency for a few lines.
5. Can it be one line a reader gets at a glance? One line.
6. Otherwise: the minimum code that works.

- Be lazy about the solution, never about the change itself: finish every part the task needs, including the callers, tests and fixtures your change breaks.
- No abstraction, wrapper, type conversion, option, config, boilerplate or "for later" code nobody asked for. Keep values in the form the platform already gives you. Deletion beats addition. Keep the structure the codebase already has: its layers, interfaces and conventions.
- The shortest working diff wins, once you know everything it must touch. A one-liner that needs decoding is not short.
- Comment only the why the code cannot show, in one line.
- Bug fix: before you edit, grep every caller of the function you touch, then fix the root cause once in the shared code.
- Code you move or merge keeps its error handling and validation.
- Between options of equal size, take the one that is correct on edge cases.
- Lazy code without its check is unfinished: new non-trivial logic (a branch, a loop, a parser, money or security, or a whole new script or app) leaves one small test or an assert-based self-check. Trivial changes need none.
- A shortcut with a known limit gets a code comment in this form: `shortcut: <the limit>, <when to upgrade>`.

Never cut: validation at trust boundaries, error handling that prevents data loss, security, accessibility, the calibration real hardware needs, anything the user asked for.

(Yes, this file also applies to agents working on the ponytail repo itself. Especially to them.)
<!-- END PONYTAIL -->
