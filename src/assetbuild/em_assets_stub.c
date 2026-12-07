/* em_assets_stub.c — THE STUB of the native asset builder em_assets_build.
 *
 * Stand-in until the native builder (src/assetbuild/em_assets.h, the
 * native-asset lane) lands: same signature, so the first-launch setup
 * (src/platform/mac/em_setup_mac.m) is tested end to end now and links the
 * real builder later by changing ASSETBUILD_SRC in the Makefile. It is a
 * developer tool, not something a release ships: it needs this source
 * checkout and Python 3.10+.
 *
 *   em_assets_build(disc, out_dir, progress, ud)
 *     runs `python3 tools/setup_assets.py --disc <disc>` in the checkout the
 *     executable was built in (found by walking up from the executable to the
 *     folder holding tools/setup_assets.py; EM_ASSETS_STUB_CHECKOUT=<dir>
 *     overrides), reports its "[i/N] step" lines through `progress`, and on
 *     success copies the checkout's assets/ to `out_dir` (an APFS clone on
 *     macOS: no extra disk space). `out_dir` is the folder that becomes the
 *     data root's assets/; it must not exist yet, or be empty.
 *
 * Environment (developer aids):
 *   EM_ASSETS_STUB_CHECKOUT=<dir>  the checkout to run in
 *   EM_ASSETS_STUB_PYTHON=<exe>    the interpreter (default: the first
 *                                  python3 of /opt/homebrew/bin,
 *                                  /usr/local/bin, then PATH)
 *   EM_ASSETS_STUB_DRY=1           do not export: list the recipe's steps
 *                                  (--list), report them as progress, then
 *                                  copy the checkout's EXISTING assets/. For
 *                                  testing the setup flow without writing
 *                                  into a checkout.
 *   EM_DISC_ELF=<file>             passed as --elf (a rebuilt image whose
 *                                  boot ELF is not the original's)
 * Returns 0 on success, nonzero on failure (details on stderr).
 */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <sys/clonefile.h>
#endif

extern char **environ;

int em_assets_build(const char *disc_path, const char *out_dir,
                    void (*progress)(int done, int total, const char *step, void *ud), void *ud);

static volatile pid_t s_child;

static void kill_child(void)
{
    if (s_child > 0) kill(s_child, SIGTERM);
}

static int is_file(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static int find_checkout(char *out, size_t cap)
{
    const char *env = getenv("EM_ASSETS_STUB_CHECKOUT");
    char probe[PATH_MAX];
    if (env && env[0]) {
        snprintf(probe, sizeof probe, "%s/tools/setup_assets.py", env);
        if (!is_file(probe)) return -1;
        snprintf(out, cap, "%s", env);
        return 0;
    }
    char exe[PATH_MAX], dir[PATH_MAX];
#ifdef __APPLE__
    uint32_t n = sizeof exe;
    if (_NSGetExecutablePath(exe, &n) != 0) return -1;
#else
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) return -1;
    exe[n] = '\0';
#endif
    if (!realpath(exe, dir)) return -1;
    for (char *slash = strrchr(dir, '/'); slash && slash != dir; slash = strrchr(dir, '/')) {
        *slash = '\0';
        snprintf(probe, sizeof probe, "%s/tools/setup_assets.py", dir);
        if (is_file(probe)) {
            snprintf(out, cap, "%s", dir);
            return 0;
        }
    }
    return -1;
}

static const char *find_python(void)
{
    const char *env = getenv("EM_ASSETS_STUB_PYTHON");
    if (env && env[0]) return env;
    static const char *const k[] = {"/opt/homebrew/bin/python3", "/usr/local/bin/python3"};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (access(k[i], X_OK) == 0) return k[i];
    return "python3";
}

/* Run argv, reading its stdout+stderr line by line. Returns the exit status
 * (or -1). Each line is echoed to stderr and passed to `line`. */
