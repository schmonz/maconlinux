/* Standalone Book3S-32 KVM decrementer test. No guest files or devices. */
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

static int trial(uint32_t value)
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
    struct kvm_regs regs = {.pc=0x1000, .ctr=10000000,
        .gpr={[1]=0x8000, [3]=0x113724fa, [4]=0x77810f9b,
              [6]=0x7fffffff, [7]=value, [8]=0x8000}};
    /* mtdec r6; mtdec r7; mtmsr r8; isync; bdnz .; sc */
    const uint32_t start[] = {0x7cd603a6,0x7cf603a6,0x7d000124,
                              0x4c00012c,0x42000000,0x44000002};
    /* DEC vector: li r5,1; sc */
    ram[0x900/4] = 0x38a00001;
    ram[0x904/4] = 0x44000002;
    memcpy(ram+0x1000/4, start, sizeof start);
    __builtin___clear_cache((char *)ram, (char *)ram+size);
    check(ioctl(cpu, KVM_SET_REGS, &regs), "regs");
    alarm(5);
    check(ioctl(cpu, KVM_RUN, 0), "run");
    alarm(0);
    if (run->exit_reason != KVM_EXIT_OSI) errx(2,"exit %u",run->exit_reason);
    int delivered = run->osi.gprs[5] == 1;
    printf("DEC 0x%08x interrupt %s\n", value, delivered ? "yes" : "no");
    munmap(run,len);
    close(cpu);
    close(vm);
    close(kvm);
    munmap(ram,size);
    return delivered;
}

int main(void)
{
    int far = trial(0x7fffffff);
    int soon = trial(10000);
    int immediate = trial(UINT32_MAX);
    return far || !soon || !immediate;
}
