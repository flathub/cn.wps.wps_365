/*
 * Draws the input method preedit in the document edit area, preloaded by
 * wps_runner when KSO_ENABLE_PREEDIT_SHIM=1.
 *
 * WPS commits Chinese input but never draws the text being composed, so with
 * ibus or fcitx the pinyin stays invisible. KxView::inputMethodEvent() in
 * libkshell.so asks krt::kcmc::support("CommonPreEdit") whether to draw it,
 * and that flag is compiled into libkbaseconfigcenter.so as 0 in this build
 * with no config or UI setting to change it, so the editor always takes the
 * commit-only path.
 *
 * Only that one key is answered differently, everything else is forwarded to
 * the real implementation. That one is taken through libkrt's handle rather
 * than with RTLD_NEXT, because the helper processes WPS starts load libkrt in
 * a local scope that RTLD_NEXT does not search.
 *
 * libkrt is already loaded wherever support() is called at all, so the handle
 * is only looked up, never loaded. A miss means something called us from a
 * process we do not understand, and pulling a whole engine in there would be a
 * guess, so fail instead.
 *
 * Upstream: https://bbs.wps.cn/topic/85582
 */

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SUPPORT_SYMBOL "_ZN3krt4kcmc7supportEPKc"
#define PREEDIT_KEY "CommonPreEdit"
#define LIBKRT_PATH "/app/extra/opt/kingsoft/wps-office/office6/libkrt.so"

typedef bool (*support_fn)(const char *);

static support_fn real_support(void)
{
    static support_fn real_fn;
    static bool tried;
    void *handle;

    if (tried)
        return real_fn;

    tried = true;

    handle = dlopen(LIBKRT_PATH, RTLD_LAZY | RTLD_NOLOAD);
    if (handle != NULL)
        real_fn = (support_fn)dlsym(handle, SUPPORT_SYMBOL);

    if (real_fn == NULL) {
        const char *err = dlerror();

        fprintf(stderr, "wps_preedit_shim: cannot resolve %s: %s\n",
                SUPPORT_SYMBOL, err != NULL ? err : "unknown error");
        abort();
    }

    return real_fn;
}

bool _ZN3krt4kcmc7supportEPKc(const char *key)
{
    support_fn real = real_support();

    if (key != NULL && strcmp(key, PREEDIT_KEY) == 0)
        return true;

    return real(key);
}
