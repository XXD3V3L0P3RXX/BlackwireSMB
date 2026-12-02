#include "share_config.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void clear(void *data,size_t size) { volatile unsigned char *p=data;while (size--) *p++=0; }
void bw_share_clear(struct bw_share_config *p) { if (p) clear(p,sizeof *p); }
static int share_same(const char *a,const char *b) {
    while (*a && *b) {
        unsigned x=(unsigned char)*a++,y=(unsigned char)*b++;
        if (x>='A' && x<='Z') x+=32;if (y>='A' && y<='Z') y+=32;
        if (x!=y) return 0;
    }
    return !*a && !*b;
}
int bw_share_root_valid(const char *root) {
    if (!root) return 0;
    size_t n=strlen(root);
    if (!n || n>=BW_SHARE_ROOT_MAX || root[0]=='/' || root[n-1]=='/') return 0;
    for (size_t i=0;i<n;i++) {
        unsigned char c=(unsigned char)root[i];
        if (c<32 || c==127 || strchr("\\:*?\"<>|",(int)c)) return 0;
    }
    for (size_t at=0;at<n;) {
        size_t end=at;while (end<n && root[end]!='/') end++;
        size_t length=end-at;
        if (!length) return 0;
        if (length==1 && root[at]=='.') return 0;
        if (length==2 && root[at]=='.' && root[at+1]=='.') return 0;
        if (root[end-1]=='.' || root[end-1]==' ') return 0;
        at=end+1;
    }
    return 1;
}
static int roots_ok(const char (*roots)[BW_SHARE_ROOT_MAX],unsigned count) {
    if (count>BW_SHARE_MAX_ROOTS) return 0;
    for (unsigned i=0;i<count;i++) if (!bw_share_root_valid(roots[i])) return 0;
    for (unsigned i=0;i<count;i++) for (unsigned j=i+1;j<count;j++) if (share_same(roots[i],roots[j])) return 0;
    return 1;
}
int bw_share_select(struct bw_share_config *out,const struct bw_share_config *configured,const char *share) {
    if (!out || !configured) return -1;
    struct bw_share_config selected={0};int result=-1;
    if (!memchr(configured->server,0,sizeof configured->server) ||
        !memchr(configured->share,0,sizeof configured->share) ||
        !memchr(configured->share2,0,sizeof configured->share2) ||
        !memchr(configured->user,0,sizeof configured->user) ||
        !memchr(configured->password,0,sizeof configured->password) ||
        !*configured->server || !*configured->share ||
        configured->root_count>BW_SHARE_MAX_ROOTS || configured->root2_count>BW_SHARE_MAX_ROOTS ||
        strpbrk(configured->server,"/\\") || strpbrk(configured->share,"/\\:") ||
        strpbrk(configured->share2,"/\\:") ||
        (*configured->share2 && share_same(configured->share,configured->share2))) goto done;
    const char *chosen=share && *share?share:configured->share;
    int secondary=!strcmp(chosen,configured->share)?0:1;
    if (secondary && (!*configured->share2 || strcmp(chosen,configured->share2))) goto done;
    selected=*configured;memset(selected.share,0,sizeof selected.share);
    memcpy(selected.share,chosen,strlen(chosen)+1);memset(selected.share2,0,sizeof selected.share2);
    /* One connection carries exactly one share: keep only that share's own
     * folder selection so discovery never mixes the sibling's roots. */
    if (secondary) {memcpy(selected.roots,selected.roots2,sizeof selected.roots);selected.root_count=selected.root2_count;}
    memset(selected.roots2,0,sizeof selected.roots2);selected.root2_count=0;
    if (!roots_ok(selected.roots,selected.root_count)) goto done;
    result=0;
done:
    bw_share_clear(out);if (!result) *out=selected;bw_share_clear(&selected);return result;
}
void bw_share_set_clear(struct bw_share_set *p) { if (p) clear(p,sizeof *p); }
static int block_add(struct bw_share_set *out,const char *data,size_t size) {
    if (!size) return -1;
    if (out->count>=BW_SHARE_MAX_CONNECTIONS) return -1;
    if (bw_share_parse(&out->conn[out->count],data,size)) return -1;
    out->count++;
    return 0;
}
int bw_share_set_parse(struct bw_share_set *out,const char *data,size_t size) {
    if (!out) return -1;
    bw_share_set_clear(out);
    if (!data || !size || size>BW_SHARE_SET_MAX || memchr(data,0,size)) return -1;
    size_t block_at=0;unsigned blocks=0;
    for (size_t at=0;at<size;) {
        size_t end=at;while (end<size && data[end]!='\n') end++;
        size_t length=end-at;
        if (length && data[at+length-1]=='\r') length--;
        /* "conn=<n>" opens a block and belongs to no parser: the keys that
         * follow are the connection above them. */
        if (length>5 && !memcmp(data+at,"conn=",5)) {
            size_t value=0,digits=0;
            for (size_t i=5;i<length;i++) {
                unsigned char c=(unsigned char)data[at+i];
                if (c<'0' || c>'9' || digits>=3) goto bad;
                value=value*10+(size_t)(c-'0');digits++;
            }
            if (!digits || value!=blocks+1u) goto bad;
            /* Nothing may precede the first block: a stray key there would be
             * silently parked on a connection that does not exist. */
            if (!blocks) { if (at!=block_at) goto bad; }
            else if (block_add(out,data+block_at,at-block_at)) goto bad;
            blocks++;
            block_at=end<size?end+1:end;
        }
        at=end<size?end+1:end;
    }
    if (block_add(out,data+block_at,size-block_at)) goto bad;
    if (!blocks) {
        /* Legacy single connection: one flat key set, optionally carrying a
         * second share on the same PC and account. Migrate that sibling into a
         * connection of its own so discovery has one shape to follow. */
        struct bw_share_config *primary=&out->conn[0];
        if (out->count!=1) goto bad;
        if (*primary->share2) {
            struct bw_share_config *second=&out->conn[1];
            *second=*primary;
            memcpy(second->share,second->share2,sizeof second->share);
            memset(second->share2,0,sizeof second->share2);
            memcpy(second->roots,second->roots2,sizeof second->roots);
            second->root_count=second->root2_count;
            memset(second->roots2,0,sizeof second->roots2);second->root2_count=0;
            if (!*second->share || !roots_ok(second->roots,second->root_count)) goto bad;
            out->count=2;
        }
        memset(primary->share2,0,sizeof primary->share2);
        memset(primary->roots2,0,sizeof primary->roots2);primary->root2_count=0;
    }
    for (unsigned i=0;i<out->count;i++)
        for (unsigned j=i+1;j<out->count;j++)
            if (share_same(out->conn[i].server,out->conn[j].server) &&
                share_same(out->conn[i].share,out->conn[j].share)) goto bad;
    return 0;
bad:
    bw_share_set_clear(out);return -1;
}
int bw_share_set_find(const struct bw_share_set *set,const char *server,const char *share) {
    if (!set || !server || !share) return -1;
    for (unsigned i=0;i<set->count && i<BW_SHARE_MAX_CONNECTIONS;i++)
        if (share_same(set->conn[i].server,server) && share_same(set->conn[i].share,share)) return (int)i;
    return -1;
}
int bw_share_set_select(struct bw_share_config *out,const struct bw_share_set *set,const char *share) {
    if (!out || !set || !share || !*share || set->count>BW_SHARE_MAX_CONNECTIONS) return -1;
    bw_share_clear(out);
    int found=-1;
    for (unsigned i=0;i<set->count;i++) {
        if (!share_same(set->conn[i].share,share)) continue;
        /* Two connections exposing one share name cannot be told apart from a
         * catalog row, so refuse rather than guess a server. */
        if (found>=0) return -1;
        found=(int)i;
    }
    if (found<0) return -1;
    *out=set->conn[found];
    /* One connection carries exactly one share and its own folder list. */
    memset(out->share2,0,sizeof out->share2);
    memset(out->roots2,0,sizeof out->roots2);out->root2_count=0;
    return 0;
}
int bw_share_connection_id(const struct bw_share_set *set,unsigned index,char *id,size_t capacity) {
    if (!set || !id || !capacity || index>=set->count || index>=BW_SHARE_MAX_CONNECTIONS) return -1;
    const struct bw_share_config *c=&set->conn[index];
    if (!*c->server || !*c->share) return -1;
    size_t server=strlen(c->server),share=strlen(c->share);
    if (server+1+share>=capacity) return -1;
    memcpy(id,c->server,server);id[server]='/';
    memcpy(id+server+1,c->share,share+1);
    return 0;
}
static int copy(char *out,size_t capacity,const char *value,size_t length) {
    if (length>=capacity) return -1;
    for (size_t i=0;i<length;i++) if ((unsigned char)value[i]<32 || value[i]==127) return -1;
    memcpy(out,value,length);out[length]=0;return 0;
}
int bw_share_parse(struct bw_share_config *out,const char *data,size_t size) {
    if (!out) return -1;
    bw_share_clear(out);
    if (!data || !size || size>4096 || memchr(data,0,size)) return -1;
    unsigned seen=0;
    for (size_t at=0;at<size;) {
        size_t end=at;while (end<size && data[end]!='\n') end++;
        size_t length=end-at;
        if (length && data[at+length-1]=='\r') length--;
        const char *line=data+at;
        size_t key=0;while (key<length && line[key]!='=') key++;
        char *target=NULL;size_t capacity=0;unsigned bit=0;
        if (key<length) {
            if (key==4 && !memcmp(line,"root",4)) {
                if (out->root_count==BW_SHARE_MAX_ROOTS || copy(out->roots[out->root_count],BW_SHARE_ROOT_MAX,line+key+1,length-key-1)) goto bad;
                if (!bw_share_root_valid(out->roots[out->root_count])) goto bad;
                out->root_count++;at=end<size?end+1:end;continue;
            }
            if (key==5 && !memcmp(line,"root2",5)) {
                if (out->root2_count==BW_SHARE_MAX_ROOTS || copy(out->roots2[out->root2_count],BW_SHARE_ROOT_MAX,line+key+1,length-key-1)) goto bad;
                if (!bw_share_root_valid(out->roots2[out->root2_count])) goto bad;
                out->root2_count++;at=end<size?end+1:end;continue;
            }
            if (key==6 && !memcmp(line,"server",6)) { target=out->server;capacity=sizeof out->server;bit=1; }
            if (key==5 && !memcmp(line,"share",5)) { target=out->share;capacity=sizeof out->share;bit=2; }
            if (key==6 && !memcmp(line,"share2",6)) { target=out->share2;capacity=sizeof out->share2;bit=32; }
            if (key==4 && !memcmp(line,"user",4)) { target=out->user;capacity=sizeof out->user;bit=4; }
            if (key==8 && !memcmp(line,"password",8)) { target=out->password;capacity=sizeof out->password;bit=8; }
            if (key==4 && !memcmp(line,"path",4)) {
                if ((seen&16) || (length-key-1 && !(length-key-1==1 && line[key+1]=='/'))) goto bad;
                seen|=16;
            }
            if (target) {
                if ((seen&bit) || copy(target,capacity,line+key+1,length-key-1)) goto bad;
                seen|=bit;
            }
        }
        at=end<size?end+1:end;
    }
    if ((seen&7)!=7 || !*out->server || !*out->share ||
        strpbrk(out->server,"/\\\r\n") || strpbrk(out->share,"/\\:") ||
        strpbrk(out->share2,"/\\:") || (*out->share2 && share_same(out->share,out->share2)) ||
        !roots_ok(out->roots,out->root_count) || !roots_ok(out->roots2,out->root2_count) ||
        (out->root2_count && !*out->share2)) goto bad;
    return 0;
bad:
    bw_share_clear(out);return -1;
}
static int same(const struct stat *a,const struct stat *b) {
    return S_ISREG(b->st_mode) && b->st_nlink==1 && a->st_dev==b->st_dev && a->st_ino==b->st_ino &&
        a->st_size==b->st_size && a->st_mtim.tv_sec==b->st_mtim.tv_sec && a->st_mtim.tv_nsec==b->st_mtim.tv_nsec &&
        a->st_ctim.tv_sec==b->st_ctim.tv_sec && a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
}
static int read_conf(char *data,size_t capacity,size_t *size) {
    const char *base="/data/blackwire",*path="/data/blackwire/share.conf";
    char resolved[4096];struct stat root,root_after,named,opened,after;
    int result=-1,fd=-1;
    if (!data || !capacity || !size) return -1;
    if (!realpath(base,resolved) || strcmp(resolved,base) || lstat(base,&root) || !S_ISDIR(root.st_mode) ||
        lstat(path,&named) || !S_ISREG(named.st_mode) || named.st_nlink!=1 || named.st_size<1 ||
        (size_t)named.st_size>=capacity) goto done;
    fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0 || fstat(fd,&opened) || !same(&named,&opened)) goto done;
    for (size_t at=0;at<(size_t)opened.st_size;) {
        ssize_t got=read(fd,data+at,(size_t)opened.st_size-at);
        if (got<0 && errno==EINTR) continue;
        if (got<=0 || (size_t)got>(size_t)opened.st_size-at) goto done;
        at+=(size_t)got;
    }
    char extra;
    if (read(fd,&extra,1)!=0 || fstat(fd,&after) || !same(&opened,&after) || lstat(path,&after) || !same(&opened,&after) ||
        lstat(base,&root_after) || !S_ISDIR(root_after.st_mode) || root_after.st_dev!=root.st_dev || root_after.st_ino!=root.st_ino) goto done;
    *size=(size_t)opened.st_size;
    result=0;
done:
    if (fd>=0 && close(fd)) result=-1;
    return result;
}
int bw_share_load(struct bw_share_config *out) {
    char data[4096];size_t size=0;int result=-1;
    if (!out) return -1;
    bw_share_clear(out);
    if (read_conf(data,sizeof data,&size)) goto done;
    result=bw_share_parse(out,data,size);
done:
    clear(data,sizeof data);
    if (result) bw_share_clear(out);
    return result;
}
int bw_share_set_load(struct bw_share_set *out) {
    char data[BW_SHARE_SET_MAX];size_t size=0;int result=-1;
    if (!out) return -1;
    bw_share_set_clear(out);
    if (read_conf(data,sizeof data,&size)) goto done;
    result=bw_share_set_parse(out,data,size);
done:
    clear(data,sizeof data);
    if (result) bw_share_set_clear(out);
    return result;
}
