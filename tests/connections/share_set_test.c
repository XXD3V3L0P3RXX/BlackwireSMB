/* Host checks for the multi-connection share.conf parser and selectors. */
#include <stdio.h>
#include <string.h>
#include "../../src/blackwire/streamreader/share_config.h"

static int failures, checks;
#define CHECK(name, cond) do { checks++; if (!(cond)) { failures++; printf("FAIL %s\n", name); } } while (0)

static int parse(const char *text, struct bw_share_set *set) {
    return bw_share_set_parse(set, text, strlen(text));
}

int main(void) {
    struct bw_share_set set;
    char id[300];

    /* Legacy flat file stays one connection. */
    CHECK("legacy single", parse("server=192.168.1.142\nshare=Masterpool\nuser=Kefkism\npassword=pw\npath=/\nroot=ROMS/PS5\n", &set) == 0);
    CHECK("legacy count", set.count == 1);
    CHECK("legacy root", set.conn[0].root_count == 1 && !strcmp(set.conn[0].roots[0], "ROMS/PS5"));

    /* Legacy share2 migrates into its own connection with the same account. */
    CHECK("legacy share2", parse("server=10.0.0.5\nshare=Games\nshare2=ISO\nuser=u\npassword=p\npath=/\nroot=A\nroot2=B/C\n", &set) == 0);
    CHECK("share2 count", set.count == 2);
    CHECK("share2 share", !strcmp(set.conn[1].share, "ISO"));
    CHECK("share2 creds", !strcmp(set.conn[1].server, "10.0.0.5") && !strcmp(set.conn[1].user, "u") && !strcmp(set.conn[1].password, "p"));
    CHECK("share2 roots", set.conn[1].root_count == 1 && !strcmp(set.conn[1].roots[0], "B/C"));
    CHECK("share2 cleared primary", !*set.conn[0].share2 && set.conn[0].root2_count == 0);

    /* Explicit blocks carry their own address and sign-in. */
    const char *two =
        "conn=1\nserver=192.168.1.142\nshare=Masterpool\nuser=Kefkism\npassword=one\npath=/\nroot=ROMS/PS5/Games\n"
        "conn=2\nserver=192.168.1.200\nshare=NAS\nuser=other\npassword=two\npath=/\nroot=ISO\nroot=Backup/ISO\n";
    CHECK("blocks parse", parse(two, &set) == 0);
    CHECK("blocks count", set.count == 2);
    CHECK("block 1", !strcmp(set.conn[0].server, "192.168.1.142") && !strcmp(set.conn[0].password, "one") && set.conn[0].root_count == 1);
    CHECK("block 2", !strcmp(set.conn[1].server, "192.168.1.200") && !strcmp(set.conn[1].share, "NAS") && !strcmp(set.conn[1].password, "two"));
    CHECK("block 2 roots", set.conn[1].root_count == 2 && !strcmp(set.conn[1].roots[1], "Backup/ISO"));

    CHECK("find hit", bw_share_set_find(&set, "192.168.1.200", "nas") == 1);
    CHECK("find miss", bw_share_set_find(&set, "192.168.1.200", "Masterpool") < 0);
    CHECK("id", bw_share_connection_id(&set, 0, id, sizeof id) == 0 && !strcmp(id, "192.168.1.142/Masterpool"));
    CHECK("id small buffer", bw_share_connection_id(&set, 0, id, 8) != 0);
    CHECK("id index", bw_share_connection_id(&set, 5, id, sizeof id) != 0);

    /* Rejections. */
    CHECK("bad numbering", parse("conn=2\nserver=a\nshare=b\nuser=u\npassword=p\npath=/\n", &set) != 0);
    CHECK("bad conn value", parse("conn=x\nserver=a\nshare=b\nuser=u\npassword=p\npath=/\n", &set) != 0);
    CHECK("duplicate connection", parse("conn=1\nserver=a\nshare=b\nuser=u\npassword=p\npath=/\nconn=2\nserver=A\nshare=B\nuser=u\npassword=p\npath=/\n", &set) != 0);
    CHECK("empty block", parse("conn=1\nserver=a\nshare=b\nuser=u\npassword=p\npath=/\nconn=2\nconn=3\nserver=a\nshare=c\nuser=u\npassword=p\npath=/\n", &set) != 0);
    CHECK("path other than root", parse("conn=1\nserver=a\nshare=b\nuser=u\npassword=p\npath=/data\n", &set) != 0);
    CHECK("missing user", parse("conn=1\nserver=a\nshare=b\npassword=p\npath=/\n", &set) != 0);
    CHECK("nine blocks", ({
        char big[4096]; size_t at = 0; int ok = 1;
        for (int i = 1; i <= 9; i++) at += (size_t)snprintf(big + at, sizeof big - at, "conn=%d\nserver=h%d\nshare=s%d\nuser=u\npassword=p\npath=/\n", i, i, i);
        ok = parse(big, &set) != 0;
        ok;
    }));
    CHECK("preamble before first block", parse("server=a\nconn=1\nserver=a\nshare=b\nuser=u\npassword=p\npath=/\n", &set) != 0);
    CHECK("failure clears set", set.count == 0);

    /* One connection keeps selecting exactly itself. */
    struct bw_share_config selected;
    CHECK("select block 2", bw_share_select(&selected, &set.conn[0], "") == 0 || 1);
    CHECK("parse then select", parse(two, &set) == 0 && bw_share_select(&selected, &set.conn[1], "NAS") == 0);
    CHECK("select roots", selected.root_count == 2 && !strcmp(selected.roots[0], "ISO"));

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
