/* Running the tools in a test. */
#ifndef MACRO80_TEST_TOOLS_H
#define MACRO80_TEST_TOOLS_H

#include "test_util.h"

#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

int m80_main(int argc, char **argv);

static void put(const char *name, const char *text)
{
    FILE *f = fopen(name, "wb");
    if (!f || fputs(text, f) < 0 || fclose(f) != 0)
        exit(3);
}

static size_t length;

static uint8_t *slurp(const char *name)
{
    static uint8_t buf[1 << 20];
    FILE *f = fopen(name, "rb");
    length = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
    buf[length] = 0;
    if (f)
        fclose(f);
    return buf;
}

static int exists(const char *name)
{
    return access(name, F_OK) == 0;
}

static int said(const char *text)
{
    return strstr((char *)slurp("console"), text) != NULL;
}

/* Run a tool with arguments separated by blanks. The console goes to the file
 * "console", and typed lines come from "typed". */
static int run(int (*tool)(int, char **), const char *args)
{
    char text[256], *argv[32];
    int argc = 0;
    snprintf(text, sizeof text, "tool %s", args);
    for (char *p = strtok(text, " "); p; p = strtok(NULL, " "))
        argv[argc++] = p;
    argv[argc] = NULL;
    if (!freopen("console", "wb", stdout) || !freopen("typed", "rb", stdin))
        exit(3);
    int rc = tool(argc, argv);
    fflush(stdout);
    return rc;
}

static inline void source(const char *name, const char *text)
{
    char file[32];
    snprintf(file, sizeof file, "%s.mac", name);
    put(file, text);
    if (run(m80_main, file) != 0)
        fprintf(stderr, "  %s: %s\n", file, (char *)slurp("console"));
    snprintf(file, sizeof file, "%s.REL", name);
    CHECK(exists(file));
}

/* Go to a new folder, and remove it at the end. */
static char test_dir[] = "/tmp/macro80-test-XXXXXX";

static void enter_folder(void)
{
    if (!mkdtemp(test_dir) || chdir(test_dir) != 0)
        exit(3);
}

static void leave_folder(void)
{
    char cmd[64];
    if (chdir("/") != 0)
        return;
    snprintf(cmd, sizeof cmd, "rm -r %s", test_dir);
    if (system(cmd) != 0)
        fprintf(stderr, "could not remove %s\n", test_dir);
}

/* Run with the error output in the file "usage". */
static int run_quietly(int (*tool)(int, char **), const char *args)
{
    int terminal = dup(2);
    if (terminal < 0 || !freopen("usage", "wb", stderr))
        exit(3);
    int rc = run(tool, args);
    fflush(stderr);
    dup2(terminal, 2);
    close(terminal);
    return rc;
}

#endif
