#ifndef BW_NATIVE_REQUEST_H
#define BW_NATIVE_REQUEST_H
#include "../streamreader/share_config.h"
#include <stdint.h>
#include "../streamreader/manifest.h"
struct bw_native_setup_request {
    struct bw_share_set values;
    uint32_t revision;
    unsigned keep_credentials;
    unsigned share2_present;
    /* Absent arrays keep the stored folder selection, exactly like an absent
     * share2 keeps the stored second share. */
    unsigned roots_present,roots2_present;
    /* 1 when the sheet sent connections[], one object per configured PC share.
     * That form carries an explicit folder list per connection and never keeps
     * a stored selection implicitly. */
    unsigned connections_present;
    /* Per connection: keep the saved password because this object omitted it. */
    unsigned keep[BW_SHARE_MAX_CONNECTIONS];
};
/* Strict bounded flat JSON. No duplicate/unknown keys, coercion, NUL/control
 * values, invalid UTF-8, ambiguous credentials or nested objects. Output is
 * cleared on failure; caller clears it after the asynchronous worker finishes. */
int bw_native_setup_request_parse(const void *,size_t,struct bw_native_setup_request *);
/* Read-only folder browsing for the settings sheet. Uses the draft connection
 * typed in the form, never a saved configuration, so a share can be narrowed
 * before it has ever passed a full library scan. An empty path lists the share
 * root. Nothing is persisted. */
struct bw_native_browse_request {
    char server[128],share[128],user[128],password[256];
    char path[BW_MANIFEST_MAX_PATH+1];
    unsigned keep_credentials;
};
int bw_native_browse_request_parse(const void *,size_t,struct bw_native_browse_request *);
struct bw_native_send_request {char source[BW_MANIFEST_MAX_PATH+1],source_binding[75];uint64_t library_generation;uint32_t settings_revision;};
int bw_native_send_request_parse(const void *,size_t,struct bw_native_send_request *);
void bw_native_sensitive_clear(void *,size_t);
#endif
