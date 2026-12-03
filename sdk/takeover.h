#ifndef EDL_TAKEOVER_SDK_H
#define EDL_TAKEOVER_SDK_H
#include <stdint.h>

/* Raw, non-EDL ABI. A return transfers control to the ILRAM reboot stub.
   No live gint/OS state. Keep ILRAM intact until reboot, or implement an
   independent ROM reset jump if reclaiming it. */
typedef void (*edl_takeover_reboot_fn)(void);
#define EDL_TAKEOVER_ENTRY __attribute__((used, section(".text.takeover_entry")))
EDL_TAKEOVER_ENTRY void edl_takeover_main(uint32_t ram_base, uint32_t ram_bytes,
                                         edl_takeover_reboot_fn reboot);
extern unsigned char edl_takeover_free_start[];
#endif
