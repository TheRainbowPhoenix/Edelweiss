#include "../exword/takeover_layout.h"
#include <assert.h>

int main(void)
{
    assert(edl_takeover_ram_bytes(0x24924400, 0xa08, 0) == 0x800000);
    assert(edl_takeover_ram_bytes(0x24924400, 0xe09, 0) == 0x1000000);
    assert(!edl_takeover_ram_bytes(0, 0xa09, 0));
    assert(!edl_takeover_ram_bytes(0x24924400, 0xa0b, 0));
    assert(edl_takeover_ram_bytes(0x24924400, 0xa0b, 0x2000000) == 0x2000000);
    assert(!edl_takeover_ram_bytes(0x24924400, 0xa0b, 0x1800000));
    assert(edl_takeover_span(0x0c000000, 4, 0x800000));
    assert(edl_takeover_span(0x0c7ffffc, 4, 0x800000));
    assert(!edl_takeover_span(0x0c7ffffc, 8, 0x800000));
    assert(!edl_takeover_span(0x0bfffffc, 4, 0x800000));
    assert(!edl_takeover_span(0x0c000001, 4, 0x800000));
    assert(!edl_takeover_span(0x0c000000, 3, 0x800000));
    assert(!edl_takeover_span(0x0c000000, 0, 0x800000));
    assert(!edl_takeover_span(0x0c000000, 4, 0x900000));
    return 0;
}
