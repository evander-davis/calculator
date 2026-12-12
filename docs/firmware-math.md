# Firmware floating-point behavior

The firmware uses compiler `libm` for scientific functions, exponent scaling,
comparisons, and conversions. Pico's optimized `ldexp` treats subnormal inputs
as zero-range values and flushes subnormal outputs. Its optimized `sin`, `log`,
`pow`, and `hypot` paths also assume that range. Replacing only `ldexp` would
therefore leave calculator results dependent on the platform.

The RP2350 DCP itself flushes subnormal operands and results. This is documented
in the [RP2350 datasheet, section 3.6.2.9](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=113).
For normal values, the standard DCP arithmetic sequences round to nearest with
ties to even. The firmware preserves that acceleration through
`firmware/dcp_math.cpp`:

- Binary arithmetic uses DCP only when both inputs are normal. Any zero or
  subnormal hardware result is recomputed with the compiler's software helper.
- Square root uses DCP only for positive normal inputs, whose roots are always
  normal. All other inputs use compiler `sqrt`.
- Zero, subnormal, infinity, and NaN inputs bypass DCP arithmetic. Comparisons
  and conversions always use compiler implementations.
- The SDK's interrupt-safe DCP assembly is reused under private symbols, so
  linker wrapping cannot bypass these guards. The adapter is excluded from LTO.

`CALC_USE_GUARDED_DCP=OFF` selects an all-compiler reference build. Guarded DCP is
also disabled for non-RP2350 targets, RISC-V, and the hard-float ABI. The default
RP2350 Arm softfp ABI passes AEABI operands in integer registers; the emitted
wrapper calls and fallback branches were checked in ARM disassembly.

Single-precision arithmetic uses the Cortex-M33 FPU with the SDK's default
rounding mode and flush-to-zero disabled. The firmware does not change these
floating-point control settings. The DCP path assumes the same default
round-to-nearest mode.

Pico `printf` remains selected. Calculator numbers use the allocation-free
portable `format_number` implementation, including full-precision stored
expressions, rather than Pico's limited floating-point formatting.

## Verification and size

`calc_firmware_math_tests` links the real dispatch implementation with a host
model of the documented DCP flush behavior. It checks every binary power and
adjacent values, 100,000 random operand pairs, normal-to-subnormal cancellation,
rounding to minimum-normal, overflow, nonfinite inputs, and signed zeros. Its
667,950 checks pass with address, undefined-behavior, and float-cast-overflow
sanitizers. This verifies dispatch logic, not the physical DCP.
An independent review also passed 312,040 adversarial checks emphasizing
arbitrary-mantissa cancellation at every normal exponent, multiplication near
underflow, random subnormal operands, signed results, and tiny square roots.

The linked ARM build contains compiler `frexp`, `ldexp`, and `scalbn`, guarded
arithmetic wrappers, private DCP sequences, and real libgcc fallback helpers.
Disassembly confirms that subnormal normalization inside `frexp` and `scalbn`
passes through guarded multiplication. Scientific functions do not reference
Pico's flush-to-zero implementations. No formatter, dispatcher, or linked
math-library call path to heap allocation was found; the firmware's existing
startup queue initialization still uses `calloc`.

The 2026-10-01 rebuild, including graph range fixes, 17 scalar distributions,
the conservative Solver, lazy piecewise/TEST operations, adaptive finite
integration and derivatives, bounded local extrema, six real hyperbolic functions, searchable Catalog, the
E-variable correction, full bitmap-font refresh, session persistence and shared evaluation limits,
used GCC 15.3.1,
Pico SDK 2.3.1, `MinSizeRel`, core LTO, and double precision. These same-source
builds produced the following linker memory-region totals:

| Math selection | Flash | RAM |
| --- | ---: | ---: |
| Compiler reference | 194,544 bytes | 280,296 bytes |
| Guarded DCP | 195,440 bytes | 280,328 bytes |

The guarded configuration adds 896 bytes of flash and 32 bytes of RAM to this
compiler reference build.

The wrapper stack frames are 24 bytes for binary arithmetic and 16 bytes for
square root, excluding callees and interrupt state. The SDK linker places
compiler math-library code in RAM, which is included in these RAM totals.

No RP2350 board was attached. Hardware execution, FPU control-register state,
worst-case stack use, and any speed improvement remain to be measured on the
device. These cross-builds and host tests do not establish hardware timing.
