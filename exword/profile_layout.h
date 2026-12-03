#ifndef EDL_PROFILE_LAYOUT_H
#define EDL_PROFILE_LAYOUT_H
#include "scratch.h"
#include "takeover_layout.h"

/* Generic hosted fallback: only propose complete 1 MiB windows in the
   upper half of the configured SDRAM. Geometry alone is NOT ownership. */
#define EDL_HOSTED_WINDOW 0x00100000u

static inline int edl_hosted_candidate(uint32_t ram, unsigned index, struct edl_arena *out)
{
    if (!out || ram < EDL_TAKEOVER_MIN_RAM || ram > EDL_TAKEOVER_MAX_RAM ||
        (ram & (ram - 1u)) || index >= ram / EDL_HOSTED_WINDOW / 2u)
        return -1;
    uint32_t end = EDL_TAKEOVER_BASE + ram - index * EDL_HOSTED_WINDOW;
    *out = (struct edl_arena){.arena_start = end - EDL_HOSTED_WINDOW,
                             .arena_end = end - EDL_SCRATCH_PAGE,
                             .stack_start = end - EDL_SCRATCH_STACK,
                             .stack_end = end};
    return 0;
}

/* Compare physical intervals without overflowing on malformed inputs.
   P1 and P2 aliases are normalized by the caller. */
static inline int edl_hosted_overlap(uint32_t start, uint32_t end, uint32_t address, uint32_t bytes)
{
    return bytes && start < end && address < end &&
           (address >= start || bytes > start - address);
}
#endif
