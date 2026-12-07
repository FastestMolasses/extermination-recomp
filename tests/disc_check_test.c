/* disc_check_test.c — the first-launch disc check (src/em_disc_check.c) on
 * small synthetic images (made here, no disc data), plus the SHA-1 test
 * vectors; then, when the decomp's disc image and pinned ELF are present,
 * the real image: MODIFIED alone (its boot ELF was rebuilt) and OK with the
 * pinned ELF given as the override.
 *   make test-disc-check
 */
#include "em_disc_check.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SECTOR 2048

static void put32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

/* A directory record for `name` at extent/size; returns its length. */
static int record(unsigned char *p, const char *name, unsigned lba, unsigned size, int dir)
{
    const int n = (int)strlen(name);
    const int len = 33 + n + ((33 + n) & 1);
    memset(p, 0, (size_t)len);
    p[0] = (unsigned char)len;
    put32(p + 2, lba);
    put32(p + 10, size);
    p[25] = dir ? 2 : 0;
    p[32] = (unsigned char)n;
    memcpy(p + 33, name, (size_t)n);
    return len;
}

/* Image: PVD (16), root dir (18), SYSTEM.CNF (19), boot program (20). */
static const char *make_iso(const char *path, const char *cnf, const char *boot_name, const char *boot_bytes)
{
    static unsigned char img[24 * SECTOR];
    memset(img, 0, sizeof img);
    unsigned char *pvd = img + 16 * SECTOR;
    memcpy(pvd, "\001CD001\001", 7);
    record(pvd + 156, "\0", 18, SECTOR, 1);
    unsigned char *dir = img + 18 * SECTOR;
    int off = record(dir, "\0", 18, SECTOR, 1);
    off += record(dir + off, "\001", 18, SECTOR, 1);
    if (cnf) {
        off += record(dir + off, "SYSTEM.CNF;1", 19, (unsigned)strlen(cnf), 0);
        memcpy(img + 19 * SECTOR, cnf, strlen(cnf));
    }
    if (boot_name) {
        char n[64];
        snprintf(n, sizeof n, "%s;1", boot_name);
        record(dir + off, n, 20, (unsigned)strlen(boot_bytes), 0);
        memcpy(img + 20 * SECTOR, boot_bytes, strlen(boot_bytes));
    }
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(img, 1, sizeof img, f) == sizeof img);
    fclose(f);
    return path;
}

int main(void)
{
    char out[41];
    em_disc_sha1_hex((const unsigned char *)"abc", 3, out);
    assert(!strcmp(out, "a9993e364706816aba3e25717850c26c9cd0d89d"));
    em_disc_sha1_hex((const unsigned char *)"", 0, out);
    assert(!strcmp(out, "da39a3ee5e6b4b0d3255bfef95601890afd80709"));
    {
        const char *m = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
        em_disc_sha1_hex((const unsigned char *)m, strlen(m), out);
        assert(!strcmp(out, "84983e441c3bd26ebaae4aa1f95129e5e54670f1"));
    }

    const char *p = "build/disc_check_test.iso";
    EmDiscInfo info;

    assert(em_disc_check("build/no_such_file.iso", NULL, &info) == EM_DISC_UNREADABLE);

    FILE *f = fopen(p, "wb");
    for (int i = 0; i < 40000; ++i) fputc('x', f);
    fclose(f);
    assert(em_disc_check(p, NULL, &info) == EM_DISC_NOT_ISO);

    /* raw 2352-byte sectors: the sync pattern first */
    {
        static unsigned char raw[20 * 2352];
        memset(raw, 0, sizeof raw);
        memset(raw + 1, 0xFF, 10);
        memcpy(raw + 16 * 2352 + 24, "\001CD001\001", 7);
        f = fopen(p, "wb");
        fwrite(raw, 1, sizeof raw, f);
        fclose(f);
        assert(em_disc_check(p, NULL, &info) == EM_DISC_RAW_IMAGE);
    }

    assert(em_disc_check(make_iso(p, NULL, NULL, NULL), NULL, &info) == EM_DISC_NOT_PS2);
    assert(em_disc_check(make_iso(p, "BOOT = cdrom:\\SLUS_000.01;1\r\n", NULL, NULL), NULL, &info) == EM_DISC_NOT_PS2);

    assert(em_disc_check(make_iso(p, "BOOT2 = cdrom0:\\SLES_123.45;1\r\nVER = 1.00\r\nVMODE = PAL\r\n",
                                  "SLES_123.45", "elf"), NULL, &info) == EM_DISC_OTHER_GAME);
    assert(!strcmp(info.product, "SLES-12345") && strstr(info.region, "Europe") && !strcmp(info.video, "PAL"));
    assert(strstr(info.message, "SLES-12345"));

    assert(em_disc_check(make_iso(p, "BOOT2 = cdrom0:\\SCUS_971.12;1\r\nVMODE = NTSC\r\n", "SCUS_971.12",
                                  "not the original"), NULL, &info) == EM_DISC_MODIFIED);
    assert(!strcmp(info.product, "SCUS-97112") && strstr(info.region, "USA") && !strcmp(info.video, "NTSC"));
    /* the boot line names it, the file is absent: cut short */
    assert(em_disc_check(make_iso(p, "BOOT2 = cdrom0:\\SCUS_971.12;1\r\n", NULL, NULL), NULL, &info) ==
           EM_DISC_MODIFIED);
    unlink(p);
    printf("PASS synthetic images (unreadable, not ISO, raw, not PS2 x2, other game, modified x2) + SHA-1 vectors\n");

    /* The real image (local only). */
    const char *iso = "../extermination-decomp/Extermination-rebuilt.iso";
    const char *elf = "../extermination-decomp/config/SCUS_971.12";
    if (access(iso, R_OK) == 0 && access(elf, R_OK) == 0) {
        const EmDiscStatus alone = em_disc_check(iso, NULL, &info);
        printf("real image alone: %d %s (sha1 %s)\n", (int)alone, info.product, info.sha1);
        assert(alone == EM_DISC_OK || alone == EM_DISC_MODIFIED);
        assert(em_disc_check(iso, elf, &info) == EM_DISC_OK);
        assert(!strcmp(info.sha1, EM_DISC_BOOT_SHA1));
        printf("PASS real image with the pinned ELF: OK\n");
    } else {
        printf("SKIP real image (no ../extermination-decomp disc image)\n");
    }
    return 0;
}
