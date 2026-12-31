/* Standalone Book3S-32 KVM alignment address test. No guest files or devices. */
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

static unsigned trial(unsigned op, int offset)
{
    const unsigned size = 0x10000;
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
    struct kvm_sregs sregs = {.pvr=0x00080000};
    check(ioctl(cpu, KVM_SET_SREGS, &sregs), "sregs");
    /* Misalign across a page boundary. r3 and r4 hold the OSI signature. */
    const unsigned target = 0x4fff;
    struct kvm_regs regs = {.pc=0x1000, .msr=0x2000,
        .gpr={[3]=0x113724fa, [4]=0x77810f9b, [5]=0xffffffff,
              [9]=target-offset}};
    ram[0x1000/4] = (op << 26) | (13 << 21) | (9 << 16) | (uint16_t)offset;
    ram[0x1004/4] = 0x44000002; /* sc if no alignment trap */
    ram[0x600/4] = 0x7cb302a6; /* mfdar r5 */
    ram[0x604/4] = 0x44000002;
    __builtin___clear_cache((char *)ram, (char *)ram+size);
    check(ioctl(cpu, KVM_SET_REGS, &regs), "regs");
    alarm(5);
    check(ioctl(cpu, KVM_RUN, 0), "run");
    alarm(0);
    if (run->exit_reason != KVM_EXIT_OSI) errx(2,"exit %u",run->exit_reason);
    unsigned dar = run->osi.gprs[5];
    printf("op %u DAR 0x%x expected 0x%x\n", op, dar, target);
    munmap(run,len);
    close(cpu);
    close(vm);
    close(kvm);
    munmap(ram,size);
    return dar;
}

int main(void)
{
    int failures = 0, skipped = 0;
    for (unsigned op = 46; op <= 55; op++) {
        unsigned dar = trial(op, op < 48 ? 20 : -16);
        if (dar == UINT32_MAX) skipped++;
        if (dar != 0x4fff) failures++;
    }
    if (skipped == 10) {
        puts("SKIP: no alignment exceptions on this CPU");
        return 77;
    }
    return failures != 0;
}
