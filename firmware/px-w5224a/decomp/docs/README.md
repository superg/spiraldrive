# Reconstruction documentation

This directory contains the cross-program specifications and workflow needed
to reconstruct PX-W5224A firmware 1.04 as compilable C/C++ and generate
alternative images.

The canonical program-level reverse-engineering state is stored in project
`ghidra/gplextor`, programs `/validated/MONT_104.bin` and
`/validated/read_memory_ff0000.debug`. Function boundaries, symbols, types,
signatures, comments, references, bookmarks, and translation-unit ownership
must be read from and updated in Ghidra. Documentation here records image/build
rules, cross-program conclusions, reconstruction policy, and unresolved
hardware questions.

## Start here

1. [C_RECONSTRUCTION_STATUS.md](C_RECONSTRUCTION_STATUS.md): decompilation and C/C++ acceptance
   rules, ABI rules, and source data model.
2. [COMPILER_IDENTIFICATION.md](COMPILER_IDENTIFICATION.md): original-toolchain evidence and the
   selected C251 configuration.
3. [W5224A_FIRMWARE_FORMAT.md](W5224A_FIRMWARE_FORMAT.md): image layout, checksum, and generator
   requirements.
4. [FIRMWARE_MEMORY_LAYOUT.md](FIRMWARE_MEMORY_LAYOUT.md): linker, packer, recovery-hole,
   volatile-memory, and absolute-address ownership.
5. [HARDWARE_PLATFORM.md](HARDWARE_PLATFORM.md): confirmed LC898095 platform facts and neutral
   MMIO/SFR policy.

## Subsystem references

- [D8_LEADIN_ANALYSIS.md](D8_LEADIN_ANALYSIS.md): negative-D8 acquisition, lead-in selection, and
  C2 cursor behavior.
- [FIRMWARE_UPDATE_ANALYSIS.md](FIRMWARE_UPDATE_ANALYSIS.md): READ/WRITE BUFFER, staged-image validation,
  runtime interrupt ownership, flash programming maps, activation, and recovery.
- [BUILD_MILESTONE.md](BUILD_MILESTONE.md): reconstructed firmware entry and link model, toolchain,
  and packaging contract.
- [YORK_107_D8_LEADIN_ANALYSIS.md](YORK_107_D8_LEADIN_ANALYSIS.md): PX-W4824A York 1.07 signed
  descriptor-position defect behind `firmware/px-w4824a/york-107.json`.
