#include "../exword/profile_layout.h"
#include <assert.h>

int main(void)
{
    struct edl_arena a;
    assert(!edl_hosted_candidate(0x800000, 0, &a));
    assert(a.arena_start == 0x8c700000 && a.arena_end == 0x8c7f0000);
    assert(a.stack_start == 0x8c7f8000 && a.stack_end == 0x8c800000);
    assert(!edl_hosted_candidate(0x1000000, 0, &a));
    assert(a.arena_start == 0x8cf00000 && a.stack_end == 0x8d000000);
    assert(!edl_hosted_candidate(0x1000000, 7, &a));
    assert(a.arena_start == 0x8c800000 && a.stack_end == 0x8c900000);
    assert(edl_hosted_candidate(0x1000000, 8, &a));
    assert(edl_hosted_candidate(0, 0, &a));
    assert(edl_hosted_candidate(0x900000, 0, &a));
    assert(edl_hosted_candidate(0x800000, 0, 0));
    assert(!edl_hosted_candidate(0x400000, 1, &a));
    assert(a.arena_start == 0x8c200000 && a.stack_end == 0x8c300000);
    assert(!edl_hosted_candidate(0x4000000, 31, &a));
    assert(a.arena_start == 0x8e000000 && a.stack_end == 0x8e100000);
    assert(edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c6ff000, 0x2000));
    assert(edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c700000, 1));
    assert(!edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c6ff000, 0x1000));
    assert(!edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c800000, 0x1000));
    assert(!edl_hosted_overlap(0x0c700000, 0x0c800000, 0x0c700000, 0));
    return 0;
}
