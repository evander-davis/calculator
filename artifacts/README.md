# Calculator build downloads

The [October 1 development build](development/2026-10-01/calculator-builds.zip)
includes the macOS arm64 emulator and four RP2350 tether firmware configurations
with the refreshed font. The emulator requires Homebrew SDL2 compatibility
libraries at `/opt/homebrew/opt/sdl2-compat`.

The default firmware image is `rp2350/double_min_size_guarded/calc_tether.uf2`
inside the archive. Each configuration also includes its BIN, ELF and HEX.
All 50 host suites passed in three configurations. The firmware was cross-built,
and the default UF2 payload was checked against its BIN. Physical board testing
is pending. The included `verification.json` records the inputs and checksums.

Archive SHA-256: `b6b3f2e1159b5660a869bb5a048de790a188ada12c50a405fa11fc2c107a3aa8`.

## Historical packages

The `emulator/` and `firmware/` directories preserve the July 2026 verified
runnable packages. Build current source under `out/`;
promote firmware only after its hardware acceptance checks. Generated
CMake trees, test executables, screenshots, object files, and local tool
installations are intentionally excluded from the repository.

## Emulator

`emulator/calc_emulator.exe` is the historical Windows x64 Release build.
Keep `emulator/SDL2.dll` beside it.
The build passed all three host test suites and was launch-tested from this
directory on 2026-07-10.

## RP2350 tether firmware

`firmware/calc_tether.uf2` is the July flashable Seeed XIAO RP2350 tether
firmware with the 16 KiB core-1 calculator stack. The matching flat flash image
is `firmware/calc_tether.bin`. The UF2 was flashed and hardware-tested on
2026-07-10.

## SHA-256

```text
F035C9C2A14EE8B06BCACCC95DC2F13A3B0B73FF32A7D93DF608CD678401FC1D  emulator/calc_emulator.exe
6D332BE1EF39C7F9E256BB080E82B8775C53BDE94D17588D7272FD340865DB7A  emulator/SDL2.dll
C747FD90C1CF9FC237039FF18F82A6C7D8A03DF975EE4845886A3A6F348F9B9F  firmware/calc_tether.bin
2862474D4D8A8CA208AC5DD2153D6CE70E2035333ECAC9CAC3B77BC2FA258060  firmware/calc_tether.uf2
```

Build new outputs under ignored `out/` directories, verify them, and copy only
the promoted emulator package or firmware image into this directory.
