/* em_data_install.c — the data install (em_data_install.h). */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#include "em_data_install.h"

#include "em_data_root.h"
#include "em_disc_check.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

/* The native asset builder's entry (src/assetbuild/em_assets.h, the
 * native-asset lane). Until it lands the Makefile links
 * src/assetbuild/em_assets_stub.c, which has the same signature. */
#if defined(__has_include)
#if __has_include("assetbuild/em_assets.h")
#include "assetbuild/em_assets.h"
#define EM_HAVE_ASSETS_H 1
#endif
#endif
#ifndef EM_HAVE_ASSETS_H
int em_assets_build(const char *disc_path, const char *out_dir,
                    void (*progress)(int done, int total, const char *step, void *ud), void *ud);
#endif

const char *em_data_install_builder(void)
{
#ifdef EM_ASSETS_STUB
    return "stub (tools/setup_assets.py)";
#else
    return "native";
#endif
}

static int fail(char *err, size_t cap, const char *msg)
{
    if (err && cap) snprintf(err, cap, "%s", msg);
    fprintf(stderr, "setup: %s\n", msg);
    return -1;
}

int em_data_install(const char *disc, EmInstallProgress progress, void *ud, char *err, size_t errcap)
{
    char msg[1024];
    const char *root = em_data_root_path();
    if (!root || !root[0]) return fail(err, errcap, "The data folder is not set up.");
    fprintf(stderr, "setup: disc %s, data folder %s, builder %s\n", disc ? disc : "(none)", root,
            em_data_install_builder());

    EmDiscInfo info;
    const char *elf = getenv("EM_DISC_ELF");
    if (em_disc_check(disc, elf, &info) != EM_DISC_OK) return fail(err, errcap, info.message);
    fprintf(stderr, "setup: %s%s\n", info.message, elf && elf[0] ? " (boot ELF from EM_DISC_ELF)" : "");

    struct statvfs vfs;
    if (statvfs(root, &vfs) == 0) {
        const unsigned long long avail = (unsigned long long)vfs.f_bavail * vfs.f_frsize;
        if (avail < EM_DATA_INSTALL_SPACE) {
            snprintf(msg, sizeof msg,
                     "Not enough free disk space: the game data needs about 1.2 GB and the disk holding "
                     "%s has %.1f GB free. Free %.1f GB or more and try again.",
                     root, (double)avail / 1e9, (double)EM_DATA_INSTALL_SPACE / 1e9);
            return fail(err, errcap, msg);
        }
    }

    char building[PATH_MAX], assets[PATH_MAX], old[PATH_MAX];
    snprintf(building, sizeof building, "%s/assets.building", root);
    snprintf(assets, sizeof assets, "%s/assets", root);
    snprintf(old, sizeof old, "%s/assets.old", root);
    if (em_data_root_remove_tree(building) != 0) {
        snprintf(msg, sizeof msg, "Cannot clear %s from an earlier attempt: %s.", building, strerror(errno));
        return fail(err, errcap, msg);
    }

    const int rc = em_assets_build(disc, building, progress, ud);
    if (rc != 0) {
        const char *log = em_data_root_log_path();
#if defined(EM_HAVE_ASSETS_H) && !defined(EM_ASSETS_STUB)
        /* the native builder says why in one sentence (which step, what went wrong) */
        const char *why = em_assets_error();
        fprintf(stderr, "setup: builder: %s\n", why && why[0] ? why : "(no message)");
#endif
        snprintf(msg, sizeof msg, "Making the game data failed (builder code %d). %s%s", rc,
                 log ? "The details are in the log: " : "The details are in the terminal output.",
                 log ? log : "");
        (void)em_data_root_remove_tree(building);
        return fail(err, errcap, msg);
    }

    EmAssetsCheck c;
    if (em_data_root_check(building, 0, &c) != EM_ASSETS_OK) {
        char what[512];
        snprintf(msg, sizeof msg, "The builder finished, but %s",
                 em_data_root_status_text(&c, what, sizeof what));
        (void)em_data_root_remove_tree(building);
        return fail(err, errcap, msg);
    }
    if (em_data_root_write_stamp(building, disc, em_data_install_builder()) != 0) {
        snprintf(msg, sizeof msg, "Cannot write %s/%s: %s.", building, EM_ASSETS_STAMP_NAME, strerror(errno));
        return fail(err, errcap, msg);
    }

    struct stat st;
    if (em_data_root_remove_tree(old) != 0 ||
        (lstat(assets, &st) == 0 && rename(assets, old) != 0) || rename(building, assets) != 0) {
        snprintf(msg, sizeof msg, "Cannot put the new game data in place in %s: %s.", root, strerror(errno));
        return fail(err, errcap, msg);
    }
    if (progress) progress(1, 1, "removing the old game data", ud);
    if (em_data_root_remove_tree(old) != 0)
        fprintf(stderr, "setup: could not remove %s (%s); it can be deleted by hand\n", old, strerror(errno));
    fprintf(stderr, "setup: the game data is installed in %s\n", assets);
    return 0;
}
