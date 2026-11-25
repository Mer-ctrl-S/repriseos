"""Host tests for HFS+ upload metadata validation."""

import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


class HfsUploadTest(unittest.TestCase):
    def test_metadata_validation(self):
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            (work / "config.h").write_text(
                "#define IF_MD(...)\n#define CACHEALIGN_ATTR\n"
            )
            (work / "system.h").write_text(
                "#include <stdint.h>\n#include <strings.h>\n"
                "#define MIN(a,b) ((a)<(b)?(a):(b))\n"
                "#define MAX(a,b) ((a)>(b)?(a):(b))\n"
            )
            (work / "ata.h").write_text(
                "#include <stdint.h>\n"
                "int ata_read_sectors(uint64_t,int,void *);\n"
                "int ata_write_sectors(uint64_t,int,const void *);\n"
                "int ata_flush(void);\n"
            )
            (work / "test.c").write_text(HARNESS)
            binary = work / "test"
            subprocess.run(
                [
                    "cc",
                    "-O2",
                    "-I",
                    str(work),
                    "-I",
                    str(ROOT / "usb-helper"),
                    "-I",
                    str(ROOT / "loader/hfsplus"),
                    str(work / "test.c"),
                    str(ROOT / "loader/hfsplus/reader.c"),
                    "-o",
                    str(binary),
                ],
                check=True,
            )
            subprocess.run([str(binary)], check=True)


HARNESS = r"""
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "hfs-upload.c"

static uint8_t media[65536];
static unsigned reads;
int ata_read_sectors(uint64_t sector, int count, void *out)
{
    assert(sector * 512 + count * 512 <= sizeof(media));
    memcpy(out, media + sector * 512, count * 512);
    ++reads;
    return 0;
}
int ata_write_sectors(uint64_t sector, int count, const void *in)
{
    (void)sector; (void)count; (void)in;
    abort();
}
int ata_flush(void) { abort(); }

static void checksum(uint8_t *journal)
{
    uint32_t sum = 0;
    w32(journal + 36, 0);
    for (unsigned i = 0; i < 44; ++i)
        sum = (sum << 8) ^ (sum + journal[i]);
    w32(journal + 36, ~sum);
}

static void test_journal(void)
{
    vol.block_size = 512;
    vol.blocks = sizeof(media) / 512;
    vol.bytes = sizeof(media);
    w32(header + 4, 1u << 13);
    w32(header + 12, 2);
    uint8_t *info = media + 1024;
    w32(info, 5 | 0x80000000u);
    w64(info + 36, 4096);
    w64(info + 44, 8192);
    assert(check_journal() == 0);
    assert(reads == 1);
    w64(info + 36, sizeof(media) - 512);
    assert(check_journal() == JOURNAL_BOUNDS);
    w64(info + 36, 4096);
    w32(info, 7);
    assert(check_journal() == JOURNAL_LOCATION);
    w32(info, 9);
    assert(check_journal() == JOURNAL_HEADER);
    w32(info, 1);
    assert(check_journal() == JOURNAL_HEADER);
    uint8_t *journal = media + 4096;
    memcpy(journal, "JNLx\x12\x34\x56\x78", 8);
    w64(journal + 8, 512);
    w64(journal + 16, 512);
    w64(journal + 24, 8192);
    w32(journal + 40, 512);
    checksum(journal);
    assert(check_journal() == 0);
    w32(info, 9);
    assert(check_journal() == 0);
    w64(journal + 16, 1024);
    checksum(journal);
    assert(check_journal() == JOURNAL_PENDING);
    w64(journal + 16, 512);
    checksum(journal);
    journal[36] ^= 1;
    assert(check_journal() == JOURNAL_HEADER);
}

static void test_catalog_compare_type(void)
{
    vol = (struct hfs_volume){.disk = &disk, .block_size = 4096,
                              .blocks = sizeof(media) / 4096, .bytes = sizeof(media)};
    uint8_t *fork = header + CATALOG;
    w64(fork, 8192);
    w32(fork + 12, 2);
    w32(fork + 16, 4);
    w32(fork + 20, 2);
    uint8_t *node = media + 4 * vol.block_size;
    node[8] = 1;
    w16(node + 10, 3);
    w32(node + 20, 1);
    w32(node + 24, 1);
    w32(node + 28, 1);
    w16(node + 32, 4096);
    w32(node + 36, 2);
    w32(node + 52, 6);
    for (unsigned value = 0; value <= 255; ++value) {
        node[51] = value;
        assert(catalog_header() == 0);
    }
}

static void test_catalog_ids(void)
{
    uint8_t *leaf = media + 5 * vol.block_size;
    leaf[8] = 255;
    leaf[9] = 1;
    w16(leaf + 10, 1);
    w16(leaf + node_size - 2, 14);
    w16(leaf + node_size - 4, 14 + 10 + 248);
    uint8_t *rec = leaf + 14;
    w16(rec, 8);
    w32(rec + 2, ROOT_FOLDER);
    put_name(rec + 6, "A");
    w16(rec + 10, 2);
    w32(rec + 18, 16);

    w32(header + 4, CNIDS_REUSED);
    w32(header + 64, 16);
    assert(plan_path("/A", true) == 1);
    assert(path_items[0].id == 16 && next_cnid == 16);
    assert(plan_path("/B/C", true) == 0);
    assert(path_items[0].id == 17 && path_items[1].id == 18 && next_cnid == 19);
    assert(plan_path("/B", false) == 0 && next_cnid == 16);

    w32(header + 4, 0);
    w32(header + 64, UINT32_MAX);
    assert(plan_path("/B/C", true) == 0);
    assert(path_items[0].id == UINT32_MAX && path_items[1].id == 17);
    assert(cnids_reused && next_cnid == 18);

    w32(header + 4, CNIDS_REUSED);
    w32(rec + 18, UINT32_MAX);
    assert(plan_path("/B", true) == 0);
    assert(path_items[0].id == 16 && next_cnid == 17);
}

static void test_extent_diagnostics(void)
{
    uint8_t fork[80] = {0};
    w32(fork + 12, 9);
    for (unsigned i = 0; i < 8; i++) {
        w32(fork + 16 + i * 8, i + 1);
        w32(fork + 20 + i * 8, 1);
    }
    assert(validate_fork(fork, CATALOG_EXTENTS, CATALOG_OVERFLOW) == CATALOG_OVERFLOW);
    w32(fork + 20, 0);
    assert(validate_fork(fork, CATALOG_EXTENTS, CATALOG_OVERFLOW) == CATALOG_EXTENTS);
}

int main(void)
{
    disk.bytes = sizeof(media);
    test_journal();
    test_catalog_compare_type();
    test_catalog_ids();
    test_extent_diagnostics();
    return 0;
}
"""
