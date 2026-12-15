/*
 * The engine's host test (docs/architecture.md, Tests): the engine's own
 * checks, then its streamed world over a made-up game. No game's data,
 * no Glide, no window.
 */

#include "check_util.h"

#include <stdio.h>

void check_engine(void);
void check_openworld(void);

int main(void)
{
    check_engine();
    check_openworld();
    if (check_failed()) {
        fprintf(stderr, "hostcheck failed\n");
        return 1;
    }
    printf("hostcheck ok\n");
    return 0;
}
