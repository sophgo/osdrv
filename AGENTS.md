# AGENTS.md — OSDRV (Phobos3 Linux Kernel Drivers)

## Build prerequisites

This is **not** a standalone build. It must be driven from the parent SDK root
(`Phobos3_dev/`) after sourcing the environment:

```bash
source build/envsetup_soc.sh
defconfig cv184x
defconfig cv1842cp_wevb_0015a_spinor
clean_all && build_all
```

All required env vars (`KERNEL_DIR`, `CHIP_ARCH`, `CHIP_ARCH_L`, `BUILD_DIR`,
`CONFIG_DUAL_OS`, `CONFIG_BUILD_FOR_DEBUG`, `CROSS_COMPILE`, `ARCH`) are set by
`envsetup_soc.sh`. The Makefile errors immediately if `KERNEL_DIR` is unset.

## Build commands (from `osdrv/`)

```bash
make all          # Full build (all modules in KO_LIST)
make prepare      # Copy UAPI headers from parent SDK media/include
make <module>     # Single module: osal, base, sys, vi, vpss, rgn, ldc, cif,
                  #   snsr_i2c, vc_drv, tp, wireless, etc.
make clean        # Clean all subdirs
```

Output: `.ko` files copied to `$(INSTALL_DIR)` (default `ko/`), 3rd-party to `ko/3rd/`.

## Module dependency order (Linux single-OS)

```
osal ──→ base ──→ sys ──→ vi, vpss, snsr_i2c, ldc, vc_drv
                └──→ rgn, cif
```

The Makefile encodes these deps. E.g., `base` depends on `osal + prepare`;
`sys` depends on `osal + base`. Build order matters.

## Dual-OS vs single-OS

- `CONFIG_DUAL_OS=y`: builds **only** `osal`, `base`
- Everything else: builds the full `KO_LIST` (osal base sys snsr_i2c vi vpss rgn ldc)

## Source tree conventions

Each interdrv module follows the same layout:

```
interdrv/<module>/
  driver/         # Core driver logic
  chip/<chip>     # Chip-specific code (cv184x, cv190x)
  platform/
    alios/        # AliOS adaptation layer (proc files, RTOS glue)
    linux/        # Linux adaptation layer
  package.yaml    # AliOS Things / YoC package manifest
  Makefile        # Linux Kbuild
```

**Headers** live under `interdrv/include/`:
- `common/uapi/` & `common/kapi/` — shared across chips
- `chip/<chip>/uapi/` & `chip/<chip>/kapi/` — chip-specific

UAPI headers under `common/uapi/` and `chip/<chip>/uapi/defines.h` are
**generated/copied** from the parent SDK by `make prepare`. They are gitignored.

## Compile flags

All interdrv modules include `Makefile.interdrv.param` which sets:
- `-Wall -Wextra -Werror` (warnings as errors)
- Exemptions: `-Wno-unused-parameter`, `-Wno-sign-compare`, `-Wno-error=enum-conversion`
- `CONFIG_LOG=1` enables logging; if disabled, unused-variable warnings are suppressed
- `-Wframe-larger-than=2048` on ARM
- `-DCONFIG_DUAL_OS`, `-DFPGA_PORTING`, `-DCONFIG_SUSPEND` set conditionally
- Debug: `CONFIG_BUILD_FOR_DEBUG=y` adds `-DDRV_DEBUG -DDRV_TEST`

## Testing

**OSAL kernel module tests (Linux)**:
```bash
insmod <chip>_osal.ko
insmod <chip>_osal_test.ko
echo "test_all" > /proc/osal_test
cat /tmp/osal_test_report.txt
echo "addr" > /proc/osal_test    # single test
dmesg | tail -n 20
```


There is **no CI pipeline, linting, or formatter config** in this repo.
The osal module has a `.clang-format` file; the rest of the repo does not.

## Key constraints

- **C language only** — Linux kernel coding style throughout
- Kernel version: Linux 5.10 (`linux_5.10/` in parent SDK)
- Architectures: ARM (RISC-V also referenced); chips: CV184x, CV190x
- Modules are named `<chip_arch>_<name>.ko` (e.g., `cv190x_base.ko`)
- `interdrv/osal` is a **symlink** → `../../osal` (separate repo in the SDK)
- Release packaging: `release.sh` copies .ko files + `Makefile.release`; `vc_drv`
  uses a pre-built .ko from `vc_drv/${SDK_VER}/`

## What NOT to do

- Don't try to build without sourcing the parent SDK environment first
- Don't add `#include` paths outside the existing `include/` tree pattern
- Don't introduce kernel APIs not available in Linux 5.10
- Don't modify UAPI headers under `interdrv/include/` — they're copied from the SDK
