# Emu80 MCP server

Embedded **MCP (Model Context Protocol)** server that lets AI assistants (Claude
Code, Claude Desktop, etc.) attach to a **running** Emu80 instance and drive
debugging and reverse-engineering tasks for Soviet-era home computers.

## Transport

**Streamable HTTP on `127.0.0.1` only** (default port `MCP_SERVER_PORT` = 19781,
defined in `McpServer.h`). Runs as a background thread inside the GUI app.
Security: loopback-only (full memory write access).

Client setup (Claude Code):

    claude mcp add --transport http emu80 http://127.0.0.1:19781/mcp

## Architecture

All emulator access is marshalled onto the main thread via `mcp::Run()` using
`std::mutex` + `std::condition_variable` (cross-platform C++17). Tools are thin
wrappers over existing emulator objects:

- `g_emulation` → `getCurrentPlatform()` — Platform access
- `Platform` — CPU, memory, keyboard, disks, renderer, debugger
- `Cpu8080Compatible` / `CpuZ80` — registers, stepping
- `DebugSession` (`Platform::getDebugSession()`) — run control and breakpoints
  (`BreakpointManager`); MCP acts as the client `DC_EXTERNAL`
- `CrtRenderer` — screen capture, text screen

## Build

Qt 6 with MinGW (primary):

    qmake src/Emu80qt.pro
    mingw32-make -j4

Qt builds include MCP by default. Pass `MCP_SERVER=0` to qmake to omit it.
Both builds produce `Emu80qt`. The listener is off by default. Enable it in
System settings and restart, or use `--mcp` for one run. `--mcp-port N`
enables it on port 1–65535. `--no-mcp` overrides both options and settings.
Use the same port in the client URL.

Third-party headers vendored under `3rdparty/`:
- `nlohmann/json` v3.11.3 (MIT)
- `cpp-httplib` v0.18.3 (MIT)
- `stb_image_write.h` v1.19 (public domain)

## Tools (24 total)

All numbers: JSON integer = decimal, JSON string = hex by default
(prefix `0x` = hex, `0o` = octal, leading `0` = decimal).

When the CPU is stopped, `cpu_state`, `debug_step`, `emu_run_to`, `emu_run_for`,
`kbd_send` and `kbd_text` return `stop_reason`: `break` (debug_break or Alt-D),
`breakpoint` (with `breakpoint_id`), `step` (step into/over/out, run to), `timer`
(emu_run_for), `halt` (HLT with "debug on HLT"), `illegal` (illegal instruction
with "debug on illegal instruction").

### System state

| Tool | Params | Description |
|------|--------|-------------|
| `cpu_state` | — | Registers (AF/BC/DE/HL/SP/PC), flags (S/Z/H/P/N/C), IFF, Z80 alt regs, instruction at PC, breaked/paused state, cpu_ticks since reset. 6502: registers a/x/y/s/p/pc, flags N/V/B/D/I/Z/C |
| `regs_set` | `af`/`bc`/`de`/`hl`/`sp`/`pc`/`psw`/`iff` (+ Z80: `af2`/`bc2`/`de2`/`hl2`/`ix`/`iy`/`i`/`r`/`im`), single flags (8080: `s`/`z`/`ac`/`p`/`c`, Z80: `s`/`z`/`h`/`p`/`n`/`c`) | Set registers (requires breaked), returns all registers |
| `sys_info` | — | Server info, platform name, CPU type/frequency_hz, breaked/paused state, speed factor, available platforms |

### Execution control

| Tool | Params | Description |
|------|--------|-------------|
| `emu_run` | — | Resume execution (skips BP at current PC) |
| `emu_run_for` | `ms` (1–60000) | Run for N ms, stop on timer or breakpoint. Returns full cpu_state |
| `debug_break` | — | Pause CPU (also exits paused state). Idempotent |
| `debug_step` | `mode` (`into`/`over`/`out`/`skip`), `timeout_ms` | Single-step. `out` runs until the current subroutine returns, `skip` advances PC without executing |
| `emu_run_to` | `addr`, `timeout_ms` | Run until addr (temporary breakpoint; current PC = full loop); other breakpoints may stop earlier |
| `emu_reset` | — | Cold reset |
| `emu_load` | `file`, `autorun` (default true), `break_after_load` (default false) | Load file into emulator. If break_after_load: stop + cpu_state |
| `switch_platform` | `platform` | Switch to another platform (name from sys_info) |

### Memory & ports

