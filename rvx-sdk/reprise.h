/* SPDX-License-Identifier: GPL-3.0-only */

/* What the RepriseOS core exports as the library `reprise` (reprise.toml).
 * The core answers the id itself. List it under `[libraries] optional`. The
 * extension then also runs on other cores. These functions are NULL there.
 * Call them through RV_OPTIONAL or test them first. */

#ifndef REPRISE_H
#define REPRISE_H
#include <stdint.h>

/* Copies the stored value of an old firmware preference `key` into `data`.
 * Returns the bytes copied, at most `capacity`, and 0 when it is absent. */
uint32_t (reprise_legacy_preference)(uint32_t key, void *data, uint32_t capacity);

#endif
