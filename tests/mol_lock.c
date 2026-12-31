#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <linux/kvm.h>
#include "mol_lock.h"

int main(void)
{
    uint32_t ram[512] = {0};
    uint32_t sequence[] = {
        0x7d204028, 0x2c090000, 0x7d3042a6, 0x40820024,
        0x8129fcc0, 0x7c0004ac, 0x7d20412d, 0x40a2ffe4
    };
    memcpy(ram + 64, sequence, sizeof sequence);
    struct kvm_regs r = {.pc=268, .msr=0x2000};
    assert(!mol_patch_lock(&r, ram, sizeof ram, 0));
    r.msr |= 0x10;
    assert(!mol_patch_lock(&r, ram, sizeof ram, 1));
    r.msr = 0x2000;
    assert(!mol_patch_lock(&r, ram, 280, 1));
    ram[65] ^= 1;
    assert(!mol_patch_lock(&r, ram, sizeof ram, 1));
    ram[65] ^= 1;
    assert(!memcmp(ram+64, sequence, sizeof sequence));
    assert(mol_patch_lock(&r, ram, sizeof ram, 1));
    sequence[2] = 0x8120f024; /* lwz r9,-4060(0) */
    assert(!memcmp(ram+64, sequence, sizeof sequence));
    assert(!mol_patch_lock(&r, ram, sizeof ram, 1));
    return 0;
}
