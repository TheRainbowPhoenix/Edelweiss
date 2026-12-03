#include "takeover_layout.h"
#include "../sdk/reboot.h"
#include <gint/cpu.h>
#include <gint/display.h>
#include <gint/hardware.h>
#include <gint/keyboard.h>
#include <gint/mmu.h>
#include <gint/mpu/bsc.h>
#include <stdint.h>
#include <string.h>

#ifndef EDL_TAKEOVER_RAM_BYTES
#define EDL_TAKEOVER_RAM_BYTES 0u
#endif

extern const unsigned char edl_takeover_commit[], edl_takeover_commit_end[];
extern const unsigned char edl_takeover_stage[], edl_takeover_stage_end[];
extern const unsigned char edl_takeover_image[], edl_takeover_image_end[];

/* Resolve every source page while gint still owns the TLB. Touch each page
   first so the normal EX-word refill path can populate it. Compare P2 with
   the original data after cache writeback, before abandoning the OS. */
static uint32_t physical_span(const unsigned char *start, uint32_t bytes, uint32_t ram)
{
    uint32_t va = (uint32_t)(uintptr_t)start;
    if (va < 0x70000000u || va >= 0x70020000u || !bytes || bytes > 0x70020000u - va)
        return 0;
    uint32_t page = va & ~4095u, first = page, base = 0;
    for (; page < va + bytes; page += 4096u)
    {
        (void)*(volatile const unsigned char *)(uintptr_t)page;
        uint32_t page_size = 0;
        uint32_t pa = mmu_translate(page, &page_size);
        if (page_size != 4096u || pa == UINT32_MAX || (pa & 4095u))
            return 0;
        if (page == first)
            base = pa;
        else if (pa != base + (page - first))
            return 0;
    }
    uint32_t physical = base + (va - first);
    if (!edl_takeover_span(physical, bytes, ram))
        return 0;
    for (uint32_t off = 0; off < bytes; off += 32u)
        __asm__ volatile("ocbp @%0" : : "r"(va + off) : "memory");
    /* An unaligned cache-line offset can leave one trailing line. */
    __asm__ volatile("ocbp @%0" : : "r"(va + bytes - 1u) : "memory");
    __asm__ volatile("synco" ::: "memory");
    uint32_t p2 = physical | 0xa0000000u;
    if (memcmp(start, (const void *)(uintptr_t)p2, bytes))
        return 0;
    return p2;
}

static int refuse(const char *reason)
{
    dclear(C_WHITE);
    dtext(12, 12, C_BLACK, "Takeover preflight refused");
    dtext(12, 40, C_BLACK, reason);
    dtext(12, 70, C_BLACK, "Press any key to return.");
    dupdate();
    getkey();
    return -2;
}

int main(void)
{
    if (isSH3())
        return refuse("SH7305-class CPU required");
    uint32_t ram = edl_takeover_ram_bytes(SH7305_BSC.CS3BCR.lword, SH7305_BSC.SDCR.lword,
                                         EDL_TAKEOVER_RAM_BYTES);
    uint32_t image_bytes = (uintptr_t)edl_takeover_image_end - (uintptr_t)edl_takeover_image;
    uint32_t commit_bytes = (uintptr_t)edl_takeover_commit_end - (uintptr_t)edl_takeover_commit;
    uint32_t stage_bytes = (uintptr_t)edl_takeover_stage_end - (uintptr_t)edl_takeover_stage;
    if (!ram || !stage_bytes || stage_bytes > EDL_TAKEOVER_ILRAM_BYTES || (stage_bytes & 3u) ||
        !image_bytes || image_bytes > ram - 4096u)
        return refuse("Unknown SDRAM geometry or invalid image");
    dclear(C_WHITE);
    dtext(12, 12, C_BLACK, "Experimental full SDRAM takeover");
    dprint(12, 40, C_BLACK, "RAM: %u MiB; image: %u bytes", (unsigned)(ram >> 20),
           (unsigned)image_bytes);
    dtext(12, 70, C_BLACK, "Close all files before proceeding.");
    dtext(12, 95, C_BLACK, "EXE: erase OS RAM and boot; EXIT: cancel");
    dupdate();
    int key;
    do
    {
        key = getkey().key;
    } while (key != KEY_EXE && key != KEY_EXIT);
    if (key == KEY_EXIT)
        return -2;
    uint32_t source = physical_span(edl_takeover_image, image_bytes, ram);
    uint32_t commit = physical_span(edl_takeover_commit, commit_bytes, ram);
    if (!source || !commit)
        return refuse("D01 backing is not verified contiguous SDRAM");

    /* Last returning C operation. Do not world-switch again: OS state is
       about to disappear. All subsequent instructions are stackless. */
    gint_world_sync();
    cpu_atomic_start();
    volatile uint32_t *dst = (void *)EDL_TAKEOVER_ILRAM;
    const uint32_t *src = (const void *)edl_takeover_stage;
    for (uint32_t i = 0; i < stage_bytes / 4u; i++)
        dst[i] = src[i];
    __asm__ volatile("synco" ::: "memory");
    for (uint32_t i = 0; i < stage_bytes / 4u; i++)
        if (dst[i] != src[i])
            edl_soft_reboot();

    typedef void (*commit_fn)(uint32_t, uint32_t, uint32_t, uint32_t);
    ((commit_fn)(uintptr_t)commit)(source, image_bytes, (EDL_TAKEOVER_BASE | 0x20000000u) + ram,
                                  EDL_TAKEOVER_ILRAM);
    __builtin_unreachable();
}
