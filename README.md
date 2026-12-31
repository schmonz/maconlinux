# Mac-on-Linux (KVM-PR Minimal Fork)

A minimal, modernized fork of **Mac-on-Linux (MOL 0.9.73-SVN r171)** for running **Mac OS 9.2.2** on modern 32-bit PowerPC Linux (tested on a PowerBook G4 7447A 1.33 GHz running Linux 7.3.9) using mainline Linux **Book3S-32 KVM-PR** — with **no out-of-tree `mol.ko` kernel module**, **no root or `setuid`**, **ALSA audio**, **unprivileged user-mode NAT networking**, and **X11 desktop integration**.

## What Changed vs. Upstream r171

### Userspace (`src/`, `config/`)
- **KVM-PR backend by default** (`CONFIG_KVM=y`, `CONFIG_MOL=n`), built cleanly with modern GCC 15 / glibc 32-bit `time64`.
- **Unprivileged foreground execution**: removed root, `modprobe`, and `chmod u+s` requirements; uses relative runtime paths in a private per-user state directory.
- **KVM-PR runtime fixes**:
  - Paravirtualized magic page (`0xfffff000`) substitution for Mac OS 9's real-mode `lwarx`/`mfsprg0`/`stwcx.` spinlock (`src/cpu/kvm/mol_lock.h`).
  - Level-triggered external interrupts (`KVM_INTERRUPT_SET_LEVEL`).
  - Framebuffer dirty-log bitmap sizing and memslot unmap/remap ordering for live resolution switching.
- **Storage**: regular ISO CD-ROM image registration/eject and raw disk image handling.
- **ALSA audio**: `CONFIG_ALSA=y` with `snd_pcm_recover()` underrun recovery and `mollib/images/moldisk.dmg` (`MOLAudio` extension) staged automatically.
- **Unprivileged Ethernet**: `user -slirp nodhcp` packet driver taking an inherited Unix datagram socket connected to `slirp4netns` (`MOL_PACKET_FD`) — no `tun`, no bridge, no root.
- **X11 window close**: `WM_DELETE_WINDOW` routes host window-close / Cmd-W requests as Command-W inside Mac OS 9 instead of terminating MOL.

### Linux Kernel (`kernel/`)
Stock 32-bit PowerPC Linux kernels need `CONFIG_KVM_BOOK3S_32=y` (`kernel/99-mol.config`) plus **4 small Book3S-32 KVM-PR bugfixes**:
1. `kernel/book3s-pending.patch` — use `find_first_bit()` in pending exception delivery (`book3s.c`) to avoid an emulated reset loop on empty bitmasks.
2. `kernel/book3s-dec.patch` — deliver immediate decrementer interrupts on nonnegative-to-negative writes (`emulate.c`).
3. `kernel/book3s-align.patch` — compute guest `DAR` on alignment traps for `LMW`/`STMW`/`LFSU`/`LFDU`/`STFSU`/`STFDU` (`book3s_emulate.c`).
4. `kernel/book3s-split-real.patch` — re-apply `SPLIT_HACK_OFFS` (`0xfb000000`) on low split-real (`MSR_DR=1, MSR_IR=0`) indirect branches and mark segment 0 `SR_N` (no-execute), preventing translated data writes from overwriting real-mode NanoKernel pages (`0x00f15000`) and vice versa.

Each kernel fix has a standalone C KVM regression test under `tests/` (`mol_dec.c`, `mol_align.c`, `mol_split_real.c`, plus `mol_lock.c`, `mol_fb.c`, `mol_iso.c`, `mol_close.c`).

## Quick Start (PowerPC G4 Linux)

### 1. Verify KVM
```sh
cc -O2 mol/probe.c -o "$STATE/probe"
"$STATE/probe"
# Expect: open OK / KVM API 12 OK / VM OK / vCPU OK / PPC OSI OK
```
Ensure your desktop user has read/write access to `/dev/kvm` (e.g., `kvm` group / udev rule).

### 2. Build MOL
```sh
export STATE="$HOME/.local/share/pbg4-mol"
mkdir -p "$STATE"
python3 mol/build
```
This builds `mol` and `molrcget` (linked with KVM, X11, and ALSA) and stages the minimal runtime into `$STATE/stage`.

### 3. Create Disk, Install / Boot Mac OS 9.2.2
```sh
# Create a 2 GiB raw disk image at $STATE/MacHD.img
mol/session create

# Boot offline from $STATE/Install.iso (Mac OS 9.2.2 retail/restore ISO)
mol/session install

# Boot offline (128 MiB RAM)
mol/session boot

# Boot online with unprivileged slirp4netns NAT (160 MiB RAM; requires slirp4netns in $STATE)
mol/session online
```

### 4. Audio & Shared Volume
- **Audio**: mount `stage/images/moldisk.dmg` (`MOL Install`), drag `MOLAudio` onto `System Folder` (installs into `Extensions`), restart Mac OS 9, and select **MOL Audio** in *Control Panels → Sound → Output*.
- **Host ↔ Guest file sharing**: manage an optional HFS transfer volume (`$STATE/Shared.img`, auto-attached by `mol/session` when present) with `hfsutils`:
  ```sh
  mol/share create --size-mib 32
  mol/share push myfile.bin      # .bin preserves MacBinary resource forks + Type/Creator
  mol/share ls
  mol/share pull "My File" ./out
  ```

## Verified Hardware Results (PowerBook G4 7447A 1.33 GHz, Linux 7.3.9)

- **AltiVec Fractal Carbon**: rendered in **4.1s** at **3,239.7 MegaFlops (3.24 GFLOPS)** (near bare-metal G4 AltiVec throughput).
- **MacBench 5.0** (baseline Power Mac G3/300 = 1000): **Processor 2034** (203%), **Floating Point 2840** (284%), **Disk 1180** (118%).
- **Audio**: 44.1 kHz 16-bit big-endian stereo playback (`S16_BE`) verified live on `PowerMac Snapper` ALSA hardware.
- **Networking**: live HTTP browsing (`Weststar SDL Browser 1.0.4-dev`) over unprivileged `slirp4netns` NAT with zero packet drops.
- **Display & Lifecycle**: live `640x480` ↔ `800x600` switching, Minerale `Cmd-W` passthrough, and repeated cold boots (~35s to full Mac OS 9.2.2 Finder) + clean `Special → Shut Down`.

## License

Mac-on-Linux is licensed under the GNU General Public License v2 (`COPYING`).
