/* Host file helpers shared by the tools. */
#ifndef MACRO80_HOST_H
#define MACRO80_HOST_H

#include <stddef.h>
#include <stdio.h>

/* Open dir/name for reading, or the first entry that differs only in case. */
FILE *host_open(const char *dir, size_t ndir, const char *name);

/* These return allocated strings and stop the program if memory runs out. */
char *host_copy(const char *s, size_t n);
char *host_with_ext(const char *path, const char *ext);

/* Everything in an open file, or NULL. Allocated. */
unsigned char *host_read_all(FILE *fp, size_t *len);

/* Length of a path without its extension. */
size_t host_base_len(const char *path);

#endif
