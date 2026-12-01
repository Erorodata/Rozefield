/* Linux test: cc -O2 test_dispatch.c unity_dispatch.c -o test_dispatch && ./test_dispatch data.unity3d.orig out.unity3d */
#include <stdio.h>
#include "unity_dispatch.h"
int main(int argc, char **argv) {
    char err[256];
    if (argc < 3) { fprintf(stderr, "usage: %s in out [old new]\n", argv[0]); return 2; }
    int r = rz_patch_dispatch(argv[1], argv[2], argc > 4 ? argv[3] : RZD_OFFICIAL, argc > 4 ? argv[4] : RZD_LINK, err, sizeof err);
    printf("result %d %s\n", r, err);
    return r == RZD_OK ? 0 : 1;
}
