# C/C++ reconstruction status

PX-W5224A firmware 1.04 has accepted C implementations for all 1,717 canonical
functions. Exact functions, bodies, data objects, symbols, types, signatures,
comments, and references are authoritative in Ghidra project
`ghidra/gplextor`, programs `/validated/MONT_104.bin` and
`/validated/read_memory_ff0000.debug`. Each C implementation carries a compact
machine-readable entry tag of the form `/* RAM:xxxxxx */`.

The 1,717 unique compact C address tags match the 1,717 function entries in
canonical Ghidra. Extra source occurrences are host and target variants at the
same canonical address. Ghidra plate comments hold per-function ABI, behavior,
confidence, and validation evidence. Ghidra `unit:*` function tags record the
subsystem partition, with `placement:reviewed` for evidence-backed assignments
and `placement:candidate` for direct-caller propagation still to be reviewed.

## Validate the baseline

With Ghidra closed, validate the stored project read-only:

```sh
GHIDRA_HOME=/path/to/ghidra \
    tools/validate_canonical_ghidra_project.sh \
    PROJECT_DIR gplextor --prepared-baseline
```

This checks both source hashes, the fixed language, project layout, memory
maps, coverage, checksum, function/tag/ABI totals, graph and data-reference
totals, risk gates, indirect tables, runtime overlays and interrupt routing,
and fixed-language semantics. Omit `--prepared-baseline` after intentional
reconstruction work changes mutable names or signatures.

Complete C coverage does not mean every decompiler inference is automatically
correct, the original compiler is known, undocumented hardware fields have
physical names, or a compiling/checksummed image is safe.

## Processor and ABI rules

- Parameters and returns may occupy function-specific registers, condition
  flags, or caller stack slots.
- Hardware return-address pushes are omitted from the decompiler stack model;
  explicit byte, word, and dword stack operations remain real.
- Inspect instructions and P-code around dynamic `@SPX`, shared tails,
  non-contiguous bodies, thunks, coroutine `ERET`, and flag-return helpers.
- Leave a mixed or composite ABI unforced until its source adapter can
  represent it faithfully.

## C/C++ data representation

Multi-byte firmware values are big-endian unless instructions prove otherwise.
Use distinct source types or accessors for CPU near pointers, CPU 24-bit far
pointers, controller-buffer addresses, SFR/bit references, and recovery flash
programming aliases. A 24-bit controller address is not necessarily a CPU
pointer.

Preserve volatile access order for SFRs, controller ports, flash aliases,
interrupt-shared state, and hardware/coroutine-polled state. Inherited 8051 SFR
labels are not evidence of LC898095 physical roles; use neutral names until
hardware evidence exists.

Use byte-exact packed records only with compile-time size and offset checks.
For rings and queues, preserve element size, capacity, cursor units, wrapping,
sentinels, and producer/consumer ownership. Model phase-reused RAM with explicit
lifetime views or unions: a broad clear/copy does not prove adjacent state is
one array, and overlapping views do not necessarily coexist.

The recovery capture's three routines copied to physical `RAM:000800` are
mutually exclusive images and must remain separate overlay/build units.

## Decompilation acceptance

Work directly from the canonical Ghidra database through the interactive
decompiler and references. Do not retain a bulk pseudocode mirror. Before
accepting a function as translation input:

1. Match its entry and body intervals to canonical Ghidra.
2. Reject decompiler failures and instruction-listing fallbacks.
3. Check inferred parameters against custom storage, callers, initial register
   writes, condition flags, and explicit stack operations.
4. Reject implausible stack arrays or overlapping locals; specifically recheck
   `RAM:fb7d5a`, which once produced a synthetic 252-byte local.
5. Preserve qualified address spaces, volatile ordering, integer widths,
   signedness, byte order, wrap behavior, and overlapping lifetimes.
6. Keep unproven physical meanings and units neutral.

Any temporary pseudocode or disassembly extracts are disposable views. The
accepted maintained output is the reviewed C implementation plus its compact
address tag and the supporting evidence retained in Ghidra.

## Source and image acceptance

Each translated function needs one compact address tag, a reviewed ABI
boundary, behavioral or simulator-backed tests, explicit volatile accesses
where required, and recorded unresolved assumptions. Native ABI and validation notes belong in Ghidra plate
comments or focused subsystem documentation, not in a parallel manifest.

## Matching claims

Track these claims independently:

1. **Behavioral match:** tests reproduce outputs and state transitions.
2. **Function-byte match:** a candidate toolchain emits an identical bounded
   routine at the intended address.
3. **Image match:** code, tables, placement, padding, header, and checksum all
   match.

Image generation must follow `W5224A_FIRMWARE_FORMAT.md`. A valid checksum is
not evidence of equivalence or safe execution. Flash testing requires explicit
authorization and a verified recovery route.
