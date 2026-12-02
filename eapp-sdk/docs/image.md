# Image

The image holds code, data and bss in at most 1 MiB. The app reaches the host only through functions the SDK declares. An undefined symbol at link time means the app calls a function outside the SDK.

## Picture files

A picture (`.eimg`) is a 20-byte header, then the rows without padding.

| Word | |
|---|---|
| `EIMG` | |
| width, height | Pixels |
| format | 0 RGB565, 1 RGBA4444, 2 RGBA5551, 3 RGBA8888, 4 A8 |
| colour key | -1 for none |

Words are little-endian.

## Pack files

A pack (`.epak`) is `EPAK`, the entry count and an offset per entry. The pictures follow with their headers, each 4-byte aligned.

## Module files

A module (`.emod`) is a 36-byte header, then the module's text and data, then the relocations. The text and data are linked at 0 with the `EAPP_MODULE` table first.

| Word | |
|---|---|
| `EMOD` | |
| version | 1 |
| build id | 16 bytes: the image's GNU build id |
| text and data | Bytes, a multiple of 4 |
| bss | Bytes, cleared at load |
| relocations | The count of offsets that follow |

Each relocation is the offset of a word that holds an address inside the module. The offsets are in ascending order. The loader adds the block's address to each such word. Words that hold the image's addresses stay as linked. The loader refuses a module whose build id differs from the image's.
