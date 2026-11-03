# 6502 CPU emulator library

Cycle-stepped MOS Technology 6502 / 6510 core by Andre Weissflog, used by
`src/Cpu6502.cpp`.

- Upstream: <https://github.com/floooh/chips>
- Version: commit `9e88298ce56319953ac7a43213a1120359f7a3a6`
- License: zlib, see `LICENSE-zlib` in this directory.

## Files

| File | Origin |
|---|---|
| `m6502.h` | `chips/m6502.h`, unmodified |
| `LICENSE-zlib` | `LICENSE`, unmodified |

`m6502.h` is a header-only library. `src/Cpu6502.cpp` defines `CHIPS_IMPL`
before including it, so no separate third-party source file is built.

## Updating

Take `chips/m6502.h` and `LICENSE` from the new upstream version, keep local
changes explicitly marked if any are introduced, and update the commit above.
