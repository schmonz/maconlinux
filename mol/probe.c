#include <errno.h>
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int vm = -1, cpu = -1, api, result = 1;
    const char *step = "open";
    struct kvm_enable_cap cap = { .cap = KVM_CAP_PPC_OSI };

    if (argc > 2) {
        fprintf(stderr, "usage: probe [DEVICE]\n");
        return 2;
    }
    int kvm = open(argc == 2 ? argv[1] : "/dev/kvm", O_RDWR | O_CLOEXEC);
    if (kvm < 0)
        goto fail;
    puts("open OK");
    step = "KVM_GET_API_VERSION";
    api = ioctl(kvm, KVM_GET_API_VERSION, 0);
    if (api < 0)
        goto fail;
    if (api != KVM_API_VERSION) {
        fprintf(stderr, "%s: got %d, expected %d\n", step, api, KVM_API_VERSION);
        goto done;
    }
    printf("KVM API %d OK\n", api);
    step = "KVM_CREATE_VM";
    vm = ioctl(kvm, KVM_CREATE_VM, 0);
    if (vm < 0)
        goto fail;
    puts("VM OK");
    step = "KVM_CREATE_VCPU";
    cpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    if (cpu < 0)
        goto fail;
    puts("vCPU OK");
    step = "KVM_ENABLE_CAP(KVM_CAP_PPC_OSI)";
    if (ioctl(cpu, KVM_ENABLE_CAP, &cap) < 0)
        goto fail;
    puts("PPC OSI OK");
    result = 0;
    goto done;
fail: {
    int e = errno;
    fprintf(stderr, "%s: %s (%d) %s\n", step,
            e == ENOENT ? "ENOENT" : e == EACCES ? "EACCES" : "errno",
            e, strerror(e));
}
done:
    if (cpu >= 0) close(cpu);
    if (vm >= 0) close(vm);
    if (kvm >= 0) close(kvm);
    return result;
}
