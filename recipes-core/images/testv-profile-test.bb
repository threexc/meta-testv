require recipes-core/images/core-image-minimal.bb

SUMMARY = "A minimal image for checking that a machine supports the RISC-V \
extensions and profile it's built for."

IMAGE_INSTALL += "riscv-ext-probe"
