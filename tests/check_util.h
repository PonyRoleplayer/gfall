#ifndef CHECK_UTIL_H
#define CHECK_UTIL_H

void check_expect(int ok, const char *msg);
int check_near(float a, float b, float tol);
int check_failed(void);
/*
 * The suites' own root: the game's data given by root, linked (never copied) into CHECK_SUITE_DIR of the checkout the suites run in, so
 * "beside the program" is that folder, not the install's. Every worktree's daggerfall is the one install, and two sessions running the
 * suites at once wrote one another's saves and notes beside it (the notes check read back what another run had just deleted). The path to
 * pass on as the root; root itself when the link cannot be made.
 */
#define CHECK_SUITE_DIR "build/gfall-suite-data"
const char *check_own_root(const char *root);

#endif
