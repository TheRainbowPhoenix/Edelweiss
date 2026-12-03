#include "host.h"
#include "profile_layout.h"
#include <gint/display.h>
#include <gint/hardware.h>
#include <gint/mmu.h>
#include <gint/mpu/bsc.h>
#include <string.h>
#include <gint/gint.h>
#include <gint/cpu.h>

const struct edl_firmware *edl_current;
struct edl_arena edl_active_arena;
#ifndef EDL_HOSTED_RAM_BYTES
#define EDL_HOSTED_RAM_BYTES 0u
#endif

/* Read-only diagnostic: the returned region can be overwritten by the
   firmware at any time. Never make it the executable / stack arena. */
int edl_syscall_ae_probe(struct edl_arena *out)
{
    if (!out)
        return -1;
    uint32_t bytes = 0;
    uint32_t address = (uint32_t)edl_os_call(0xae, 3u, (uint32_t)(uintptr_t)&bytes, 0u, 0u);
    return edl_scratch_layout(address, bytes, out);
}

static int rom_read(uint32_t address, void *out, size_t size, void *ctx)
{
    (void)ctx;
    memcpy(out, (const void *)(uintptr_t)address, size);
    return 0;
}
static int resident_overlap(const struct edl_arena *a)
{
    uint32_t start = a->arena_start & 0x1fffffffu;
    uint32_t end = a->stack_end & 0x1fffffffu;
    uint32_t image = mmu_exword_rom();
    uint32_t uram = (uintptr_t)mmu_uram() & 0x1fffffffu;
    uint16_t *vram1, *vram2;
    dgetvram(&vram1, &vram2);
    return edl_hosted_overlap(start, end, image, 0x20000u) ||
           edl_hosted_overlap(start, end, uram, mmu_uram_size()) ||
           edl_hosted_overlap(start, end, (uintptr_t)vram1 & 0x1fffffffu, DWIDTH * DHEIGHT * 2u) ||
           edl_hosted_overlap(start, end, (uintptr_t)vram2 & 0x1fffffffu, DWIDTH * DHEIGHT * 2u);
}

/* Probe hardware aliases, not whether the RAM looks empty. Restore each
   word immediately. This is intentionally a borrowed, not allocated, arena. */
static int generic_probe(const struct edl_arena *a, uint32_t ram)
{
    if (resident_overlap(a))
        return -13;
    cpu_atomic_start();
    int rc = -14;
    for (uint32_t p = a->arena_start; p < a->stack_end; p += 32)
        __asm__ volatile("ocbp @%0" : : "r"(p) : "memory");
    __asm__ volatile("synco" ::: "memory");
    for (uint32_t p = a->arena_start; p < a->stack_end; p += 4096)
    {
        uint32_t offset = p - EDL_TAKEOVER_BASE;
        volatile uint32_t *target = (void *)(uintptr_t)(p | 0x20000000u);
        uint32_t prior[6], count = 0;
        for (uint32_t bit = EDL_HOSTED_WINDOW; bit < ram; bit <<= 1)
        {
            uint32_t other = EDL_TAKEOVER_BASE + (offset ^ bit);
            __asm__ volatile("ocbp @%0" : : "r"(other) : "memory");
            __asm__ volatile("synco" ::: "memory");
            prior[count++] = *(volatile uint32_t *)(uintptr_t)(other | 0x20000000u);
        }
        uint32_t saved = *target;
        uint32_t pattern = ~saved;
        *target = pattern;
        __asm__ volatile("synco" ::: "memory");
        int good = *target == pattern;
        count = 0;
        for (uint32_t bit = EDL_HOSTED_WINDOW; bit < ram; bit <<= 1)
        {
            uint32_t other = EDL_TAKEOVER_BASE + (offset ^ bit);
            if (*(volatile uint32_t *)(uintptr_t)(other | 0x20000000u) != prior[count++])
                good = 0;
        }
        *target = saved;
        __asm__ volatile("synco" ::: "memory");
        if (!good)
            goto done;
    }
    rc = 0;
done:
    cpu_atomic_end();
    return rc;
}

int edl_profile_init(void)
{
    edl_current = NULL;
    memset(&edl_active_arena, 0, sizeof edl_active_arena);
    if (isSH3())
        return -15;
    uint32_t ram = edl_takeover_ram_bytes(SH7305_BSC.CS3BCR.lword, SH7305_BSC.SDCR.lword,
                                          EDL_HOSTED_RAM_BYTES);
    struct edl_arena arena;
    if (edl_hosted_layout(ram, &arena))
        return -15;
    /* Fingerprints are optional battery/diagnostic metadata only. */
    edl_current = edl_firmware_detect(rom_read, NULL);
    int rc = generic_probe(&arena, ram);
    if (rc)
        return rc;
    edl_active_arena = arena;
    return 0;
}

void edl_profile_release(void)
{
    /* No bulk wipe: the terminal warm reboot resets firmware state.
       Ordinary ELF BSS initialization and payload writes are unchanged. */
}
void edl_sync_code(void)
{
    __asm__ volatile("synco" ::: "memory");
    for (uint32_t p = edl_active_arena.arena_start; p < edl_active_arena.arena_end; p += 32)
        __asm__ volatile("icbi @%0" ::"r"(p) : "memory");
    __asm__ volatile("synco" ::: "memory");
}
static int battery_native(void)
{
    int (*above_low)(void) = (void *)(uintptr_t)edl_current->battery;
    int rc = above_low();
    return rc == 0 || rc == 1 ? rc : -1;
}
int edl_battery_state(void)
{
    return edl_current ? gint_world_switch(GINT_CALL(battery_native)) : -1;
}

/* Diagnostic only: the active profile must match the *exact* known A8500
   ROM fingerprints. No mapping, allocation, write or ownership assumption. */
int edl_a8500_scratch_probe(struct edl_scratch_range *out)
{
    if (!out || edl_current != &edl_firmwares[0])
        return -1;
    uint32_t size = 0;
    uint32_t address = (uint32_t)edl_os_call(0xae, 3u, (uint32_t)(uintptr_t)&size, 0u, 0u);
    return edl_a8500_scratch_validate(address, size, out);
}
