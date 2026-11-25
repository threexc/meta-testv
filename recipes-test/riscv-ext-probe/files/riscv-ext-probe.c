// SPDX-License-Identifier: MIT
/*
 * riscv-ext-probe: check which RISC-V extensions a system actually supports.
 *
 *   riscv-ext-probe [EXT...]   Execute an instruction from each extension (all
 *                              known ones if none are given) on every CPU the
 *                              process may run on, and print one line per
 *                              extension: "<ext> ok|untestable|unknown|fail
 *                              [detail]". Exits 1 if any are fail or unknown.
 *   riscv-ext-probe --hwprobe  Print what riscv_hwprobe(2) reports for all
 *                              CPUs: "ext <name> 0|1" for each extension it
 *                              can report, and "key <name> <value>" for the
 *                              other keys.
 *
 * Every instruction is assembled with ".option arch, +<ext>", so the probe
 * doesn't depend on the -march it's built with.
 */

#define _GNU_SOURCE
#include <asm/hwprobe.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define ARCH(ext) ".option push\n.option arch, +" ext "\n"
#define POP "\n.option pop"

/* Each test returns 0 on success, or 1 if the instruction ran but gave the
 * wrong result. An unsupported instruction is expected to raise SIGILL. */

static int t_i(void) { long r; asm volatile("li %0, 1\naddi %0, %0, 1" : "=r"(r)); return r != 2; }
static int t_m(void) { long r = 6; asm volatile(ARCH("m") "mul %0, %0, %0" POP : "+r"(r)); return r != 36; }
static int t_zmmul(void) { long r = 6; asm volatile(ARCH("zmmul") "mul %0, %0, %0" POP : "+r"(r)); return r != 36; }

static int t_zaamo(void)
{
	int mem = 1, old;
	asm volatile(ARCH("zaamo") "amoadd.w %0, %2, (%1)" POP : "=r"(old) : "r"(&mem), "r"(2) : "memory");
	return old != 1 || mem != 3;
}

static int t_zalrsc(void)
{
	int mem = 1, tmp, fail;
	asm volatile(ARCH("zalrsc") "1: lr.w %0, (%2)\naddi %0, %0, 2\nsc.w %1, %0, (%2)\nbnez %1, 1b" POP
		     : "=&r"(tmp), "=&r"(fail) : "r"(&mem) : "memory");
	return mem != 3;
}

static int t_a(void) { return t_zaamo() || t_zalrsc(); }

static int t_f(void)
{
	asm volatile(ARCH("f") "fmv.w.x ft0, zero\nfadd.s ft0, ft0, ft0" POP ::: "ft0");
	return 0;
}

static int t_d(void)
{
	asm volatile(ARCH("d") "fmv.d.x ft0, zero\nfadd.d ft0, ft0, ft0" POP ::: "ft0");
	return 0;
}

static int t_zca(void) { long r = 1; asm volatile(ARCH("zca") "c.addi %0, 1" POP : "+r"(r)); return r != 2; }
static int t_zcd(void) { asm volatile(ARCH("zcd") "c.fldsp ft0, 0(sp)" POP ::: "ft0"); return 0; }

static int t_zcb(void)
{
	long r;
	asm volatile(ARCH("zcb") "li a5, 0x1ff\nc.zext.b a5\nmv %0, a5" POP : "=r"(r) :: "a5");
	return r != 0xff;
}

static int t_zcmop(void) { asm volatile(ARCH("zcmop") "c.mop.1" POP); return 0; }

static int t_zicsr(void) { long r; asm volatile(ARCH("zicsr") "csrr %0, fcsr" POP : "=r"(r)); return 0; }
static int t_zifencei(void) { asm volatile(ARCH("zifencei") "fence.i" POP ::: "memory"); return 0; }
static int t_zicntr(void) { long r; asm volatile(ARCH("zicntr") "rdtime %0" POP : "=r"(r)); return 0; }

static uint8_t cbobuf[256] __attribute__((aligned(128)));

static int t_zicbom(void)
{
	/* Not cbo.inval: Linux doesn't allow it in user space */
	asm volatile(ARCH("zicbom") "cbo.clean (%0)\ncbo.flush (%0)" POP :: "r"(cbobuf) : "memory");
	return 0;
}

static int t_zicboz(void)
{
	memset(cbobuf, 0xff, sizeof(cbobuf));
	asm volatile(ARCH("zicboz") "cbo.zero (%0)" POP :: "r"(cbobuf) : "memory");
	return cbobuf[0] != 0;
}

/* Zic64b: cache blocks are 64 bytes, so cbo.zero (from Zicboz, which every
 * profile requiring Zic64b also requires) must zero exactly 64 bytes. */
