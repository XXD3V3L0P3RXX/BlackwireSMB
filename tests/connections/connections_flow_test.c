/* Multiple PC shares: the saved file format, the request shape the settings
 * sheet sends, and the lookup that binds a catalog row back to its connection. */
#include "../../src/blackwire/library/native_request.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* The Send parser lives in the same translation unit but is not exercised
 * here; its manifest dependency is stubbed so this test links alone. */
enum bw_manifest_error bw_manifest_validate_path(const char *path, size_t length) {
    (void)path; (void)length; return 0;
}

static int checks;
#define CHECK(x) do { assert(x); checks++; } while (0)

static int setup(const char *body, struct bw_native_setup_request *out) {
    return bw_native_setup_request_parse(body, strlen(body), out);
}

int main(void) {
    struct bw_native_setup_request r;

    /* ---- The saved file -------------------------------------------------- */
    {
        static const char file[] =
            "conn=1\nserver=192.0.2.10\nshare=Library\nuser=alice\npassword=a\nroot=Games/PS5\n"
            "conn=2\nserver=192.0.2.11\nshare=Archive\nuser=bob\npassword=b\n";
        struct bw_share_set set;
        CHECK(!bw_share_set_parse(&set, file, sizeof file - 1));
        CHECK(set.count == 2);
        CHECK(!strcmp(set.conn[0].share, "Library"));
        CHECK(set.conn[0].root_count == 1 && !strcmp(set.conn[0].roots[0], "Games/PS5"));
        CHECK(!strcmp(set.conn[1].server, "192.0.2.11"));
        CHECK(set.conn[1].root_count == 0);
        bw_share_set_clear(&set);
    }
    /* A legacy file with a second share becomes two connections. */
    {
        static const char file[] =
            "server=192.0.2.10\nshare=Library\nshare2=Archive\nuser=alice\npassword=a\npath=\nroot=Library/Games\nroot2=Archive/Games\n";
        struct bw_share_set set;
        CHECK(!bw_share_set_parse(&set, file, sizeof file - 1));
        CHECK(set.count == 2);
        CHECK(!strcmp(set.conn[0].share, "Library") && !strcmp(set.conn[1].share, "Archive"));
        /* Each sibling keeps its own folder list, never the other one. */
        CHECK(set.conn[0].root_count == 1 && !strcmp(set.conn[0].roots[0], "Library/Games"));
        CHECK(set.conn[1].root_count == 1 && !strcmp(set.conn[1].roots[0], "Archive/Games"));
        CHECK(!*set.conn[0].share2 && !set.conn[0].root2_count);
        bw_share_set_clear(&set);
    }
    /* ---- Binding a catalog row back to its connection -------------------- */
    {
        static const char file[] =
            "conn=1\nserver=192.0.2.10\nshare=Library\nuser=alice\npassword=a\n"
            "conn=2\nserver=192.0.2.10\nshare=Archive\nuser=alice\npassword=a\n";
        struct bw_share_set set; struct bw_share_config picked;
        CHECK(!bw_share_set_parse(&set, file, sizeof file - 1));
        CHECK(!bw_share_set_select(&picked, &set, "Archive"));
        CHECK(!strcmp(picked.share, "Archive"));
        bw_share_clear(&picked);
        CHECK(bw_share_set_select(&picked, &set, "Missing") != 0);
        /* Two connections with one share name cannot be told apart, so the
         * lookup refuses instead of guessing a server. */
        strcpy(set.conn[1].share, "Library");
        CHECK(bw_share_set_select(&picked, &set, "Library") != 0);
        bw_share_set_clear(&set);
    }
    /* ---- The request the sheet sends ------------------------------------- */
    {
        static const char body[] =
            "{\"revision\":7,\"connections\":["
            "{\"server\":\"192.0.2.10\",\"share\":\"Library\",\"smbUser\":\"alice\",\"smbPassword\":\"a\","
            "\"keepCredentials\":false,\"roots\":[\"Games/PS5\",\"Games/PS4\"]},"
            "{\"server\":\"192.0.2.10\",\"share\":\"Archive\",\"smbUser\":\"alice\","
            "\"keepCredentials\":true,\"roots\":[]}]}";
        CHECK(!setup(body, &r));
        CHECK(r.revision == 7 && r.connections_present == 1);
        CHECK(r.values.count == 2);
        CHECK(!strcmp(r.values.conn[0].share, "Library") && r.values.conn[0].root_count == 2);
        CHECK(!*r.values.conn[1].password && r.keep[1] == 1 && r.values.conn[1].root_count == 0);
        bw_native_sensitive_clear(&r, sizeof r);
    }
    /* Rejections: the same share twice, a mixed legacy key, a kept password
     * that is also sent, nine connections and an empty list. */
    {
        static const char duplicate[] =
            "{\"revision\":1,\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"A\",\"share\":\"S\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]}]}";
        static const char mixed[] =
            "{\"revision\":1,\"server\":\"a\",\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]}]}";
        static const char both[] =
            "{\"revision\":1,\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"keepCredentials\":true,\"roots\":[]}]}";
        static const char empty[] = "{\"revision\":1,\"connections\":[]}";
        static const char *nine =
            "{\"revision\":1,\"connections\":["
            "{\"server\":\"h1\",\"share\":\"s1\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h2\",\"share\":\"s2\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h3\",\"share\":\"s3\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h4\",\"share\":\"s4\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h5\",\"share\":\"s5\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h6\",\"share\":\"s6\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h7\",\"share\":\"s7\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h8\",\"share\":\"s8\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]},"
            "{\"server\":\"h9\",\"share\":\"s9\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[]}]}";
        struct bw_native_setup_request bad;
        CHECK(setup(duplicate, &bad) != 0);
        CHECK(setup(mixed, &bad) != 0);
        CHECK(setup(both, &bad) != 0);
        CHECK(setup(empty, &bad) != 0);
        CHECK(setup(nine, &bad) != 0);
        CHECK(bw_native_setup_request_parse(NULL, 0, &bad) != 0);
    }
    /* A connection may name a folder at most four times and one path only. */
    {
        static const char repeat[] =
            "{\"revision\":1,\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[\"x\",\"X\"]}]}";
        static const char traverse[] =
            "{\"revision\":1,\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"smbUser\":\"u\",\"smbPassword\":\"p\",\"roots\":[\"../etc\"]}]}";
        struct bw_native_setup_request bad;
        CHECK(setup(repeat, &bad) != 0);
        CHECK(setup(traverse, &bad) != 0);
    }
    /* The account name is mandatory in both shapes: a share that reuses the
     * saved password still has to name its account, and a share that sends one
     * has to send a non-empty password. A sheet that omits either is refused
     * here, before anything is written. */
    {
        static const char keptWithoutUser[] =
            "{\"revision\":1,\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"keepCredentials\":true,\"roots\":[]}]}";
        static const char emptyPassword[] =
            "{\"revision\":1,\"connections\":[{\"server\":\"a\",\"share\":\"s\",\"smbUser\":\"u\",\"smbPassword\":\"\",\"roots\":[]}]}";
        struct bw_native_setup_request bad;
        CHECK(setup(keptWithoutUser, &bad) != 0);
        CHECK(setup(emptyPassword, &bad) != 0);
    }
    printf("{\"passed\":true,\"cases\":%d,\"connections\":true,\"credentialsPrinted\":false}\n", checks);
    return 0;
}