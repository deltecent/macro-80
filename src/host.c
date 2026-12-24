/* Host file helpers. */
#include "macro80/host.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

FILE *host_open(const char *dir, size_t ndir, const char *name)
{
    char path[2048];
    DIR *d;
    FILE *fp = NULL;

    if (snprintf(path, sizeof path, "%.*s%s", (int)ndir, dir, name) >=
        (int)sizeof path)
        return NULL;
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    size_t prefix = (size_t)(base - path);
    char want[256];
    if (strlen(base) >= sizeof want || !*base)
        return NULL;
    strcpy(want, base);
    char parent[2048];
    memcpy(parent, path, prefix);
    strcpy(parent + prefix, prefix ? "" : ".");
    d = opendir(parent);
    if (!d)
        return NULL;
    const struct dirent *e;
    char best[256] = "";
    while ((e = readdir(d)) != NULL) {
        if (strcasecmp(e->d_name, want) != 0 ||
            strlen(e->d_name) >= sizeof best)
            continue;
        if (strcmp(e->d_name, want) == 0 || !best[0] ||
            (strcmp(best, want) != 0 && strcmp(e->d_name, best) < 0))
            strcpy(best, e->d_name);
    }
    closedir(d);
    if (best[0] && prefix + strlen(best) < sizeof path) {
        strcpy(path + prefix, best);
        fp = fopen(path, "rb");
    }
    return fp;
}

char *host_copy(const char *s, size_t n)
{
    char *p = malloc(n + 1);
    if (!p)
        abort();
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

size_t host_base_len(const char *path)
{
    const char *slash = strrchr(path, '/'), *dot = strrchr(path, '.');
    return dot && dot > (slash ? slash : path) ? (size_t)(dot - path)
                                               : strlen(path);
}

char *host_with_ext(const char *path, const char *ext)
{
    size_t n = host_base_len(path), k = strlen(ext);
    char *p = malloc(n + k + 1);
    if (!p)
        abort();
    memcpy(p, path, n);
    memcpy(p + n, ext, k + 1);
    return p;
}

unsigned char *host_read_all(FILE *fp, size_t *len)
{
    size_t cap = 65536, n;
    unsigned char *p = malloc(cap);
    *len = 0;
    while (p && (n = fread(p + *len, 1, cap - *len, fp)) > 0) {
        *len += n;
        if (*len < cap)
            continue;
        unsigned char *q = realloc(p, cap *= 2);
        if (!q)
            free(p);
        p = q;
    }
    if (p && ferror(fp)) {
        free(p);
        p = NULL;
    }
    return p;
}
