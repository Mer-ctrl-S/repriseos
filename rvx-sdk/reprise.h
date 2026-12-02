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

/* Whether an installed extension runs, or why it stopped. The core reads
 * every .rvx file in /Reprise/Extensions and /Revola/Extensions at boot. It
 * starts them in path order. One it has yet to start reads as RUNNING. A file
 * it refuses has no manifest. Its category is NONE, it has a path and at most
 * an id, and its state is NO_MEMORY or one from INCOMPATIBLE on. */
enum reprise_extension_state {
    REPRISE_EXTENSION_RUNNING,
    REPRISE_EXTENSION_CONFLICT,       /* `holder` (NULL: the core) holds a content
                                         folder or hook site it needs */
    REPRISE_EXTENSION_NO_LIBRARY,     /* `library` is missing or failed */
    REPRISE_EXTENSION_LIBRARY_SYMBOL, /* `library` lacks a function it imports */
    REPRISE_EXTENSION_NO_MEMORY,
    REPRISE_EXTENSION_SITE_MISMATCH, /* a hook site differs on this firmware */
    REPRISE_EXTENSION_FAILED,        /* any other load failure */
    REPRISE_EXTENSION_CRASHED,       /* reserved: skipped after a crash */
    REPRISE_EXTENSION_INCOMPATIBLE,  /* packed for another API layout or firmware */
    REPRISE_EXTENSION_TOO_NEW,       /* needs a newer RepriseOS */
    REPRISE_EXTENSION_UNREADABLE,    /* damaged, or a manifest the core refuses */
    REPRISE_EXTENSION_DUPLICATE,     /* an earlier file has the same id */
};

/* The manifest's category. */
enum reprise_extension_category {
    REPRISE_CATEGORY_NONE, /* a refused file */
    REPRISE_CATEGORY_EFFECTS,
    REPRISE_CATEGORY_MEDIA,
    REPRISE_CATEGORY_SYSTEM,
    REPRISE_CATEGORY_OTHER,
    REPRISE_CATEGORY_LIBRARY,
};

/* An installed extension. The texts stay valid until the iPod restarts. A
 * manifest text the extension leaves out is "", as are all manifest texts of
 * a refused file. */
struct reprise_extension {
    const char *path; /* "/Reprise/Extensions/balance.rvx" */
    const char *id, *name, *version, *author, *description, *note;
    uint8_t category;  /* reprise_extension_category */
    uint8_t stability; /* 0 unset, 1 alpha, 2 beta, 3 stable */
    uint8_t state;     /* reprise_extension_state */
    uint8_t reserved;
    const char *library; /* the library id NO_LIBRARY and LIBRARY_SYMBOL name */
    const char *holder;  /* the name of the extension CONFLICT names */
    /* The heap it holds (its record, manifest, modules, blocks, files,
     * timers, settings, menu rows and screen layouts) and the most it held
     * since the iPod started. */
    uint32_t live, peak;
};

/* The installed extensions: the ones the core started or tried to start,
 * sorted by path, then the refused files. */
uint32_t (reprise_extension_count)(void);

/* Fills `out` for extension `index`; 0 past the last. */
int (reprise_extension)(uint32_t index, struct reprise_extension *out);

/* Manifest library `n` of extension `index`, the required ones first; sets
 * *optional when `optional` is a pointer. NULL past the last. */
const char *(reprise_extension_library)(uint32_t index, uint32_t n, int *optional);

/* The heap the core holds: the runtime image and its own screens. */
uint32_t (reprise_core_bytes)(void);

#endif