static int t_zic64b(void)
{
	memset(cbobuf, 0xff, sizeof(cbobuf));
	asm volatile(ARCH("zicboz") "cbo.zero (%0)" POP :: "r"(cbobuf) : "memory");
	for (int i = 0; i < 64; i++)
		if (cbobuf[i])
			return 1;
	return cbobuf[64] != 0xff;
}

static int t_zicond(void)
{
	long r = 5;
	asm volatile(ARCH("zicond") "czero.eqz %0, %0, zero" POP : "+r"(r));
	return r != 0;
}

/* mop.r.0 must write 0 to rd when no extension has redefined it */
static int t_zimop(void) { long r = 5; asm volatile(ARCH("zimop") "mop.r.0 %0, %0" POP : "+r"(r)); return r != 0; }

static int t_zawrs(void)
{
	int mem = 0, tmp;
	asm volatile(ARCH("zawrs") "lr.w %0, (%1)\nwrs.sto" POP : "=r"(tmp) : "r"(&mem) : "memory");
	return 0;
}

static int t_zfa(void) { asm volatile(ARCH("zfa") "fli.d ft0, 1.0" POP ::: "ft0"); return 0; }
static int t_zfhmin(void) { asm volatile(ARCH("zfhmin") "fmv.w.x ft0, zero\nfcvt.h.s ft0, ft0" POP ::: "ft0"); return 0; }
static int t_zfh(void) { asm volatile(ARCH("zfh") "fmv.h.x ft0, zero\nfadd.h ft0, ft0, ft0" POP ::: "ft0"); return 0; }
static int t_zfbfmin(void) { asm volatile(ARCH("zfbfmin") "fmv.w.x ft0, zero\nfcvt.bf16.s ft0, ft0" POP ::: "ft0"); return 0; }

static int t_zba(void) { long r = 3; asm volatile(ARCH("zba") "sh1add %0, %0, %0" POP : "+r"(r)); return r != 9; }
static int t_zbb(void) { long r = 1; asm volatile(ARCH("zbb") "clz %0, %0" POP : "+r"(r)); return r != 63; }
static int t_zbs(void) { long r = 0; asm volatile(ARCH("zbs") "bseti %0, %0, 4" POP : "+r"(r)); return r != 16; }
static int t_zbc(void) { long r = 3; asm volatile(ARCH("zbc") "clmul %0, %0, %0" POP : "+r"(r)); return r != 5; }
static int t_b(void) { return t_zba() || t_zbb() || t_zbs(); }

/* Vector tests run "vsetvli" first, so they also check that the kernel lets
 * user space use the vector unit. */
