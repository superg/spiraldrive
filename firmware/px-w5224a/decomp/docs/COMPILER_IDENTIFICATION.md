# Compiler and linker identification

## Conclusion

The original PX-W5224A firmware 1.04 compiler and linker are **not
identified**. Keil C251/L251 is the leading toolchain candidate because its
documented 251 source-mode, memory-model, register-allocation, and locator
features fit the emitted program. Those properties are compatibility evidence,
not provenance: other 80251 toolchains or a mixed C/assembly build could emit
the same architectural features.

No Keil name, compiler version, linker version, source path, object-module
name, or other identifying toolchain string has been found in
`data/W5224A104/MONT_104.bin` or the 64-KiB recovery capture
`data/read_memory_ff0000.debug`. The image header identifies Plextor's product,
revision, build date, and `MONT` payload only.

## Firmware evidence

Firmware 1.04 establishes these requirements for any candidate build system:

- Native MCS-251 source-mode code, including extended registers and 24-bit
  control transfers.
- A linked code/data image larger than 64 KiB, based at `RAM:f80000`, with
  executable code through `RAM:fef193` and fixed high-address data.
- Unprefixed native/source-mode extended instructions, including `EJMP`,
  `ECALL`, and `ERET`. A 251 binary-mode encoding would use the `A5` escape
  prefix instead.
- A deliberate mixture of `ECALL`/`ERET` and `LCALL`/`RET`, plus tail jumps,
  interrupt wrappers, and private coroutine stacks.
- Function-specific register parameter and return assignments. The prepared
  corpus records 1,350 proven implementation roles across 1,364 function
  records; this evidence does not form one global ABI.
- Near, bank-preserving far, and full-width address operations in the same
  program.
- Shared tails, duplicated library-like helpers, non-contiguous Ghidra bodies,
  and code whose behavior is partly expressed through condition flags.
- Absolute firmware tables, dispatch pointers, MMIO addresses, overlay/ROM
  entry points, and checksum placement.

The downloadable image alone cannot reveal whether individual routines came
from C, hand-written assembly, compiler runtime libraries, or separately
located modules.

The clean firmware 1.04 listing contains these decoded control-flow counts:

| Instruction | Count | Detail |
|---|---:|---|
| `ECALL` | 8,445 | 2,483 same-64-KiB-page, 5,941 cross-page, 21 indirect |
| `LCALL` | 1,590 | near calls |
| `ERET` | 988 | extended returns |
| `RET` | 705 | near returns |
| `LJMP` | 4,442 | long jumps |
| `EJMP` | 2 | extended jumps |
| `ACALL` / `AJMP` | 0 | absent |

Representative matched procedure classes are visible at instruction level:
`RAM:f84c6a` uses `LCALL RAM:f85583`, whose implementation returns with
`RET`; `RAM:f8493e` uses `ECALL RAM:f849cc`, whose implementation returns at
`RAM:f849de` with `ERET`.

## Why Keil C251 is a candidate

Keil's official C251 documentation describes native 251 source mode, code
spaces up to 16 MiB, near/far/huge object types, register parameters, multiple
optimization levels, global register coloring, reentrant functions, and the
L251 linker/locator's absolute placement and overlay facilities.

Application Note 116 is the strongest specific compatibility fingerprint:
under ROM(HUGE), ordinary procedures use `ECALL`/`ERET`, while eligible
`static` or explicitly `near` procedures use `LCALL`/`RET`. It also documents
`USERCLASS`/`CLASSES` placement as a way to permit near calls across modules.
That precisely accommodates the two procedure classes observed above, but it
still does not uniquely identify Keil.

Primary references:

