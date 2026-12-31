/* Standalone Book3S-32 KVM split-real (MSR_DR=1, MSR_IR=0) isolation test.
 * Verifies that indirect branches to low real-mode addresses (< 16 MiB)
 * never alias with translated data mappings in segment 0. */
#include <err.h>
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

static int check(int rc, const char *op)
{
    if (rc < 0) err(2, "%s", op);
    return rc;
}

static int run_case(int write_first)
{
    const unsigned size = 0x80000; /* 512 KiB */
    const unsigned htab = 0x40000; /* 64 KiB aligned */
    int kvm = check(open("/dev/kvm", O_RDWR), "open");
    int vm = check(ioctl(kvm, KVM_CREATE_VM, 0), "VM");
    int cpu = check(ioctl(vm, KVM_CREATE_VCPU, 0), "vCPU");
    struct kvm_enable_cap cap = {.cap = KVM_CAP_PPC_OSI};
    check(ioctl(cpu, KVM_ENABLE_CAP, &cap), "PPC OSI");
    int len = check(ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0), "run size");
    struct kvm_run *run = mmap(NULL, len, PROT_READ|PROT_WRITE, MAP_SHARED, cpu, 0);
    uint32_t *ram = mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (ram == MAP_FAILED || run == MAP_FAILED) err(2, "mmap");
    struct kvm_userspace_memory_region mem = {
        .memory_size = size, .userspace_addr = (uintptr_t)ram
    };
    check(ioctl(vm, KVM_SET_USER_MEMORY_REGION, &mem), "RAM");

    /* Map EA 0x00010000 -> PA 0x00020000 in guest HTAB (vsid=0, page=0x10). */
    unsigned pteg_off = (0x10u << 6); /* hash = (0 ^ 0x10) << 6 = 0x400 */
    ram[(htab + pteg_off) / 4] = 0x80000000u;          /* V=1, VSID=0, H=0, API=0 */
    ram[(htab + pteg_off) / 4 + 1] = 0x00020192u;      /* RPN=0x20000, R=1, C=1, PP=2 */

    struct kvm_sregs sregs = {0};
    sregs.pvr = 0x00080000;
    sregs.u.s.sdr1 = htab; /* 64 KiB HTAB at 0x40000 */
    /* All segment registers default to 0 (valid, VSID=0). */
    check(ioctl(cpu, KVM_SET_SREGS, &sregs), "sregs");

    /* Sentinel in physical page 0x10000 at +0x100 (must NEVER be overwritten). */
    ram[0x10100 / 4] = 0x12345678u;
    ram[0x20100 / 4] = 0x00000000u;

    /* Code at PA 0x2000 (entered in split-real MSR_DR=1, MSR_IR=0). */
    unsigned pc = 0x2000 / 4;
    if (write_first)
        ram[pc++] = 0x90ca0100u; /* stw r6, 0x100(r10) -> EA 0x10100 (PA 0x20100) */
    ram[pc++] = 0x7d4903a6u;     /* mtctr r10 (0x00010000) */
    ram[pc++] = 0x4e800420u;     /* bctr -> jumps to real-mode 0x00010000 */

    /* Code at PA 0x10000 (real-mode target). */
    unsigned t = 0x10000 / 4;
    if (!write_first)
        ram[t++] = 0x90ca0100u;  /* stw r6, 0x100(r10) -> EA 0x10100 (PA 0x20100) */
    ram[t++] = 0x38a0600du;      /* li r5, 0x600d */
    ram[t++] = 0x44000002u;      /* sc (OSI) */

    /* Decoy code at PA 0x20000 (translated target; must NOT be executed!). */
    ram[0x20000 / 4] = 0x38a00badu; /* li r5, 0x0bad */
    ram[0x20004 / 4] = 0x44000002u; /* sc (OSI) */

    __builtin___clear_cache((char *)ram, (char *)ram + size);

    struct kvm_regs regs = {
        .pc = 0x2000,
        .msr = 0x0010, /* MSR_DR=1, MSR_IR=0 (split-real) */
        .gpr = {
            [3] = 0x113724fa, [4] = 0x77810f9b, /* OSI magic */
            [5] = 0, [6] = write_first ? 0xcafebabeu : 0xdeadbeefu,
            [10] = 0x00010000,
        },
    };
    check(ioctl(cpu, KVM_SET_REGS, &regs), "regs");
    alarm(5);
    check(ioctl(cpu, KVM_RUN, 0), "run");
    alarm(0);

    int fail = 0;
    if (run->exit_reason != KVM_EXIT_OSI) {
        printf("case %d: unexpected exit %u\n", write_first, run->exit_reason);
        fail = 1;
    } else {
        uint32_t r5 = run->osi.gprs[5];
        uint32_t p1 = ram[0x10100 / 4];
        uint32_t p2 = ram[0x20100 / 4];
        uint32_t want = write_first ? 0xcafebabeu : 0xdeadbeefu;
        printf("case %s: r5=0x%x (want 0x600d) PA10100=0x%08x (want 0x12345678) PA20100=0x%08x (want 0x%08x)\n",
               write_first ? "write-then-branch" : "branch-then-write",
               r5, p1, p2, want);
        if (r5 != 0x600d || p1 != 0x12345678u || p2 != want)
            fail = 1;
    }

    munmap(run, len);
    close(cpu);
    close(vm);
    close(kvm);
    munmap(ram, size);
    return fail;
}

int main(void)
{
    int f = 0;
    f |= run_case(0);
    f |= run_case(1);
    return f;
}
