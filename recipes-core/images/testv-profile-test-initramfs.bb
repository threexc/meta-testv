require recipes-core/images/core-image-minimal-initramfs.bb

SUMMARY = "An initramfs for checking that a machine supports the RISC-V \
extensions and profile it's built for, on boards that boot an initramfs \
instead of a rootfs."

PACKAGE_INSTALL += "riscv-ext-probe"

# oe-core's recipe excludes riscv64 (meta-riscv's bbappend widening it doesn't
# apply to recipes requiring it), and riscv-ext-probe is riscv64-only.
COMPATIBLE_HOST = "riscv64.*-linux"
