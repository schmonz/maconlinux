/* Book3S PR traps mfsprg, losing the lwarx reservation. Use KVM's
 * shared register page like Linux arch/powerpc/kernel/kvm.c. Only
 * substitute the register read in this exact real-mode lock loop. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <linux/kvm_para.h>
#define MOL_PV_PAGE 0xfffff000u

static int mol_patch_lock(const struct kvm_regs *r, void *mem,
                          uint32_t bytes, int mapped)
{
    static const uint32_t code[] = {
        0x7d204028, 0x2c090000, 0x7d3042a6, 0x40820024,
        0x8129fcc0, 0x7c0004ac, 0x7d20412d, 0x40a2ffe4
    };
    uint32_t start = r->pc & ~31u;
    uint32_t *p;
    /* Big endian, supervisor, external interrupts off, IR/DR off. */
    if (!mapped || (r->msr & 0xc031) || (r->pc & 3) ||
        r->pc > UINT32_MAX || bytes < sizeof code || start > bytes - sizeof code)
        return 0;
    p = (uint32_t *)mem + start / 4;
    if (memcmp(p, code, sizeof code))
        return 0;
    /* Low half of the big-endian 64-bit SPRG0 slot, addressed from 0. */
    p[2] = 0x81200000u | ((MOL_PV_PAGE +
             offsetof(struct kvm_vcpu_arch_shared, sprg0) + 4) & 0xffff);
    __builtin___clear_cache((char *)(p+2), (char *)(p+3));
    return 1;
}
