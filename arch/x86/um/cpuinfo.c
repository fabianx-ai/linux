// SPDX-License-Identifier: GPL-2.0
/*
 * Host CPU feature discovery and /proc/cpuinfo display for the x86 backend.
 * Moved verbatim out of arch/um/kernel/um_arch.c.
 */
#include <linux/seq_file.h>
#include <linux/string.h>
#include <linux/string_choices.h>
#include <linux/types.h>
#include <asm/cpufeature.h>
#include <asm/processor.h>
#include <arch.h>
#include <os.h>

static u64 __init read_xcr0(void)
{
	u32 a, b, c, d;

	asm volatile("cpuid"
		     : "=a"(a), "=b"(b), "=c"(c), "=d"(d)
		     : "a"(0), "c"(0));
	if (a >= 1) { /* max_leaf >= 1 */
		asm volatile("cpuid"
			     : "=a"(a), "=b"(b), "=c"(c), "=d"(d)
			     : "a"(1), "c"(0));
		if (c & (1 << 27)) { /* XSAVE enabled by OS */
			asm volatile("xgetbv" : "=d"(d), "=a"(a) : "c"(0));
			return ((u64)d << 32) | a;
		}
	}
	return 0;
}

static void __init validate_and_set_cpu_cap(int cap, u64 xcr0)
{
	/*
	 * Check for missing xstate features right away, so that there's no
	 * perceived need for all optimized code in the kernel to do so.
	 */
	switch (cap) {
	case X86_FEATURE_AVX:
	case X86_FEATURE_AVX2:
	case X86_FEATURE_AVX_VNNI:
	case X86_FEATURE_FMA:
	case X86_FEATURE_VAES:
	case X86_FEATURE_VPCLMULQDQ:
		if ((xcr0 & 0x7) != 0x7) {
			static bool warned;

			if (!warned) {
				os_warn("Disabling AVX support due to missing xstate features\n");
				warned = true;
			}
			return;
		}
		break;
	case X86_FEATURE_AVX512F:
	case X86_FEATURE_AVX512BW:
	case X86_FEATURE_AVX512CD:
	case X86_FEATURE_AVX512DQ:
	case X86_FEATURE_AVX512ER:
	case X86_FEATURE_AVX512IFMA:
	case X86_FEATURE_AVX512PF:
	case X86_FEATURE_AVX512VBMI:
	case X86_FEATURE_AVX512VL:
	case X86_FEATURE_AVX512_4FMAPS:
	case X86_FEATURE_AVX512_4VNNIW:
	case X86_FEATURE_AVX512_BF16:
	case X86_FEATURE_AVX512_BITALG:
	case X86_FEATURE_AVX512_FP16:
	case X86_FEATURE_AVX512_VBMI2:
	case X86_FEATURE_AVX512_VNNI:
	case X86_FEATURE_AVX512_VP2INTERSECT:
	case X86_FEATURE_AVX512_VPOPCNTDQ:
		if ((xcr0 & 0xe7) != 0xe7) {
			static bool warned;

			if (!warned) {
				os_warn("Disabling AVX-512 support due to missing xstate features\n");
				warned = true;
			}
			return;
		}
		break;
	}
	set_cpu_cap(&boot_cpu_data, cap);
}

void arch_parse_cpu_flags(char *line)
{
	u64 xcr0 = read_xcr0();
	int i;

	for (i = 0; i < 32*NCAPINTS; i++) {
		if ((x86_cap_flags[i] != NULL) && strstr(line, x86_cap_flags[i]))
			validate_and_set_cpu_cap(i, xcr0);
	}
}

void arch_cpuinfo_show_extra(struct seq_file *m)
{
	int i;

	seq_printf(m, "fpu\t\t: %s\n",
		   str_yes_no(cpu_has(&boot_cpu_data, X86_FEATURE_FPU)));
	seq_printf(m, "flags\t\t:");
	for (i = 0; i < 32*NCAPINTS; i++)
		if (cpu_has(&boot_cpu_data, i) && (x86_cap_flags[i] != NULL))
			seq_printf(m, " %s", x86_cap_flags[i]);
	seq_printf(m, "\n");
}