#define VTEST(name, ext, insns) \
	static int name(void) \
	{ \
		asm volatile(ARCH(ext) insns POP ::: "t0", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7"); \
		return 0; \
	}

VTEST(t_ve32x, "zve32x", "vsetvli t0, zero, e32, m1, ta, ma\nvadd.vv v0, v1, v2")
VTEST(t_ve64x, "zve64x", "vsetvli t0, zero, e64, m1, ta, ma\nvadd.vv v0, v1, v2")
VTEST(t_ve32f, "zve32f", "vsetvli t0, zero, e32, m1, ta, ma\nvfadd.vv v0, v1, v2")
VTEST(t_ve64d, "zve64d", "vsetvli t0, zero, e64, m1, ta, ma\nvfadd.vv v0, v1, v2")
VTEST(t_zvbb, "zve32x, +zvbb", "vsetvli t0, zero, e32, m1, ta, ma\nvclz.v v0, v1")
VTEST(t_zvkb, "zve32x, +zvkb", "vsetvli t0, zero, e32, m1, ta, ma\nvrev8.v v0, v1")
VTEST(t_zvfhmin, "zvfhmin", "vsetvli t0, zero, e16, m1, ta, ma\nvfncvt.f.f.w v0, v2")
VTEST(t_zvfh, "zvfh", "vsetvli t0, zero, e16, m1, ta, ma\nvfadd.vv v0, v1, v2")
VTEST(t_zvfbfmin, "zvfbfmin", "vsetvli t0, zero, e16, m1, ta, ma\nvfncvtbf16.f.f.w v0, v2")
VTEST(t_zvfbfwma, "zvfbfwma", "vsetvli t0, zero, e16, m1, ta, ma\nvfwmaccbf16.vv v2, v0, v1")

static int t_v(void) { return t_ve64d(); }

static int t_supm(void)
{
	/* From linux/prctl.h, which may be older than the kernel */
	const int set_tagged_addr_ctrl = 55, tagged_addr_enable = 1, pmlen_shift = 24;
	volatile long x = 42;

	if (prctl(set_tagged_addr_ctrl, tagged_addr_enable | (7UL << pmlen_shift), 0, 0, 0))
		return 2;
	/* Without pointer masking, this load faults */
	return *(volatile long *)((uintptr_t)&x | (0x55UL << 57)) != 42;
}

/* Profile properties and hints with no observable effect: they can't fail */
#define UNTESTABLE NULL

static const struct ext_test {
	const char *ext;
	int (*fn)(void);
} tests[] = {
	{ "i", t_i }, { "m", t_m }, { "a", t_a }, { "f", t_f }, { "d", t_d },
	{ "c", t_zca }, { "b", t_b }, { "v", t_v },
	{ "zicsr", t_zicsr }, { "zifencei", t_zifencei }, { "zicntr", t_zicntr },
	{ "zicbom", t_zicbom }, { "zicboz", t_zicboz }, { "zic64b", t_zic64b },
	{ "zicond", t_zicond }, { "zimop", t_zimop }, { "zmmul", t_zmmul },
	{ "zaamo", t_zaamo }, { "zalrsc", t_zalrsc }, { "zawrs", t_zawrs },
	{ "zfa", t_zfa }, { "zfh", t_zfh }, { "zfhmin", t_zfhmin }, { "zfbfmin", t_zfbfmin },
	{ "zca", t_zca }, { "zcb", t_zcb }, { "zcd", t_zcd }, { "zcmop", t_zcmop },
	{ "zba", t_zba }, { "zbb", t_zbb }, { "zbs", t_zbs }, { "zbc", t_zbc },
	{ "zve32x", t_ve32x }, { "zve32f", t_ve32f }, { "zve64x", t_ve64x },
	{ "zve64f", t_ve32f }, { "zve64d", t_ve64d },
	{ "zvbb", t_zvbb }, { "zvkb", t_zvkb }, { "zvfh", t_zvfh }, { "zvfhmin", t_zvfhmin },
	{ "zvfbfmin", t_zvfbfmin }, { "zvfbfwma", t_zvfbfwma },
	{ "supm", t_supm },
	/* User-mode counter access is kernel policy (perf_user_access) */
	{ "zihpm", UNTESTABLE },
	{ "zicbop", UNTESTABLE }, { "zihintpause", UNTESTABLE }, { "zihintntl", UNTESTABLE },
	{ "ziccamoa", UNTESTABLE }, { "ziccif", UNTESTABLE }, { "zicclsm", UNTESTABLE },
	{ "ziccrse", UNTESTABLE }, { "za64rs", UNTESTABLE }, { "za128rs", UNTESTABLE },
	{ "zkt", UNTESTABLE }, { "zvkt", UNTESTABLE },
};

#define N(a) (sizeof(a) / sizeof((a)[0]))

static unsigned long vlen_bits(void)
{
	unsigned long vlenb;
	asm volatile(ARCH("zve32x") "csrr %0, vlenb" POP : "=r"(vlenb));
	return vlenb * 8;
}

/* Handling the signal keeps the kernel from logging it as unhandled */
static void on_signal(int sig) { _exit(128 + sig); }

/* Run fn on cpu in a child; returns 0, the test's failure code, or 128 + signal */
static int run_on(int (*fn)(void), int cpu)
{
	cpu_set_t set;
	int status;
	pid_t pid = fork();

	if (pid == 0) {
		signal(SIGILL, on_signal);
		signal(SIGSEGV, on_signal);
		signal(SIGBUS, on_signal);
		CPU_ZERO(&set);
		CPU_SET(cpu, &set);
		if (sched_setaffinity(0, sizeof(set), &set))
			_exit(127);
		_exit(fn());
	}
	if (pid < 0 || waitpid(pid, &status, 0) < 0) {
		perror("fork");
		exit(2);
	}
	return WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status);
}

static const char *describe(int r)
{
	static char buf[32];

	if (r == 127)
		return "setaffinity-failed";
	if (r == 2)
		return "not-enabled-by-kernel";
	if (r > 128) {
		int sig = r - 128;

		/* Not sigabbrev_np(), which musl doesn't have */
		if (sig == SIGILL)
			return "SIGILL";
		if (sig == SIGSEGV)
			return "SIGSEGV";
		if (sig == SIGBUS)
			return "SIGBUS";
		snprintf(buf, sizeof(buf), "signal-%d", sig);
		return buf;
	}
	return "wrong-result";
}

static unsigned long zvl_min;
static int t_zvl(void) { return vlen_bits() < zvl_min; }

/* Returns 1 if ext failed or is unknown */
static int probe(const char *ext, const cpu_set_t *cpus)
{
	int (*fn)(void) = NULL;
	const struct ext_test *t = NULL;
	char detail[1024] = "";
	int ncpus = 0, nbad = 0, first = 0, same = 1;

	/* zvl<N>b: VLEN >= N */
	if (sscanf(ext, "zvl%lub", &zvl_min) == 1) {
		fn = t_zvl;
	} else {
		for (size_t i = 0; i < N(tests); i++)
			if (!strcmp(tests[i].ext, ext))
				t = &tests[i];
		if (!t) {
			printf("%s unknown\n", ext);
			return 1;
		}
		if (!t->fn) {
			printf("%s untestable\n", ext);
			return 0;
		}
		fn = t->fn;
	}

	for (int cpu = 0; cpu < CPU_SETSIZE; cpu++) {
		int r, n = strlen(detail);

		if (!CPU_ISSET(cpu, cpus))
			continue;
		ncpus++;
		r = run_on(fn, cpu);
		if (!r) {
			same = 0;
			continue;
		}
		if (nbad++ && r != first)
			same = 0;
		first = first ?: r;
		snprintf(detail + n, sizeof(detail) - n, " cpu%d:%s", cpu, describe(r));
	}
	if (!nbad)
		printf("%s ok\n", ext);
	else if (same && nbad == ncpus)
		printf("%s fail all-cpus:%s\n", ext, describe(first));
	else
		printf("%s fail%s\n", ext, detail);
	return nbad != 0;
}

static int hwprobe(void)
{
#define K(name) { RISCV_HWPROBE_KEY_##name, 0 }
	struct riscv_hwprobe pairs[] = {
		K(MVENDORID), K(MARCHID), K(MIMPID), K(BASE_BEHAVIOR), K(IMA_EXT_0),
		K(MISALIGNED_SCALAR_PERF), K(ZICBOZ_BLOCK_SIZE), K(ZICBOM_BLOCK_SIZE),
		K(ZICBOP_BLOCK_SIZE),
	};
	static const char *const names[] = {
		"mvendorid", "marchid", "mimpid", "base_behavior", NULL,
		"misaligned_scalar_perf", "zicboz_block_size", "zicbom_block_size",
		"zicbop_block_size",
	};
#define E(name) { #name, RISCV_HWPROBE_EXT_##name }
#define I(name) { #name, RISCV_HWPROBE_IMA_##name }
	static const struct { const char *name; uint64_t bit; } exts[] = {
		I(C), I(V), E(ZBA), E(ZBB), E(ZBS), E(ZICBOZ), E(ZBC), E(ZBKB), E(ZBKC),
		E(ZBKX), E(ZKND), E(ZKNE), E(ZKNH), E(ZKSED), E(ZKSH), E(ZKT), E(ZVBB),
		E(ZVBC), E(ZVKB), E(ZVKG), E(ZVKNED), E(ZVKNHA), E(ZVKNHB), E(ZVKSED),
		E(ZVKSH), E(ZVKT), E(ZFH), E(ZFHMIN), E(ZIHINTNTL), E(ZVFH), E(ZVFHMIN),
		E(ZFA), E(ZTSO), E(ZACAS), E(ZICOND), E(ZIHINTPAUSE), E(ZVE32X),
		E(ZVE32F), E(ZVE64X), E(ZVE64F), E(ZVE64D), E(ZIMOP), E(ZCA), E(ZCB),
		E(ZCD), E(ZCF), E(ZCMOP), E(ZAWRS), E(SUPM), E(ZICNTR), E(ZIHPM),
		E(ZFBFMIN), E(ZVFBFMIN), E(ZVFBFWMA), E(ZICBOM), E(ZAAMO), E(ZALRSC),
		E(ZABHA), E(ZALASR), E(ZICBOP),
	};

	/* No CPU set: report what all CPUs have in common */
	if (syscall(__NR_riscv_hwprobe, pairs, N(pairs), 0, NULL, 0)) {
		perror("riscv_hwprobe");
		return 1;
	}
	for (size_t i = 0; i < N(pairs); i++) {
		if (pairs[i].key == -1)
			continue; /* Unknown to this kernel */
		if (names[i]) {
			printf("key %s 0x%llx\n", names[i], (unsigned long long)pairs[i].value);
			continue;
		}
		/* IMA_FD covers both F and D */
		int fd = !!(pairs[i].value & RISCV_HWPROBE_IMA_FD);
		printf("ext f %d\next d %d\n", fd, fd);
		for (size_t j = 0; j < N(exts); j++) {
			printf("ext ");
			for (const char *c = exts[j].name; *c; c++)
				putchar(*c | 0x20); /* lower case */
			printf(" %d\n", !!(pairs[i].value & exts[j].bit));
		}
	}
	return 0;
}

int main(int argc, char **argv)
{
	cpu_set_t cpus;
	int bad = 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc == 2 && !strcmp(argv[1], "--hwprobe"))
		return hwprobe();

	if (sched_getaffinity(0, sizeof(cpus), &cpus)) {
		perror("sched_getaffinity");
		return 2;
	}
	if (argc > 1) {
		for (int i = 1; i < argc; i++)
			bad |= probe(argv[i], &cpus);
	} else {
		for (size_t i = 0; i < N(tests); i++)
			bad |= probe(tests[i].ext, &cpus);
	}
	return bad;
}
