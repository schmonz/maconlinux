/* Link with r171's ablk-cd.c and llseek.c inside the configured tree. */
#include "mol_config.h"
#include <sys/uio.h>
#include "disk.h"
#include "ablk_sh.h"
#include "timer.h"
#include "ablk.h"

void perrorm(const char *fmt, ...) { perror(fmt); }
int printm(const char *fmt, ...) { return 0; }
int usec_timer(uint us, timer_func_t *fn, void *arg) { abort(); }
void ablk_post_event(ablk_device_t *d, int event) { abort(); }

int main(int argc, char **argv)
{
    bdev_desc_t disk = {0};
    ablk_device_t d = { .bdev = &disk };
    char data[4];
    if (argc != 2 || (disk.fd = open(argv[1], O_RDONLY)) < 0)
        return 2;
    int original = disk.fd;
    ablk_cd_registered(&d);
    if (disk.fd < 0 || disk.size != 2048 || !(d.ablk_flags & ABLK_INFO_MEDIA_PRESENT))
        return 3;
    if (read(disk.fd, data, 4) != 4 || memcmp(data, "test", 4) ||
        write(disk.fd, data, 4) != -1)
        return 4;
    ablk_cd_request(&d, ABLK_EJECT_REQ, 0);
    if (disk.fd != -1 || disk.size || (d.ablk_flags & ABLK_INFO_MEDIA_PRESENT))
        return 5;
    ablk_cd_cleanup(&d);
    return disk.fd != original || close(disk.fd) != 0;
}
