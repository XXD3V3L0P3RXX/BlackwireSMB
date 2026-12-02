#ifndef BW_SHARE_CONFIG_H
#define BW_SHARE_CONFIG_H
#include <stddef.h>
/* Optional selected folders inside one share. An empty list means the whole
 * share, which is the historical behaviour. Paths are share-relative, never
 * absolute, and stay exactly as configured so catalogue identity remains the
 * share-relative source path. */
#define BW_SHARE_MAX_ROOTS 4u
#define BW_SHARE_ROOT_MAX 241u
struct bw_share_config {
    char server[128],share[128],user[128],password[256];
    char share2[128];
    char roots[BW_SHARE_MAX_ROOTS][BW_SHARE_ROOT_MAX];
    char roots2[BW_SHARE_MAX_ROOTS][BW_SHARE_ROOT_MAX];
    unsigned root_count,root2_count;
};
/* Every configured PC share is one connection with its own address, share name
 * and sign-in. Games from all connections share one library; a game's source is
 * still pinned per connection through the binding digest, so two connections
 * may expose folders with the same name without colliding. */
#define BW_SHARE_MAX_CONNECTIONS 8u
/* Bound for one whole share.conf: eight connections of the legacy maximum. */
#define BW_SHARE_SET_MAX (4096u*BW_SHARE_MAX_CONNECTIONS)
struct bw_share_set {
    struct bw_share_config conn[BW_SHARE_MAX_CONNECTIONS];
    unsigned count;
};
void bw_share_clear(struct bw_share_config *);
void bw_share_set_clear(struct bw_share_set *);
int bw_share_parse(struct bw_share_config *,const char *,size_t);
/* Multi-connection share.conf: one "conn=" line opens each block, the rest of
 * the keys belong to the connection above them. A file without any "conn" line
 * is read as the legacy single connection, and a legacy "share2"/"root2"
 * selection is migrated into its own second connection. */
int bw_share_set_parse(struct bw_share_set *,const char *,size_t);
int bw_share_set_load(struct bw_share_set *);
/* Index of the connection carrying this address and share name, or -1. */
int bw_share_set_find(const struct bw_share_set *,const char *server,const char *share);
/* Copy the one connection whose share name matches, resolved exactly like a
 * configured sibling share. Returns -1 unless exactly one connection matches,
 * so an ambiguous name never silently binds a game to the wrong server. */
int bw_share_set_select(struct bw_share_config *,const struct bw_share_set *,const char *share);
/* Stable per-connection identity for requests and status: address plus share,
 * with no credentials. Returns 0 and writes id when the index is valid. */
int bw_share_connection_id(const struct bw_share_set *,unsigned index,char *id,size_t capacity);
/* Structural validation for one selected folder: share-relative, forward
 * slashes only, no empty/'.'/'..' component, no Windows-invalid character and
 * no component with a trailing dot or space. */
int bw_share_root_valid(const char *);
/* Select one configured share on the same server/account. Empty selects the
 * primary share. The returned connection contains only that share and that
 * share's own selected folders, normalised into roots/root_count; callers
 * clear it after use. Supports out == configured. */
int bw_share_select(struct bw_share_config *out,const struct bw_share_config *configured,const char *share);
/* Read only the existing canonical /data/blackwire/share.conf. Credentials
 * must never enter public status/logs. The caller clears them after connecting.
 */
int bw_share_load(struct bw_share_config *);
#endif
