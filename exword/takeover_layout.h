#ifndef EDL_TAKEOVER_LAYOUT_H
#define EDL_TAKEOVER_LAYOUT_H
#include <stdint.h>

#define EDL_TAKEOVER_BASE 0x8c000000u
#define EDL_TAKEOVER_PHYSICAL 0x0c000000u
#define EDL_TAKEOVER_MIN_RAM 0x00400000u
#define EDL_TAKEOVER_MAX_RAM 0x04000000u
#define EDL_TAKEOVER_ILRAM 0xe5200000u
#define EDL_TAKEOVER_ILRAM_BYTES 4096u

/* Known CS3 SDRAM bus geometry, not an OS/firmware fingerprint. The
   ROMs use CS3BCR=0x24924400 and SDCR=0xa08 / 0xa09. Other geometries
   require an explicit, independently verified RAM size. */
static inline uint32_t edl_takeover_ram_bytes(uint32_t cs3bcr, uint32_t sdcr, uint32_t override)
{
    if ((cs3bcr & 0xf600u) != 0x4400u)
        return 0;
    if (override)
        return override >= EDL_TAKEOVER_MIN_RAM && override <= EDL_TAKEOVER_MAX_RAM &&
                       !(override & (override - 1u))
                   ? override
                   : 0;
    switch (sdcr & 0x1bu)
    {
    case 8:
        return 0x00800000u;
    case 9:
        return 0x01000000u;
    default:
        return 0;
    }
}

/* Source is the immutable D01 image in physical SDRAM, not an OS heap or
   scratch lease. Destination is the lowest word of SDRAM. A forward copy
   remains correct even if source overlaps destination. */
static inline int edl_takeover_span(uint32_t physical, uint32_t bytes, uint32_t ram)
{
    return ram >= EDL_TAKEOVER_MIN_RAM && ram <= EDL_TAKEOVER_MAX_RAM && !(ram & (ram - 1u)) &&
           bytes && !(bytes & 3u) && !(physical & 3u) && physical >= EDL_TAKEOVER_PHYSICAL &&
           physical - EDL_TAKEOVER_PHYSICAL <= ram &&
           bytes <= ram - (physical - EDL_TAKEOVER_PHYSICAL);
}
#endif
