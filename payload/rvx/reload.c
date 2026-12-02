/* SPDX-License-Identifier: GPL-3.0-only */

/* Apple's music reload and the dialog that offers it. The reload is the one
 * Apple runs after disk mode: App_PrepareDiskMode saves everything and drops
 * the TrackData and the browsers' lists, the disk-mode state steps to Active
 * with the flag that skips the real disk mode, and App_StartMusicLoading runs
 * Library_LoadDatabases on its own task; its poll finishes through
 * App_ExitDiskMode, back on the main menu, which pops the runtime's loading
 * screen pushed over it. One runtime dialog serves every caller: its title
 * and detail are read on every draw, so they point at the caller's strings
 * until the caller goes. */

#include "native_ui.h"
#include "patch.h"

static int chosen(const struct context *ctx, u32 index);

static const char *const buttons[] = {"Reload", "Later"};

static struct screen dialog = {
    .id = "core.reload",
    .title = "",
    .kind = RV_SCREEN_KIND_DIALOG,
    .dialog = {.message = "Reload the music library?",
               .buttons = buttons,
               .count = 2,
               .initial = 1,
               .chosen = chosen},
};

/* Apple's load progress, the range its disk-mode Loading bar reads; its
 * poll moves it while the databases load. */
static void load_bar(const struct context *ctx, u32 *value, u32 *maximum)
{
    (void)ctx;
    uint8_t *model = *(uint8_t **)ADDR_DiskModeModel_Instance;
    if (!model)
        return;
    int32_t at = RV_FIELD(model, DiskModeModel_progress_value, int32_t);
    int32_t end = RV_FIELD(model, DiskModeModel_progress_maximum, int32_t);
    *value = at > 0 ? (u32)at : 0;
    *maximum = end > 0 ? (u32)end : 0;
}

/* The title is the caller's, copied: the screen outlives a caller that goes
 * during the load. */
static char loading_title[32];

/* A cut title ends on a whole UTF-8 character. */
static void copy_title(const char *title)
{
    char *end =
        core_put_text(loading_title, loading_title + sizeof loading_title, title);
    if (((uint8_t)title[end - loading_title] & 0xc0) != 0x80)
        return;
    while (end > loading_title && ((uint8_t)end[-1] & 0xc0) == 0x80)
        end--;
    if (end > loading_title)
        end--;
    *end = 0;
}

static const struct screen loading = {
    .id = "core.loading",
    .title = loading_title,
    .kind = RV_SCREEN_KIND_PROGRESS,
    .progress = {.message = "Reloading Media Library", .bar = load_bar},
};

static Pkg *caller;
static void (*later)(void *);
static void *later_arg;
static uint8_t choosing; /* inside the dialog's chosen */

static void forget(void)
{
    caller = NULL;
    later = NULL;
    later_arg = NULL;
    dialog.title = "";
    dialog.dialog.detail = NULL;
}

/* In disk mode Apple hands the volumes to the computer: it closes the fonts
 * and unmounts the built-in volume they live on. The runtime's reload hands
 * nothing over, so both steps are skipped: the open fonts draw any title
 * while the library loads, and the load finds the volume mounted. */
static uint8_t reloading;

static u32 handover(const void *next)
{
    return reloading ? 0 : rvx_next(next, 0, 0, 0, 0, 0, 0);
}

static const struct rvx_hook handover_hooks[] = {
    {0x77e6e334 /* System_PrepareDiskMode_FontCacheCloseAll_call */, (u32)handover, 0,
     0, 0},
    {0x6dd16ff8 /* System_PrepareDiskMode_ReleaseVolumes_call */, (u32)handover, 0, 0,
     0},
};

static void *app(void)
{
    return *(void **)ADDR_App;
}

/* Disk mode leaves Idle for the reload and returns once the load has ended. */
static int idle(void)
{
    return RV_FIELD(app(), App_disk_mode_state, uint8_t) == DiskModeState_Idle;
}

/* Only from Idle with the data volume the OS's: a sync or another disk-mode
 * step in progress would ignore the state steps after the library was
 * dropped, and App_StartMusicLoading returns early unless the arbiter's owner
 * is DiskClient. */
static int ready(void)
{
    return idle() && RV_FIELD((void *)ADDR_StorageArbiter, StorageArbiter_owner,
                              void *) == (void *)ADDR_DiskClient;
}

/* The loading screen goes up first: without it the reload does not start. */
static int reload(const char *title)
{
    if (!ready())
        return CONFLICT;
    copy_title(title ? title : "");
    if (rvx_open_core(&loading, NULL, NULL) != OK)
        return NO_MEMORY;
    void *a = app();
    reloading = 1;
    NATIVE_CALL(App_PrepareDiskMode)(a);
    reloading = 0;
    NATIVE_CALL(App_SetDiskModeState)(a, DiskModeState_Requested);
    NATIVE_CALL(App_SetDiskModeState)(a, DiskModeState_Waiting);
    NATIVE_CALL(App_SetDiskModeState)(a, DiskModeState_Entering);
    NATIVE_CALL(App_SetDiskModeState)(a, DiskModeState_Active);
    NATIVE_CALL(App_StartMusicLoading)(a);
    return OK;
}

/* The loading screen is titled with the caller's manifest name. */
int rvx_library_reload(Pkg *p)
{
    if (!p)
        return BAD_ARGUMENT;
    const struct rvx_manifest *m = p->manifest;
    return reload(m->text[1] < m->strings ? p->strings + m->text[1] : p->id);
}

/* Reload leaves the dialog under the loading screen: the load's finish pops
 * both to the main menu, also when the caller sits on the main menu. */
static int chosen(const struct context *ctx, u32 index)
{
    (void)ctx;
    if (index != 0) {
        if (later) {
            choosing = 1;
            later(later_arg);
            choosing = 0;
        }
        return 1;
    }
    return reload(dialog.title) != OK;
}

static int dialog_open(void)
{
    for (struct frame *f = rvx_top; f; f = f->parent)
        if (f->screen == &dialog)
            return 1;
    return 0;
}

int rvx_library_reload_offer(Pkg *p, const char *title, const char *detail,
                             void (*later_)(void *), void *arg)
{
    if (!p || !title)
        return BAD_ARGUMENT;
    if (dialog_open() || !ready())
        return CONFLICT;
    caller = p;
    later = later_;
    later_arg = arg;
    dialog.title = title;
    dialog.dialog.detail = detail;
    if (rvx_open_core(&dialog, NULL, rvx_origin ? rvx_origin->controller : NULL) == OK)
        return OK;
    forget();
    return NO_MEMORY;
}

void rvx_forget_reload(Pkg *p, const void *start, u32 bytes)
{
    if (!caller || caller != p)
        return;
    const void *pointers[] = {(const void *)later, later_arg, dialog.title,
                              dialog.dialog.detail};
    int inside = 0;
    for (u32 i = 0; i < sizeof pointers / sizeof pointers[0] && !inside; i++)
        inside = (uintptr_t)pointers[i] - (uintptr_t)start < bytes;
    if (!inside)
        return;
    /* From inside Later the dialog's own event pops it once `later` returns. */
    struct frame *top = rvx_shown();
    int open = top && top->screen == &dialog && !choosing;
    forget();
    if (open && idle())
        rvx_pop(NULL);
}

void rvx_reload_register(void)
{
    for (u32 i = 0; i < sizeof handover_hooks / sizeof handover_hooks[0]; i++)
        rvx_bind_core(handover_hooks + i);
}
