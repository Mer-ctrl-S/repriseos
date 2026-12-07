/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include "../../../payload/rvx/push.h"

int main(void)
{
    uint8_t early = PUSH_OPENED | PUSH_LAYOUT_CHANGED;
    uint8_t late = PUSH_OPENED | PUSH_LAYOUT_CHANGED;

    assert(!push_ready(&early, PUSH_LAYOUT_CHANGED));
    assert(!push_ready(&early, PUSH_LAYOUT_CHANGED));
    assert(!push_ready(&late, PUSH_OPENED));
    assert(push_ready(&early, PUSH_OPENED));
    assert(!push_ready(&early, PUSH_LAYOUT_CHANGED));
    assert(push_ready(&late, PUSH_LAYOUT_CHANGED));
    assert(!push_ready(&late, PUSH_OPENED));

    uint8_t closed = 0;
    assert(!push_ready(&closed, PUSH_LAYOUT_CHANGED));
    assert(!push_ready(&closed, PUSH_OPENED));
    return 0;
}
