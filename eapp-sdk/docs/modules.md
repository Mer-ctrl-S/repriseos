# Modules

A module is extra code outside the image: a `<name>.emod` file of the package. The app reads it into a heap block while it runs. Several modules can be loaded at once, each at the address its block gets. Each can be freed again.

## Building

```make
MODULES := physics level
physics_SOURCES := physics.c
level_SOURCES := level/rooms.c level/doors.c
```

`eapp.mk` compiles each module's sources with the app's flags. It links each module against the finished image and packs `physics.emod` and `level.emod` into the package. A module works only with the image it was linked against. Every change to the image relinks and repacks its modules.

## Calling a module

A header that both sides include declares the module's table, a struct of the app's own type. The module defines it with `EAPP_MODULE`. `eapp_module_load` returns it.

```c
/* physics.h */
struct physics {
    void (*step)(struct world *world, int ms);
    int (*collides)(const struct body *a, const struct body *b);
};

/* physics.c, the module */
static void step(struct world *world, int ms) { /* ... */ }
static int collides(const struct body *a, const struct body *b) { /* ... */ }
EAPP_MODULE(struct physics) = {step, collides};

/* main.c, the image */
const struct physics *physics = eapp_module_load("physics.emod");
if (physics)
    physics->step(&world, 16);
eapp_module_free(physics);
```

`eapp_module_load` returns NULL and logs the reason in these cases:

- the file is missing or holds no module,
- the module was built for another image,
- the heap has no free block that large.

`eapp_module_free` frees the block. Every pointer into the module becomes invalid: its functions, strings and data.

## What a module can use

| | |
|---|---|
| The image's functions and globals | Called and used directly, SDK functions included. The build keeps whatever a module names in the image |
| Its own data and bss | Start fresh at every load. Two loads of one file have two copies |
| The image's `static` functions and data | Out of reach |
| Another module | Only through a table the image passes on |
| Constructors, `.init_array`, C++ exceptions | Unsupported. A module with constructors fails to link |

`eapp-pack` refuses a module that defines a global the image also defines.

## Memory

A loaded module takes its text, data and bss in one heap block. Loaded modules and the app's data share the `HEAP_KIB` heap. Loading needs no heap beyond the module's block. Put code used in different phases into separate modules and load them in turn. `eapp-pack` prints each module's block size and relocation count.

The format is in [Image](image.md).
