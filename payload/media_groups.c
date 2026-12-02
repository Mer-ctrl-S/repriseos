/* SPDX-License-Identifier: GPL-3.0-only */
#include "../rvx-sdk/osos-2.0.5.h"
#include "patch.h"

/* The grouped browser compares each track's name with a copy of the previous
 * group name. The caller has already checked their lengths. Preserve native
 * collation for distinct spellings and its lazy initialization on first use. */
PATCH_ARM int cfw_compare_group_name(void *context, const uint16_t *previous,
                                     uint32_t units, const uint16_t *current,
                                     uint32_t current_units)
{
    if (*(volatile uint32_t *)ADDR_SongText_CompareOptions) {
        uint32_t i = 0;
        while (i < units && previous[i] == current[i])
            i++;
        if (i == units)
            return 0;
    }
    return ((__typeof__(&SongText_CompareUtf16))ADDR_SongText_CompareUtf16)(
        context, previous, units, current, current_units);
}

PATCH_CALL(SITE_MediaBrowser_BuildGroupedValues_CompareUtf16_call,
           ADDR_SongText_CompareUtf16, cfw_compare_group_name);

/* These branches in MediaBrowser_EvaluateEntryFilters follow an empty filter.
 * The match bits are still the ones the preceding predicate tested. Continue
 * at the next predicate's field read, retaining its native comparison hook. */
#define BEQ_WORD(site, target) (0x0a000000u | (((target) - (site) - 8u) >> 2))
#define EMPTY_FILTER(site, previous, next)                                             \
    PATCH_WORD(site, BEQ_WORD(site, previous), BEQ_WORD(site, next))

EMPTY_FILTER(0x080d7b3c, 0x080d7b88, 0x080d7b9c); /* genre to artist */
EMPTY_FILTER(0x080d7ba8, 0x080d7be4, 0x080d7bf8); /* artist to composer */
EMPTY_FILTER(0x080d7c04, 0x080d7c40, 0x080d7c54); /* composer to album */
EMPTY_FILTER(0x080d7c60, 0x080d7c9c, 0x080d7cb0); /* album to compilations */
EMPTY_FILTER(0x080d7cb8, 0x080d7ccc, 0x080d7ce0); /* include to exclude compilations */
EMPTY_FILTER(0x080d7d14, 0x080d7d4c, 0x080d7d60); /* podcast to second group kind */
EMPTY_FILTER(0x080d7d24, 0x080d7db4, 0x080d7dc8); /* empty podcast group */
EMPTY_FILTER(0x080d7d78, 0x080d7db4, 0x080d7dc8); /* empty second group */
EMPTY_FILTER(0x080d7dd0, 0x080d7df8, 0x080d7e0c); /* include to exclude media kinds */
EMPTY_FILTER(0x080d7e14, 0x080d7e38, 0x080d7e4c); /* excluded kinds to series */
EMPTY_FILTER(0x080d7e58, 0x080d7e94, 0x080d7ea8); /* series to season */

/* The cache hit already has the two match bits in r0. */
PATCH_WORD(0x080d7ab8, 0x1a000105, 0x1a000108);
