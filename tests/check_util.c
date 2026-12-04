#include "check_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

static int g_fail;

void check_expect(int ok, const char *msg)
{
    if (!ok) {
        fprintf(stderr, "fail: %s\n", msg);
        g_fail = 1;
    }
}

int check_near(float a, float b, float tol)
{
    float d;

    d = a - b;
    if (d < 0.0f) {
        d = -d;
    }
    return d <= tol;
}

int check_failed(void)
{
    return g_fail;
}

const char *check_own_root(const char *root)
{
    static char resolved[4096];
    static const char own[] = CHECK_SUITE_DIR "/ARENA2";

    if (!realpath(root, resolved)) {
        return root;
    }
    (void)mkdir("build", 0755);
    (void)mkdir(CHECK_SUITE_DIR, 0755);
    (void)unlink(own);
    return symlink(resolved, own) == 0 ? own : root;
}
