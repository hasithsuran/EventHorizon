# ADR 0014: Virtual ECU firmware on a custom RV32 emulator written in C

- **Status:** Proposed — deferred (future work; start with the power
  controller service)
- **Date:** 2026-12-04

## Context

The services replicate ECUs (master control, and later power, REMS, …), but
their logic is Qt application code, not firmware. To test real embedded
code, some services should run firmware on small virtual ECU hardware.

QEMU emulates a few space-grade processors (LEON3, the RAD750's PowerPC 750
core, Zynq UltraScale+), but mostly without the boards' peripherals. Only the
Zynq model has a CAN controller that can reach `vcan0`. QEMU is also hard to
drive from a shared simulation clock.

## Decision

Proposed, in stages:

1. **Split each ECU service into layers**: firmware (plain C, no Qt, no heap,
   tick-driven), a HAL interface (CAN, timer tick, pins), virtual hardware
   implementing the HAL, and the service shell (process, logging, IPC). New
   services, starting with the power controller, use this layout from the
   start. NASA's F´ or cFS frameworks are candidates for the firmware layer.

   ```
   ┌──────────────────────────────────────────────┐
   │ Service shell: process, logging, IPC,        │  C++: Qt, ZeroMQ, spdlog
   │ services.sh integration                      │
   ├──────────────────────────────────────────────┤
   │ Virtual hardware: SocketCAN controller,      │  host implementation of the HAL,
   │ timers, GPIO/ADC, emulated EEPROM            │  or the RV32 emulator (stage 3)
   ├──────────────────────────────────────────────┤
   │ HAL interface: CAN TX/RX, tick, pins         │  plain C interface
   ├──────────────────────────────────────────────┤
   │ Firmware: register map, protocol, monitors   │  C: no Qt, no heap, tick-driven
   └──────────────────────────────────────────────┘
   ```

   Only the shell knows about processes, IPC and logging; the firmware sees
   only the HAL, so the same firmware runs on the host HAL or on the
   emulator.
2. **Add a simulation clock** shared by the services and SimFy, so firmware
   timing, CAN timeouts and physics run on one simulated time (pause,
   faster than real time, reproducible runs).
3. **Write a small RV32IM emulator in C** (C11/C17, static library in
   `libs/`), with `Zicsr` and machine-mode traps. Peripherals of our own
   design: flash/RAM, timer and interrupt controller, UART, CAN controller,
   GPIO/ADC, watchdog. The core does no I/O: peripherals call host callbacks
   (CAN TX, UART, log) that the C++ service shell implements with SocketCAN,
   spdlog, ZeroMQ and the simulation clock. The shell steps the CPU a number
   of cycles per simulation tick. The same firmware then runs natively
   against the HAL, or emulated.

Implementation notes for the emulator:

- Do arithmetic on `uint32_t`; special-case division by zero and
  `INT32_MIN / -1`; mask shift amounts; write arithmetic shifts explicitly;
  trap on unaligned or out-of-range access.
- Build with strict warnings and ASan/UBSan in Debug; pass `riscv-tests`
  before trusting the CPU.
- Firmware is built with the Debian RISC-V cross compiler, with our own
  linker script, startup code and HAL headers.

## Consequences

- Firmware can be tested at the instruction level, with full tracing and
  deterministic timing.
- Radiation effects can be simulated by flipping bits in memory and
  registers, to test the firmware's error checking, watchdog and recovery.
- The C API can be driven from Python (`ctypes`/`cffi`) for tests.
- RISC-V matches where space computing is heading (Gaisler NOEL-V, NASA
  HPSC), but the virtual MCU is our own design: firmware is not tied to a
  real part, and moving to flight hardware needs a new HAL.
- Significant effort: the CPU core is days to weeks, the peripherals and
  firmware SDK more.

## Alternatives considered

- **QEMU, Zynq UltraScale+ (`xlnx-zcu102`)**: CAN bridges to `vcan0` out of
  the box, but the emulator runs on its own time and is a separate process
  to manage.
- **QEMU, LEON3 + RTEMS**: ESA flight heritage, open toolchain, but no CAN
  controller in QEMU's LEON3 machine; one would have to be added.
- **RAD750 (Curiosity's computer)**: QEMU has only the PowerPC 750 core on an
  unrelated board, and the flight OS (VxWorks) is commercial; full models
  exist only in commercial tools (Wind River Simics).
- **Emulator in C++**: fits the codebase, but C keeps the emulator low-level
  and explicit, easy to bind from Python, and in the same language as the
  firmware SDK.
- **No emulator, firmware only on the host HAL**: stage 1 already gives most
  of the value; the emulator adds timing realism and fault injection.
