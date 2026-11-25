SUMMARY = "Check which RISC-V extensions the CPUs actually support"
DESCRIPTION = "Executes an instruction from each RISC-V extension on every CPU, \
and reports what riscv_hwprobe(2) says is supported."
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = "file://riscv-ext-probe.c"

S = "${UNPACKDIR}"

COMPATIBLE_HOST = "riscv64.*-linux"

do_compile() {
	${CC} ${CFLAGS} ${LDFLAGS} -o riscv-ext-probe ${S}/riscv-ext-probe.c
}

do_install() {
	install -D -m 0755 riscv-ext-probe ${D}${bindir}/riscv-ext-probe
}
