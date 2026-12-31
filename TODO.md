# Roadmap & Possible Improvements

Tracked enhancements, known limitations, and queued follow-ups for Mac-on-Linux on modern Book3S-32 Linux KVM-PR.

## Queued Polish & Distribution
- **G4 Linux App Store / first-run onboarding wizard**: Turnkey launcher and guided first-run flow so users can supply their own Mac OS 9 / OS X media and launch without manual CLI setup.
- **Documentation & `--osx` launcher integration**: Add a first-class `--osx` mode to `mol/session` (currently Mac OS 9 NewWorld only) and document OS X guest setup in `README.md`.

## Mac OS X (`--osx`) Performance & Compatibility
- **Unlock >192 MiB guest RAM for OS X**: Mac OS X 10.4.6 Tiger is rock-solid at `ram_size: 192` in full G4 + AltiVec mode, but consistently panicked right after `BSD root` mount at `ram_size: 256` (`0x10000000`). Investigating this boundary will allow 256–384 MiB guests for Leopard (10.5) and Mountain Lion PPC (10.8).
- **Reclaim ~20–25% CPU overhead from `bootx/accel/kvm.c`**: Currently `no_inst_replacements: yes` is required for OS X stability (keeping only the `_bcopy_physvir_32` patch). Enabling `inst_replacements()` shaved ~24% off Tiger boot time (2m31s → 1m55s) but panicked once `WindowServer`/userspace started across all tested variants (`0xFFFF9000`, `0xFFFFF000`, `mtsrin` disabled, and SPR-only). Root-causing why XNU faults with the KVM magic-page instruction patcher could recover that ~20–25% CPU overhead.
- **Virtual disk (`ablk`) I/O throughput**: Heavy disk workloads (such as decompressing `.pkg` archives during an OS X DVD install) are bottlenecked by single-request `ablk` I/O on a single G4 core. Batching or async queue improvements could speed up OS X disk-heavy workloads.
- **OS X 10.5 (Sorbet Leopard R15) & 10.8 PPC (ML-PPC Beta 1)**: Validate `bootx`, `oftree.x`, and `mods2.mkext` (`MolPE`, `MolBlockDriver`, `MolHID`, `MacOnLinuxVideo`) against Darwin 9.x and 12.x kernels.
