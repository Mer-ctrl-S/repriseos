# Hook sites

Apple code runs from DRAM, so the payload patches it at run time. `payload/rvx/site_table.inc` lists every named site, and extensions bind handlers to them by id. A bound site branches to one of 224 vectors in `payload/rvx/arm.S`, which saves r0-r12 and lr and calls the dispatcher in `payload/rvx/hooks.c`; an `INSERT` site branches to its own vector.

## Site rows

A row is `{id, address, stock word, kind, chain, argc, copy}`, with the site name in a comment.

| Field | |
|---|---|
| id | the site id, see [Site ids](#site-ids) |
| address | the patched word |
| stock word | the word Apple has there; the first bind refuses any other word unless the address lies in one of the payload's own patches |
| kind | what the word is, see below |
| chain | 1 when several filters may share the site, 0 for an exclusive site |
| argc | Apple's register arguments in the low four bits, its stack arguments in the high four |
| copy | registers that supply arguments, see below |

| Kind | Patches |
|---|---|
| `CALL` | a `BL`, a register `BLX` whose target is read from the register at each call, or on an exclusive site any other instruction, replaced by a `BL` |
| `VTABLE` | a pointer in a vtable or table |
| `WORD` | an instruction, constant or table entry, replaced by the hook's word or pointer |
| `INSERT` | an ordinary instruction, replaced by a `B` to a vector that keeps every register and the flags |
| `BRANCH` | a `B` over a one-word tail-call thunk; handled like a `CALL` |
| `ENTRY` | the first word of a function |
| `ENTRY_NORETURN` | as `ENTRY`; no row uses it |

Every site is patched when the first handler binds and restored when the last one unbinds. A `CALL` over a `BL` or `BLX`, a `BRANCH` and a `VTABLE` chain end in Apple's original target. A `CALL` over another instruction and an `INSERT` chain end in a `rv_hook_next` that returns 0, so the handler does the replaced instruction's work. An `ENTRY` patch is a `B` over the first word; the chain ends in a replay stub that runs the stock word and jumps to the second word, so the stock word must be position-independent. When the entry holds one of the payload's own two-word jumps, the chain ends in the payload's code. The `INSERT` vector restores every register, r0 included, and the flags, discards the handler's result and returns to the instruction after the patch. The only `INSERT` row, `TrackData_ArtworkId_word`, has its vector, slot and return address in `arm.S` and `hooks.c`; another `INSERT` row needs its own vector.

Binding and unbinding run with IRQ and FIQ masked. A word in a read-only section is written through the uncached DRAM alias; every write cleans the data cache line and invalidates the instruction cache.

`copy` hands the handler arguments from registers other than their own, such as callee-saved ones. Bits 0-15 hold four bits per argument 0 to 3 naming the register that supplies it, 0 for the argument's own register. Bits 16-19 name a register the dispatcher stores in the second word of the continuation `next` points at. The handler reads it with `rv_hook_added(next)` and passes Apple's arguments alone to `rv_hook_next`.

## Handlers

A handler receives the Apple arguments followed by `next`: in the register after the last register argument, or for four register arguments as the first stack argument, ahead of Apple's stack arguments. A handler gets at most seven values. `next` is valid during the handler call only. Its result returns in r0; r1-r3 keep their values.

| Mode | Behaviour |
|---|---|
| filter | may continue with `rv_hook_next`, which passes 0 for unused trailing arguments, or return without it; on a chained site the filters run lowest priority first, equal priorities in binding order |
| replace | exclusive; binding it beside another handler, or a filter beside it, is a conflict |

A handler must lie in the text of one of the extension's modules. Word sites take only replace hooks, whose word or pointer is written into the site. The core binds its own menu hooks without an owning extension. A failed bind of a descriptor hook stops the module from loading. A handler may unbind itself once its `rv_hook_next` has returned.

An unbound handler is skipped by chains already running; its record is reused once no dispatch is in progress. When a module unloads, the core removes the bindings whose hook or handler lies in its image.

## Site ids

A named site's id is the 32-bit FNV-1a hash of its name, such as `Preferences_LoadFile_call`. `rv_sites.h` defines the same ids as `RV_SITE_<name>`, so rows can move without breaking built extensions. A raw site's id is `RV_RAW_SITE(n)`, `0xffffff00` plus the index of the manifest's `[[site]]`.

## Raw sites

A manifest declares up to eight [raw sites](raw-sites.md). They are exclusive and share the vectors after the named rows with the raw sites of every extension. Binding one checks:

| Check |
|---|
| kind call, vtable or word; at most four register arguments, none for word |
| a word-aligned address from `0x08000000` to below `0x08b3b1b0` |
| an expected `BL` for a call site, and the expected word at the address |
| an address apart from the named sites and the payload's own patches |
| an address free of other extensions' raw sites |
| a free vector |

A failed check returns `RV_BAD_SITE`; a word other than the expected one returns `RV_CONFLICT`.

## Adding a site

1. Name the function and the patch site in `rvx-sdk/osos-2.0.5.h` and `osos-2.0.5.ld`.
2. Add the row to `site_table.inc` with the FNV-1a id and the name in its comment. The table must stay below the 224 vectors.
3. Add `RV_SITE_<name>` with the same id to `rv_sites.h`.