static int run_lines(char *const argv[], void (*line)(const char *, void *), void *ctx)
{
    int fds[2];
    if (pipe(fds) != 0) return -1;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&fa, fds[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&fa, fds[0]);
    pid_t pid;
    int rc = posix_spawnp(&pid, argv[0], &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    close(fds[1]);
    if (rc != 0) {
        close(fds[0]);
        fprintf(stderr, "assets stub: cannot run %s: %s\n", argv[0], strerror(rc));
        return -1;
    }
    s_child = pid;
    static int registered;
    if (!registered) registered = atexit(kill_child) == 0;
    FILE *in = fdopen(fds[0], "r");
    char buf[4096];
    while (in && fgets(buf, sizeof buf, in)) {
        buf[strcspn(buf, "\r\n")] = '\0';
        fprintf(stderr, "  | %s\n", buf);
        if (line) line(buf, ctx);
    }
    if (in) fclose(in);
    else close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    s_child = 0;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

typedef struct {
    void (*progress)(int, int, const char *, void *);
    void *ud;
    int dry;
    int total;            /* the recipe's step count, as reported */
    int listed;           /* dry: steps seen in --list */
    char names[400][64];  /* dry: their names */
} Ctx;

static void on_line(const char *s, void *p)
{
    Ctx *c = p;
    int i, n;
    char name[128];
    if (!c->dry && sscanf(s, "[%d/%d] %127s", &i, &n, name) == 3) {
        c->total = n;
        if (c->progress) c->progress(i - 1, n, name, c->ud);
    } else if (c->dry && sscanf(s, "%d %63s", &i, name) == 2 && i == c->listed + 1 &&
               c->listed < (int)(sizeof c->names / sizeof c->names[0])) {
        snprintf(c->names[c->listed++], sizeof c->names[0], "%s", name);
    }
}

static int copy_tree(const char *from, const char *to)
{
    struct stat st;
    if (stat(to, &st) == 0 && rmdir(to) != 0) {
        fprintf(stderr, "assets stub: %s exists and is not empty\n", to);
        return -1;
    }
#ifdef __APPLE__
    if (clonefile(from, to, 0) == 0) return 0;
    fprintf(stderr, "assets stub: clonefile failed (%s); copying\n", strerror(errno));
#endif
    char *const argv[] = {"/bin/cp", "-Rp", (char *)from, (char *)to, NULL};
    return run_lines(argv, NULL, NULL) == 0 ? 0 : -1;
}

int em_assets_build(const char *disc_path, const char *out_dir,
                    void (*progress)(int done, int total, const char *step, void *ud), void *ud)
{
    char checkout[PATH_MAX], script[PATH_MAX], assets[PATH_MAX];
    if (!disc_path || !out_dir) return -1;
    if (find_checkout(checkout, sizeof checkout) != 0) {
        fprintf(stderr, "assets stub: no checkout with tools/setup_assets.py above the executable "
                        "(set EM_ASSETS_STUB_CHECKOUT); the stub cannot build without one\n");
        return -1;
    }
    snprintf(script, sizeof script, "%s/tools/setup_assets.py", checkout);
    snprintf(assets, sizeof assets, "%s/assets", checkout);
    static Ctx c;
    memset(&c, 0, sizeof c);
    c.progress = progress;
    c.ud = ud;
    const char *dry = getenv("EM_ASSETS_STUB_DRY");
    c.dry = dry && dry[0] == '1';
    const char *elf = getenv("EM_DISC_ELF");
    char *argv[10];
    int a = 0;
    argv[a++] = (char *)find_python();
    argv[a++] = "-u";
    argv[a++] = script;
    if (c.dry) {
        argv[a++] = "--list";
    } else {
        argv[a++] = "--disc";
        argv[a++] = (char *)disc_path;
        if (elf && elf[0]) {
            argv[a++] = "--elf";
            argv[a++] = (char *)elf;
        }
    }
    argv[a] = NULL;
    fprintf(stderr, "assets stub: %s %s in %s%s\n", argv[0], c.dry ? "--list (dry run)" : "--disc ...",
            checkout, c.dry ? "" : " (writes that checkout's assets/)");
    const int rc = run_lines(argv, on_line, &c);
    if (rc != 0) {
        fprintf(stderr, "assets stub: setup_assets.py failed (exit %d)\n", rc);
        return rc ? rc : -1;
    }
    if (c.dry) {
        if (!c.listed) {
            fprintf(stderr, "assets stub: --list printed no steps\n");
            return -1;
        }
        for (int i = 0; i < c.listed; ++i) {
            if (progress) progress(i, c.listed, c.names[i], ud);
            const struct timespec t = {0, 4 * 1000 * 1000};
            nanosleep(&t, NULL);
        }
        c.total = c.listed;
    }
    if (progress) progress(c.total, c.total, "copying the assets", ud);
    if (copy_tree(assets, out_dir) != 0) {
        fprintf(stderr, "assets stub: cannot copy %s to %s\n", assets, out_dir);
        return -1;
    }
    return 0;
}
