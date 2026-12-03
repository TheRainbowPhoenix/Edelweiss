#include "../exword/profile_layout.h"
#include <assert.h>

int main(void)
{
    struct edl_arena a;
    assert(!edl_hosted_layout(0x800000, &a));
    assert(a.arena_start == 0x8c700000 && a.arena_end == 0x8c7f0000);
    assert(a.stack_start == 0x8c7f8000 && a.stack_end == 0x8c800000);
    assert(!edl_hosted_layout(0x1000000, &a));
    assert(a.arena_start == 0x8c800000 && a.stack_end == 0x8c900000);
    assert(edl_hosted_layout(0, &a));
    assert(edl_hosted_layout(0x900000, &a));
    assert(edl_hosted_layout(0x800000, 0));
    assert(!edl_hosted_layout(0x400000, &a));
    assert(a.arena_start == 0x8c300000 && a.stack_end == 0x8c400000);
    assert(!edl_hosted_layout(0x4000000, &a));
    assert(a.arena_start == 0x8c800000 && a.stack_end == 0x8c900000);
    assert(edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c6ff000, 0x2000));
    assert(edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c700000, 1));
    assert(!edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c6ff000, 0x1000));
    assert(!edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c800000, 0x1000));
    assert(!edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c700000, 0));
    return 0;
}
