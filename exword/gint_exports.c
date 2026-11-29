#include "host.h"
#include <gint/gint.h>
#include <gint/display.h>
#include <gint/image.h>
#include <gint/hardware.h>
#include <gint/cpu.h>
#include <gint/clock.h>
#include <gint/rtc.h>
#include <gint/timer.h>
#include <gint/keyboard.h>
#include <gint/drivers/keydev.h>
#include <gint/dma.h>
#include <gint/drivers/r61523.h>
#include <gint/drivers/touch.h>
#include <gint/exword.h>
#include <string.h>

static unsigned owned_timers;
static int owned_rtc;
static int payload_timer_configure(int timer, uint64_t delay, gint_call_t callback)
{
    int id = timer_configure(timer, delay, callback);
    if (id >= 0 && id < 9)
        owned_timers |= 1u << id;
    return id;
}
static bool payload_rtc_enable(int frequency, gint_call_t callback)
{
    bool ok = rtc_periodic_enable(frequency, callback);
    if (ok)
        owned_rtc = 1;
    return ok;
}
struct binding
{
    const char *name;
    uintptr_t address;
};
static const struct binding bindings[] = {
#define EDL_GINT_SYMBOL(name) {"_" #name, (uintptr_t)&name},
#include "../sdk/gint_imports.def"
#undef EDL_GINT_SYMBOL
};
static void payload_update_rect(int x1, int y1, int x2, int y2)
{
    if (x1 < 0)
        x1 = 0;
    if (y1 < 0)
        y1 = 0;
    if (x2 >= DWIDTH)
        x2 = DWIDTH - 1;
    if (y2 >= DHEIGHT)
        y2 = DHEIGHT - 1;
    if (x1 > x2 || y1 > y2)
        return;
    uint16_t *vram;
    dgetvram(&vram, NULL);
    touch_exword_note_contact();
    r61523_display_rect(vram, x1, x2, y1, y2);
    touch_exword_note_contact();
}
int edl_resolve_gint(void *ctx, const char *name, uint32_t *address)
{
    (void)ctx;
    if (!strcmp(name, "_edl_native_dupdate_rect"))
    {
        *address = (uintptr_t)payload_update_rect;
        return 0;
    }
    if (!strcmp(name, "_edl_native_touch_fast"))
    {
        *address = (uintptr_t)touch_exword_set_fast;
        return 0;
    }
    if (!strcmp(name, "_edl_native_touch_stabilize"))
    {
        *address = (uintptr_t)touch_exword_set_stabilizer;
        return 0;
    }
    /* Explicit hosted-only ABI aliases. There are no same-name functions
       in libgint-edl, so a payload cannot accidentally link its own
       graphics stack instead of calling the active resident's VRAM. */
    if (!strcmp(name, "_edl_native_dpixel"))
    {
        *address = (uint32_t)(uintptr_t)&dpixel;
        return 0;
    }
    if (!strcmp(name, "_edl_native_dline"))
    {
        *address = (uint32_t)(uintptr_t)&dline;
        return 0;
    }
    if (!strcmp(name, "_edl_native_dsubimage"))
    {
        *address = (uint32_t)(uintptr_t)&dsubimage;
        return 0;
    }
    if (!strcmp(name, "_edl_native_dgetpixel"))
    {
        *address = (uint32_t)(uintptr_t)&dgetpixel;
        return 0;
    }
    if (!strcmp(name, "_timer_configure"))
    {
        *address = (uintptr_t)payload_timer_configure;
        return 0;
    }
    if (!strcmp(name, "_rtc_periodic_enable"))
    {
        *address = (uintptr_t)payload_rtc_enable;
        return 0;
    }
    for (unsigned i = 0; i < sizeof bindings / sizeof *bindings; i++)
        if (!strcmp(bindings[i].name, name))
        {
            *address = (uint32_t)bindings[i].address;
            return 0;
        }
    return -1;
}
void edl_gint_cleanup(void)
{
    for (unsigned i = 0; i < 9; i++)
        if (owned_timers & (1u << i))
            timer_stop(i);
    owned_timers = 0;
    if (owned_rtc)
        rtc_periodic_disable();
    owned_rtc = 0;
    touch_exword_set_stabilizer(0);
    touch_exword_set_fast(0);
    getkey_set_feature_function(NULL);
}
