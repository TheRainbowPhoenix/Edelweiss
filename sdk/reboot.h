#ifndef EDL_REBOOT_H
#define EDL_REBOOT_H
#include <gint/gint.h>

/* Terminal operation, not a return to the add-in menu. */
void edl_soft_reboot(void) __attribute__((noreturn));
static inline __attribute__((noreturn)) void edl_reboot(void)
{
    gint_world_sync();
    edl_soft_reboot();
}
#endif