- [Keil C251 product overview](https://www.keil.com/products/c251/c251.asp)
- [uVision C251 target options](https://www.keil.com/support/man/docs/uv4cl/uv4cl_dg_target251.htm)
- [uVision C251 compiler options](https://www.keil.com/support/man/docs/uv4cl/uv4cl_dg_c251.htm)
- [L251 linker/locator manual](https://www.keil.com/support/man/docs/l251/default.htm)
- [Keil application note 116: using near functions in ROM(HUGE)](https://www.keil.com/appnotes/files/apnt_116.pdf)
- [Keil application note 106: Writing Relocatable 8xC251Sx and 8x930Ax/USB Programs](https://www.keil.com/appnotes/files/apnt_106.pdf)

None of those compatible features is unique enough to identify Keil or a
particular release. Until emitted bytes from a period-correct compiler match a
distinctive set of firmware helpers, record the toolchain as unknown.

## Release chronology and toolchain prerequisite

The image date is 2006-04-10. The header uses MM/DD/YY: firmware 1.03 contains
the unambiguous date `12/17/03`, so 1.04's `04/10/06` cannot mean October 4.
Keil documented C251 v3.5 in 2002, while C251 v4 was publicly announced on
2006-05-03, 23 days after this firmware stamp. A late v3.x compiler is therefore
chronologically likelier, but v4 or pre-release access cannot be excluded.

The selected practical reconstruction toolchain is installed externally at
`C:/Keil_v5/C251`: C251 5.60.0.0, A251 4.69.13.0, L251 4.66.93.0, and OH251
1.47.0.0. The CMake build records executable hashes, versions, commands, objects,
maps, and listings under the build directory. No tool binaries or libraries are
committed. Legacy v3.x release material requires a valid license key.

Chronology references:

- [Keil C251 v3.5 newsletter, 2002](https://www.keil.com/product/newsletters/2002sp_keil.pdf)
- [Keil C251 v4 announcement, 2006-05-03](https://www.keil.com/pr/article/1092.htm)
- [Keil legacy C251 v3.x release/license note](https://www.keil.com/support/docs/1931.htm)

## Exact-match experiment

Exact matching starts with small, fully understood functions: `MinU8`,
`MinU16`, `MinU32`, `AbsoluteValueI16`, `MultiplyU32Low`, both packed-BCD byte
conversions, `ReadBigEndianU16`, `WriteBigEndianU16`, `ZeroMemoryWords`,
`CopyBytes16`, `CopyBytesWith8BitCount`, `CopyThreeBytes16`,
`CopySixBytesFar`, `SwapByteOrderInWords`,
`MapControllerRegisterIndexSkippingGap`, `IsBinaryMsfTupleValid`,
`DecodeAsciiHexNibbleOrZero`, `MapThreeFieldStatusCode`, and
`MapOperatingCodeToProfileIndex` (test all 256 `ACC` inputs).
`CopyThreeBytes16` has an identical 27-byte, 11-instruction body at the same
address in firmware 1.01 through 1.04. Each fixture keeps its verified register
ABI and integer widths.

`DivideS16WithRemainder` takes a signed dividend in `WR6` and divisor in `WR4`,
and returns the quotient in `WR6` and a dividend-signed remainder in `WR4`,
including the two's-complement `INT16_MIN / -1` result. Division by zero has
no established source-level contract, so the portable C harness excludes it.

A candidate matrix covers C251/A251/L251 and library revisions (licensed v3.x,
then v4), SOURCE plus ROM(HUGE) with BINARY and ROM(LARGE) as negative
controls, data models, optimizer levels, SIZE/SPEED, register coloring,
reentrancy, alias checking, source forms, `static`/`near` and module placement,
and library versus local helper bodies. Do not force the observed ABI with
assembly wrappers. Require multiple independent body/ABI matches and the
correct near/far caller graph before claiming a compiler-version match.

`tools/compiler_fixtures/fe19de/README.md` holds the `RAM:fe19de` fixture and
its C251 5.60 result.

## C251 5.60 reconstruction baseline

The reconstruction uses this explicit default compiler configuration:

```text
MODSRC ROM(HUGE) LARGE REGPARMS PARM251 OPTIMIZE(5,SIZE) CODE
```

This is a pragmatic modern-toolchain default, not a claim that the original
build used the same spelling or optimization level. `MODSRC` and `ROM(HUGE)`
match the native source-mode instructions, 24-bit code space, and mixed near
and extended calls. `LARGE` remains the best-supported data model because the
firmware routinely treats low-address application globals as external data;
the 19-function corpus also made its emitted total closest to the
original among C251 5.60's five data models. `REGPARMS` and `PARM251` make the
compiler's documented defaults explicit and agree with the recovered
register-argument conventions.

`tools/run_c251_optimizer_corpus.py` compares 19 independently bounded pure or
leaf-like functions against firmware 1.04. With the current source forms and
`LARGE`, the useful optimizer results were:

| C251 5.60 level | Candidate/original bytes | Mean similarity | Exact bodies |
|---|---:|---:|---:|
| O3 | 632 / 738 | 0.5564 | 2 / 19 |
| O4 | 628 / 738 | 0.5564 | 2 / 19 |
| O5 | 628 / 738 | 0.5564 | 2 / 19 |
| O6 | 611 / 738 | 0.5190 | 0 / 19 |
| O7 | 573 / 738 | 0.4290 | 0 / 19 |

O0-O2 emit much larger code than the original. O3 is therefore a credible
lower bound, not the best default. Keil's documented O4 switch and
common-subexpression passes fit the control-flow evidence, and O5 is the
highest level that preserves the two exact bodies:
`MapOperatingCodeToProfileIndex` (`RAM:f8f47a`, 111 bytes) and
`MapOperatingCodeToTransitionClass` (`RAM:f8f4e9`, 49 bytes). O6 changes both;
O7's tail merging and simplification also changes the characteristic shared
return shapes. O4 and O5 are indistinguishable on all 19 fixtures; relative to
O3, O4 shortens the current `IntegerSquareRootU32` source form by four bytes.
Consequently O5 is the uniform space-conscious reconstruction setting. The
build deliberately avoids per-translation-unit optimizer exceptions: source
and low-level adapters must express required behavior without changing the
global optimization level.

C251 5.60 documents no current code-generation difference between SIZE and
SPEED for this optimizer, and both produced the same fixture results. SIZE is
selected to record the reconstruction's firmware-size intent. Explicit
`REGPARMS PARM251` produced the same 628 function bytes as their implicit
defaults. Do not enable global `NOALIAS`, `REENTRANT`, O8/O9 linker packing, or
global register coloring without separate evidence; each changes semantics,
ABI, or whole-program layout beyond what this corpus establishes. Translation
units requiring native binary64 opt into `FLOAT64` individually.
