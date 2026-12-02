#ifndef BW_GAME_STOP_IDENTITY_H
#define BW_GAME_STOP_IDENTITY_H
#include <stddef.h>
#include <stdint.h>
#define BW_STOP_PROFILE_FW UINT32_C(0x13000040)
/* Accepted kernel profiles: the real PS5 system-software releases from 10.60
 * through 13.60, as major.minor. Only the high 16 bits identify a release; the
 * low bits are build digits that differ per region and beta. Every record is
 * still validated field by field at parse time (record size, flags, pid,
 * terminated comm, sane start time), so a firmware whose kinfo_proc layout
 * differs is refused instead of misread. This table only decides whether we
 * attempt the read. */
static const uint16_t bw_stop_profile_releases[]={
    0x1060u,0x1040u,
    0x1100u,0x1120u,0x1140u,0x1160u,
    0x1200u,0x1202u,0x1220u,0x1240u,0x1260u,0x1270u,
    0x1300u,0x1320u,0x1340u,0x1342u,0x1360u};
static inline int bw_stop_profile_fw_ok(uint32_t fw){
    uint32_t release=(fw>>16)&0xFFFFu;
    for(unsigned i=0;i<sizeof bw_stop_profile_releases/sizeof bw_stop_profile_releases[0];i++)
        if(release==bw_stop_profile_releases[i])return 1;
    return 0;}
#define BW_STOP_PROFILE_RECORD 1096u
#define BW_STOP_PROFILE_MAX_AGE_US INT64_C(60000000)
struct bw_stop_identity { int32_t pid; int64_t start_sec,start_usec; char role[20]; };
/* Parse ONLY the empirical public prefix approved for this isolated control.
 * Nonzero return is UNKNOWN; sanitized private pointer fields are not read. */
int bw_stop_identity_parse(const void *,size_t,uint32_t,int32_t,struct bw_stop_identity *);
int bw_stop_identity_admit(const struct bw_stop_identity *,int64_t wall_us);
/* 1=same admitted generation/role, -1=UNKNOWN. Never returns positive exit. */
int bw_stop_identity_match(const struct bw_stop_identity *,const struct bw_stop_identity *);
#endif
