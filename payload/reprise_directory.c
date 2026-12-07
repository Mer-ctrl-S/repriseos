/* SPDX-License-Identifier: GPL-3.0-only */
#include <stddef.h>
#include <stdint.h>

#include "native/bindings.h"
#include "patch.h"

struct fat_entry {
    uint8_t short_name[11];
    uint8_t attributes;
    uint8_t unused[52];
    uint32_t long_slots, last_slot, checksum, long_sector;
};

struct directory_ref {
    void *volume;
    struct fat_entry *entry;
    uint32_t first_sector, sector, slot, root;
};

struct position {
    void *volume;
    uint32_t start, sector, slot;
};

static struct position reprise;
static uint32_t generation, changes_in_progress;
extern uint32_t cfw_rvx_lock(void);
extern void cfw_rvx_unlock(uint32_t);

_Static_assert(offsetof(struct fat_entry, long_slots) == 64,
               "FAT LFN descriptor offset");
_Static_assert(offsetof(struct fat_entry, long_sector) == 76, "FAT LFN sector offset");

typedef struct directory_ref *(*lookup_fn)(void *, struct directory_ref *, const char *,
                                           void *, unsigned, uint32_t);
typedef void (*release_fn)(struct directory_ref *);

static int reprise_name(const char *name)
{
    const char *lower = "reprise";
    while (*lower) {
        if (((unsigned char)*name++ | 32) != (unsigned)*lower++)
            return 0;
    }
    return !*name;
}

static int is_directory(const struct directory_ref *ref)
{
    return ref && ref->entry && (ref->entry->attributes & 0x10);
}

/* The native matcher builds a fresh reference, including its long-name slots.
 * A seven-letter name fits in one LFN slot, possibly in the preceding sector. */
PATCH_ARM struct directory_ref *cfw_reprise_lookup(void *cursor,
                                                   struct directory_ref *parent,
                                                   const char *name, void *work,
                                                   unsigned mode)
{
    lookup_fn lookup = (lookup_fn)OSOS_FAT_LOOKUP_FROM_SECTOR;
    if (cursor || !parent->root || !reprise_name(name))
        return lookup(cursor, parent, name, work, mode, UINT32_MAX);

    uint32_t irq = cfw_rvx_lock();
    struct position saved = reprise;
    uint32_t epoch = generation;
    cfw_rvx_unlock(irq);

    if (saved.start && saved.volume == parent->volume) {
        struct directory_ref *ref = lookup(NULL, parent, name, work, mode, saved.start);
        irq = cfw_rvx_lock();
        int valid = epoch == generation && is_directory(ref) &&
                    ref->sector == saved.sector && ref->slot == saved.slot;
        if (!valid && epoch == generation)
            reprise.volume = NULL;
        cfw_rvx_unlock(irq);
        if (valid)
            return ref;
        if (ref)
            ((release_fn)OSOS_FAT_RELEASE_DIRECTORY)(ref);
    }

    struct directory_ref *ref = lookup(NULL, parent, name, work, mode, UINT32_MAX);
    if (is_directory(ref) && ref->entry->long_slots <= 1) {
        uint32_t start = ref->entry->long_slots ? ref->entry->long_sector : ref->sector;
        irq = cfw_rvx_lock();
        if (epoch == generation && !changes_in_progress && start)
            reprise = (struct position){parent->volume, start, ref->sector, ref->slot};
        cfw_rvx_unlock(irq);
    }
    return ref;
}

/* A lookup that overlaps a write or remount must never republish an old sector. */
static void begin_change(void)
{
    uint32_t irq = cfw_rvx_lock();
    reprise.volume = NULL;
    generation++;
    changes_in_progress++;
    cfw_rvx_unlock(irq);
}

static void end_change(void)
{
    uint32_t irq = cfw_rvx_lock();
    changes_in_progress--;
    generation++;
    cfw_rvx_unlock(irq);
}

PATCH_ARM void cfw_reprise_invalidate_volume(void *volume)
{
    begin_change();
    ((void (*)(void *))OSOS_FAT_INVALIDATE_VOLUME)(volume);
    end_change();
}

int cfw_reprise_reload_database(void *database)
{
    begin_change();
    int result = ((int (*)(void *))OSOS_MEDIA_DATABASE_RELOAD)(database);
    end_change();
    return result;
}

PATCH_ARM int cfw_reprise_volume_write(unsigned drive, uint32_t sector, void *data,
                                       unsigned count, unsigned flags)
{
    typedef int (*write_fn)(unsigned, uint32_t, void *, unsigned, unsigned);
    begin_change();
    int result = ((write_fn)OSOS_FAT_WRITE_SECTORS)(drive, sector, data, count, flags);
    end_change();
    return result;
}
