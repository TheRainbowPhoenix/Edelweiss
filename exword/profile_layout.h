#ifndef EDL_PROFILE_LAYOUT_H
#define EDL_PROFILE_LAYOUT_H
#include "scratch.h"
#include "takeover_layout.h"

/* Reuse the two established borrowed arenas by hardware RAM size.
   Other explicitly verified sizes use the nearest compatible layout. */
#define EDL_HOSTED_WINDOW 0x00100000u

static inline int edl_hosted_layout(uint32_t ram, struct edl_arena *out)
{
    if (!out || ram < EDL_TAKEOVER_MIN_RAM || ram > EDL_TAKEOVER_MAX_RAM)
        return -1;
    if (ram & (ram - 1u))
        return -1;
    uint32_t offset = ram >= 0x1000000u ? 0x800000u : ram - EDL_HOSTED_WINDOW;
    uint32_t end = EDL_TAKEOVER_BASE + offset + EDL_HOSTED_WINDOW;
    *out = (struct edl_arena){0};
    out->arena_start = end - EDL_HOSTED_WINDOW;
    out->arena_end = end - EDL_SCRATCH_PAGE;
    out->stack_start = end - EDL_SCRATCH_STACK;
    out->stack_end = end;
    return 0;
}

/* Compare physical intervals without overflowing on malformed inputs.
   P1 and P2 aliases are normalized by the caller. */
static inline int edl_hosted_overlap(uint32_t start, uint32_t end, uint32_t address, uint32_t bytes)
{
    if (!bytes || start >= end || address >= end)
        return 0;
    return address >= start || bytes > start - address;
}
#endif