| Tool | Params | Description |
|------|--------|-------------|
| `mem_read` | `addr`, `len` (default 64, max 4096), `device` | Read memory range, hex dump + ASCII. `device`: memory from mem_devices (default: CPU address space) |
| `mem_write` | `addr`, `data` (hex string), `device` | Write bytes to memory (max 4096) |
| `mem_devices` | — | Memories for mem_read/mem_write: `cpu`, Ram/Rom objects, devices with `debugName` in conf; with sizes |
| `devices_info` | — | Debug info text of platform devices (DMA, CRT, PIC, FDC…) |
| `port_read` | `port` (0–255) | Read single byte from I/O port |
| `port_write` | `port` (0–255), `value` | Write single byte to I/O port |
| `disasm` | `addr` (default PC), `count` (default 16, max 64) | Disassemble instructions |

### Breakpoints

| Tool | Params | Description |
|------|--------|-------------|
| `bp_list` | — | List all BPs (exec, data, port) with id/enabled/owner (ui/mcp)/hitCount (total hits)/skipCount/remaining (hits to skip before the next stop)/comment |
| `bp_set` | `addr`, `type` (`exec`/`write`/`read`/`access`/`port_read`/`port_write`/`port_access`), `skipCount`, `comment` | Add or configure breakpoint. `exec` = code; `write`/`read`/`access` = memory; `port_*` = I/O ports |
| `bp_remove` | `addr`, `type` (optional filter) or `id` | Remove BPs at addr. With type: selective removal; with id: one BP |
| `bp_enable` | `id`, `enabled` (default true) | Enable/disable a BP; a disabled BP neither stops nor counts hits |
| `bp_clear` | — | Remove ALL breakpoints |

### Screen

| Tool | Params | Description |
|------|--------|-------------|
| `screen` | — | Capture display as PNG (MCP image content block) |
| `text_screen` | — | Return text screen (UTF-8). Only on text-mode platforms |

### Keyboard

| Tool | Params | Description |
|------|--------|-------------|
| `kbd_send` | `keys` (array), `action` (`press`/`release`/`tap`), `duration_ms` | Press/release/hold keys. `tap` blocks until done or breakpoint |
| `kbd_reset` | — | Release all virtually pressed keys. Also stops KbdTapper |
| `kbd_text` | `text` | Type a string via KbdTapper (platform-dependent). Blocks until done or breakpoint |
| `mouse` | `x` (Vector, Korvet 0-511, Specialist, Orion 0-383, Orion 480-mode 0-479, ZX Spectrum 0-255), `y` (0-255, ZX Spectrum 0-191, upward), `buttons` (bit 0 left, 1 right, 2 middle; held until the next call with `buttons`), `wheel` (steps, -127..127) | Platform mouse (Orion: ports F76C-F76F; Vector: KTSerg controller on port D4h; Specialist: adapter on the PPI at F000h, ports F004/F005; Specialist-MX2: second PPI, ports FFE4h/FFE5h; Korvet: Microsoft serial mouse on the i8251; ZX Spectrum: Kempston Mouse on ports FADF/FBDF/FFDF). Optional, off by default (`CFG_MOUSE`). The Specialist, Korvet, Orion and ZX Spectrum mice report movement only: `x`/`y` set a virtual pointer (screen center after reset), the program gets the offset from its previous position. All parameters optional; returns the controller state. The wheel is unused on Orion. On ZX Spectrum it requires the wheel option (`CFG_MOUSE_WHEEL`): a 4-bit counter in FADFh bits 4-7, wraps mod 16 (steps beyond ±7 between reads alias) |

### Disks

| Tool | Params | Description |
|------|--------|-------------|
| `disk_attach` | `drive` (A–D or HDD), `file` | Mount disk image |
| `disk_detach` | `drive` (A–D or HDD) | Eject disk image |

## Threading

```
HTTP worker thread                    Main thread
------------------                    -----------
parse JSON-RPC request
build lambda capturing [&]
mcp::Run(fn):
  push command to queue
  wait on condition_variable ──────►  Emulation::mainLoopCycle()
                                       mcp::ProcessPendingCommands()
                                         cmd->fn()  // safe: Platform, CPU, etc.
                               ◄────    notify condition_variable
(fn has run; read results)
serialize JSON-RPC response
```

## Layout

    mcp/
      README.md
      McpMarshal.h         C++17 thread marshalling API
      McpMarshal.cpp       implementation
      McpServer.h          CMcpServer (PIMPL) + MCP_SERVER_PORT + g_McpServer
      McpServer.cpp        HTTP listener, JSON-RPC dispatch, all tools
      3rdparty/
        json.hpp           nlohmann/json v3.11.3
        httplib.h          cpp-httplib v0.18.3
        stb_image_write.h  stb v1.19 (PNG encoder for screen tool)
