/* data.unity3d: the game's built-in dispatch address (see unity_dispatch.c) */
#ifndef UNITY_DISPATCH_H
#define UNITY_DISPATCH_H
#define RZD_OK 0
#define RZD_ALREADY 1
#define RZD_ERR -1
#define RZD_OFFICIAL "http://dsp-global-of.inutan.com:18881"
#define RZD_LINK "http://127.0.0.1:18881"
/* read `in`, write the changed bundle to `out` (a different file). RZD_ALREADY: `in` already has newurl. */
int rz_patch_dispatch(const char *in, const char *out, const char *oldurl, const char *newurl, char *err, int errsz);
#endif
