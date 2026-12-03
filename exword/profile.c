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
static int clear_on_release;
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
/* Snapshot both active translation arrays. Reject a candidate if even
   one live translation points into it. These are diagnostics, not a lease;
   firmware can use P1 directly or refill a new page after this check. */
static int mapped_overlap(const struct edl_arena *a)
{
    uint32_t start = a->arena_start & 0x1fffffffu;
    uint32_t end = a->stack_end & 0x1fffffffu;
    for (unsigned i = 0; i < 64; i++)
    {
        const volatile utlb_addr_t *addr = utlb_addr(i);
        const volatile utlb_data_t *data = utlb_data(i);
        if (!addr->V || !data->V)
            continue;
        unsigned shift = ((data->SZ1 << 1) | data->SZ2) << 3;
        uint32_t size = 1u << ((0x14100c0au >> shift) & 255u);
        uint32_t physical = ((uint32_t)data->PPN << 10) & ~(size - 1u);
        if (edl_hosted_overlap(start, end, physical, size))
            return 1;
    }
    for (unsigned i = 0; i < 4; i++)
    {
        const volatile itlb_addr_t *addr = itlb_addr(i);
        const volatile itlb_data_t *data = itlb_data(i);
        if (!addr->V || !data->V)
            continue;
        unsigned shift = ((data->SZ1 << 1) | data->SZ0) << 3;
        uint32_t size = 1u << ((0x14100c0au >> shift) & 255u);
        uint32_t physical = ((uint32_t)data->PPN << 10) & ~(size - 1u);
        if (edl_hosted_overlap(start, end, physical, size))
            return 1;
    }
    return 0;
}

static int native_mapped_overlap(struct edl_arena *a)
{
    cpu_atomic_start();
    int rc = mapped_overlap(a);
    cpu_atomic_end();
    return rc;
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

/* Refuse nonzero RAM; check each page against power-of-two lower aliases.
   Never write to a lower alias deliberately. Restore the candidate word
   before continuing or rejecting. The test only proves a sampled snapshot,
   not OS lifetime ownership. All addresses are within configured SDRAM. */
static int generic_probe(const struct edl_arena *a, uint32_t ram)
{
    int rc = -13;
    if (resident_overlap(a) || gint_world_switch(GINT_CALL(native_mapped_overlap, (void *)a)))
        return rc;
    cpu_atomic_start();
    if (mapped_overlap(a))
        goto done;
    for (uint32_t p = a->arena_start; p < a->stack_end; p += 32)
        __asm__ volatile("ocbp @%0" : : "r"(p) : "memory");
    __asm__ volatile("synco" ::: "memory");
    for (uint32_t p = a->arena_start; p < a->stack_end; p += 4)
        if (*(volatile uint32_t *)(uintptr_t)(p | 0x20000000u))
            goto done;
    rc = -14;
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
        if (saved)
            goto done;
        *target = 0xa53cc35au;
        __asm__ volatile("synco" ::: "memory");
        int good = *target == 0xa53cc35au;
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

static int generic_init(void)
{
    if (isSH3())
        return -15;
    uint32_t bcr = SH7305_BSC.CS3BCR.lword;
    uint32_t sdcr = SH7305_BSC.SDCR.lword;
    uint32_t ram = edl_takeover_ram_bytes(bcr, sdcr, EDL_HOSTED_RAM_BYTES);
    if (!ram)
        return -15;
    struct edl_arena candidate;
    for (unsigned i = 0; !edl_hosted_candidate(ram, i, &candidate); i++)
    {
        int rc = generic_probe(&candidate, ram);
        if (rc == -14)
            return rc; /* Mirrored or unwritable RAM: stop probing. */
        if (!rc)
        {
            edl_active_arena = candidate;
            return 0;
        }
    }
    return -13;
}

int edl_profile_init(void)
{
    edl_current = edl_firmware_detect(rom_read, NULL);
    memset(&edl_active_arena, 0, sizeof edl_active_arena);
    clear_on_release = 0;
    /* A fingerprint selects a known layout and battery routine, not
       permission to launch. Unknown ROMs try the generic SDRAM path.
       Never reuse the syscall AE buffer: native I/O can overwrite it. */
    if (!edl_current)
        return generic_init();
    edl_active_arena = (struct edl_arena){.arena_start = edl_current->arena_start,
                                          .arena_end = edl_current->arena_end,
                                          .stack_start = edl_current->stack_start,
                                          .stack_end = edl_current->stack_end};
    if (edl_current->arena_start < 0x8c800000)
        return 0;
    /* D6600: reject 8-MiB aliases before touching the extended arena. Each
       probe restores both words with interrupts masked, using uncached P2.
       Flush lower aliases first so a later dirty eviction cannot undo this. */
    cpu_atomic_start();
    int rc = 0;
    for (uint32_t p = edl_current->arena_start; p < edl_current->stack_end; p += 4096)
    {
        uint32_t low = p - 0x800000;
        __asm__ volatile("ocbp @%0" ::"r"(low) : "memory");
        __asm__ volatile("ocbp @%0" ::"r"(p) : "memory");
        __asm__ volatile("synco" ::: "memory");
        volatile uint32_t *a = (void *)(uintptr_t)(p | 0x20000000);
        volatile uint32_t *b = (void *)(uintptr_t)(low | 0x20000000);
        uint32_t av = *a, bv = *b, pattern = ~bv;
        *a = pattern;
        __asm__ volatile("synco" ::: "memory");
        if (*a != pattern || *b != bv)
            rc = -14;
        *a = av;
        *b = bv;
        __asm__ volatile("synco" ::: "memory");
        if (rc)
            break;
    }
    cpu_atomic_end();
    if (rc)
        return rc;
    for (uint32_t p = edl_current->arena_start; p < edl_current->stack_end; p += 32)
        __asm__ volatile("ocbp @%0" ::"r"(p) : "memory");
    __asm__ volatile("synco" ::: "memory");
    /* The supplied D6600 RAM dump has an empty upper 8 MiB. Refuse a ROM
       variant that is already using this candidate area. This is a guard,
       not an allocator reservation or a claim of support for unknown ROMs. */
    for (uint32_t p = edl_current->arena_start; p < edl_current->stack_end; p += 4)
        if (*(volatile uint32_t *)(uintptr_t)(p | 0x20000000))
            return -13;
    clear_on_release = 1;
    return 0;
}
void edl_profile_release(void)
{
    /* A generic arena is not a lease. Do not clear it again at exit:
       the terminal ROM reboot will reinitialize memory. */
    if (!clear_on_release)
        return;
    clear_on_release = 0;
    for (uint32_t p = edl_current->arena_start; p < edl_current->stack_end; p += 32)
        __asm__ volatile("ocbp @%0" ::"r"(p) : "memory");
    __asm__ volatile("synco" ::: "memory");
    memset((void *)(uintptr_t)(edl_current->arena_start | 0x20000000), 0,
           edl_current->stack_end - edl_current->arena_start);
    __asm__ volatile("synco" ::: "memory");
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
