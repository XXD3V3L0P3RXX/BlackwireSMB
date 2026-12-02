/* Round trip of a multi-connection share.conf through the real publication
 * path: encode, exclusively publish, read back, and refuse a stale generation. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#include "native_setup.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int checks;
#define CHECK(x) do { assert(x); checks++; } while (0)

static int idle(void *opaque) { (void)opaque; return 0; }

static void connection(struct bw_share_config *c, const char *server, const char *share,
                       const char *user, const char *password, const char *root) {
    memset(c, 0, sizeof *c);
    snprintf(c->server, sizeof c->server, "%s", server);
    snprintf(c->share, sizeof c->share, "%s", share);
    snprintf(c->user, sizeof c->user, "%s", user);
    snprintf(c->password, sizeof c->password, "%s", password);
    if (root) { snprintf(c->roots[0], sizeof c->roots[0], "%s", root); c->root_count = 1; }
}

int main(void) {
    char base[] = "/tmp/bw-conn-XXXXXX";
    CHECK(mkdtemp(base) != NULL);
    struct bw_setup_generation first = {0}, second = {0};
    struct bw_share_set next, read; struct bw_setup_saved saved = {0};

    CHECK(bw_native_setup_set_read(base, &read, &first) == BW_SETUP_MISSING);
    CHECK(first.present == 0 && read.count == 0);

    memset(&next, 0, sizeof next); next.count = 2;
    connection(&next.conn[0], "192.0.2.10", "Library", "alice", "secret-a", "Games/PS5");
    connection(&next.conn[1], "192.0.2.11", "Archive", "bob", "secret-b", NULL);
    CHECK(bw_native_setup_set_valid(&next));
    CHECK(bw_native_setup_set_store(base, &next, &first, "0123456789abcdef0123456789abcdef",
                                    idle, NULL, &saved) == BW_SETUP_SAVE_OK);
    CHECK(saved.published && saved.verified);

    CHECK(bw_native_setup_set_read(base, &read, &second) == BW_SETUP_VALID);
    CHECK(read.count == 2);
    CHECK(!strcmp(read.conn[0].server, "192.0.2.10") && !strcmp(read.conn[0].share, "Library"));
    CHECK(!strcmp(read.conn[0].password, "secret-a"));
    CHECK(read.conn[0].root_count == 1 && !strcmp(read.conn[0].roots[0], "Games/PS5"));
    CHECK(!strcmp(read.conn[1].server, "192.0.2.11") && !strcmp(read.conn[1].share, "Archive"));
    CHECK(!strcmp(read.conn[1].user, "bob") && read.conn[1].root_count == 0);
    bw_share_set_clear(&read);

    /* The single-connection view of the same file is connection one. */
    struct bw_share_config single; struct bw_setup_generation view = {0};
    CHECK(bw_native_setup_read(base, &single, &view) == BW_SETUP_VALID);
    CHECK(!strcmp(single.share, "Library"));
    bw_share_clear(&single);

    /* A stale generation must never replace a newer file. */
    CHECK(bw_native_setup_set_store(base, &next, &first, "fedcba9876543210fedcba9876543210",
                                    idle, NULL, &saved) == BW_SETUP_SAVE_STALE);

    /* Removing a connection is a shorter list, not a second format. */
    next.count = 1;
    CHECK(bw_native_setup_set_store(base, &next, &second, "11111111111111111111111111111111",
                                    idle, NULL, &saved) == BW_SETUP_SAVE_OK);
    struct bw_setup_generation third = {0};
    CHECK(bw_native_setup_set_read(base, &read, &third) == BW_SETUP_VALID);
    CHECK(read.count == 1 && !strcmp(read.conn[0].share, "Library"));
    bw_share_set_clear(&read);

    bw_share_set_clear(&next);
    char path[512]; snprintf(path, sizeof path, "rm -rf %s", base); CHECK(system(path) == 0);
    printf("{\"passed\":true,\"cases\":%d,\"multiConnectionStore\":true,"
           "\"credentialsPrinted\":false}\n", checks);
    return 0;
}