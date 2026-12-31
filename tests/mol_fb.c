/* Test the PPC framebuffer implementation against a recording KVM device. */
#include <sys/ioctl.h>
#include <malloc.h>
static int test_ioctl(int, unsigned long, ...);
#define ioctl test_ioctl
#include "kvm.c"
#undef ioctl

static unsigned irq_line;
static int active = -1, fail_ioctl, dirty;
static int test_ioctl(int fd, unsigned long cmd, ...)
{
    va_list args;
    va_start(args, cmd);
    void *arg = va_arg(args, void *);
    va_end(args);
    if (fail_ioctl) {
        errno = EINVAL;
        return -1;
    }
    if (cmd == KVM_INTERRUPT) {
        irq_line = *(unsigned *)arg;
    } else if (cmd == KVM_SET_USER_MEMORY_REGION) {
        struct kvm_userspace_memory_region *region = arg;
        if (!region->memory_size) {
            if (active != (int)region->slot) abort();
            active = -1;
        } else {
            if (active != -1) abort();
            active = region->slot;
        }
    } else if (cmd == KVM_GET_DIRTY_LOG) {
        struct kvm_dirty_log *log = arg;
        if (dirty)
            ((unsigned char *)log->dirty_bitmap)[32] = 1;
    } else abort();
    return 0;
}

#define CHECK(x) do { if (!(x)) { puts(#x); return 1; } } while (0)
int main(void)
{
    struct mmu_mapping m = {.size=4096*512, .flags=MAPPING_FB, .mbase=0x90000000};
    short rows[2];
    CHECK(kvm_trigger_irq() == 0 && irq_line == KVM_INTERRUPT_SET_LEVEL);
    CHECK(kvm_untrigger_irq() == 0 && irq_line == KVM_INTERRUPT_UNSET);
    kvm_set_fb_size(4096, 512);
    CHECK(kvm_set_user_memory_region(&m) == 0);
    int slot = active;
    CHECK(malloc_usable_size(fb_bitmap) >= 64);
    dirty = 1;
    CHECK(kvm_get_dirty_fb_lines(rows, sizeof(rows)) == 1 && rows[0] == 256);
    dirty = 0;
    CHECK(kvm_get_dirty_fb_lines(rows, sizeof(rows)) == 0);
    fail_ioctl = 1;
    CHECK(kvm_get_dirty_fb_lines(rows, sizeof(rows)) == 1 && rows[1] == 511);
    CHECK(kvm_del_user_memory_region(&m) < 0 && active == slot);
    fail_ioctl = 0;
    CHECK(kvm_del_user_memory_region(&m) == 0 && active == -1);
    CHECK(kvm_get_dirty_fb_lines(rows, sizeof(rows)) == 0);
    fail_ioctl = 1;
    CHECK(kvm_set_user_memory_region(&m) < 0);
    CHECK(kvm_get_dirty_fb_lines(rows, sizeof(rows)) == 0);
    fail_ioctl = 0;
    CHECK(kvm_set_user_memory_region(&m) == 0 && active == slot);
    CHECK(kvm_del_user_memory_region(&m) == 0);
    return 0;
}
