#include "source_catalog.h"
#include <string.h>

int bw_source_catalog_binding(struct bw_provider_binding *out,const struct bw_share_config *configured,const struct bw_catalog_item *item) {
    if (!out) return -1;memset(out,0,sizeof *out);
    if (!configured || !item || !memchr(item->source_share,0,sizeof item->source_share)) return -1;
    struct bw_share_config connection={0};
    int result=bw_share_select(&connection,configured,item->source_share) ||
        bw_provider_binding_init(out,&connection,item->source,item->title_id,bw_source_catalog_kind(item));
    bw_share_clear(&connection);return result?-1:0;
}
#include "source_param.h"
#include "send_diagnostic.h"
#include "../streamreader/copy_sha256.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int bw_source_catalog_available(const struct bw_catalog_item *p){return p&&(p->state==BW_CATALOG_FOLDER||p->state==BW_CATALOG_CONTAINER_READY);}
enum bw_provider_kind bw_source_catalog_kind(const struct bw_catalog_item *p){return p&&(p->state==BW_CATALOG_CONTAINER||p->state==BW_CATALOG_CONTAINER_READY)?BW_PROVIDER_CONTAINER:BW_PROVIDER_FOLDER;}
uint64_t bw_source_catalog_boot_bytes(const struct bw_catalog_item *p){return !p?0:p->state==BW_CATALOG_CONTAINER_READY?p->logical_boot_size:p->boot.size;}
const char *bw_source_catalog_status(const struct bw_catalog_item *p){
    static const char *states[]={"available","unavailable","invalid_metadata","container_unverified","available"};
    if(!p||(unsigned)p->state>BW_CATALOG_CONTAINER_READY)return "unavailable";
    if(p->state==BW_CATALOG_CONTAINER&&p->container_error==BW_PFS_UNSUPPORTED)return "unsupported_format";
    return states[p->state];
}
const char *bw_source_catalog_format(const struct bw_catalog_item *p){
    if(!p)return "";
    switch(p->container_kind){case BW_CONTAINER_PFS:return "pfs";case BW_CONTAINER_PFSC_PFS:return "pfsc_pfs";case BW_CONTAINER_WRAPPED_PFS:return "nested_pfs";
    case BW_CONTAINER_EXFAT:return "exfat";case BW_CONTAINER_PFSC_EXFAT:return "pfsc_exfat";case BW_CONTAINER_WRAPPED_EXFAT:return "nested_exfat";default:return "";}
}
int bw_source_catalog_image_same(const struct smb2_stat_64 *a,const struct smb2_stat_64 *b){
    return a&&b&&a->smb2_type==SMB2_TYPE_FILE&&b->smb2_type==SMB2_TYPE_FILE&&a->smb2_ino==b->smb2_ino&&a->smb2_size==b->smb2_size&&
        a->smb2_mtime==b->smb2_mtime&&a->smb2_mtime_nsec==b->smb2_mtime_nsec&&a->smb2_ctime==b->smb2_ctime&&a->smb2_ctime_nsec==b->smb2_ctime_nsec;
}
void bw_source_catalog_image_hash(const struct smb2_stat_64 *p,uint8_t out[32]){
    static const char domain[]="Blackwire catalog image generation v1";
    const uint64_t fields[]={p->smb2_type,p->smb2_ino,p->smb2_size,p->smb2_mtime,p->smb2_mtime_nsec,p->smb2_ctime,p->smb2_ctime_nsec};
    struct cp_sha sha;cp_sha_init(&sha);cp_sha_update(&sha,domain,sizeof domain);
    for(unsigned i=0;i<7;i++){uint8_t bytes[8];for(unsigned j=0;j<8;j++)bytes[j]=(uint8_t)(fields[i]>>(8*j));cp_sha_update(&sha,bytes,8);}
    cp_sha_final(&sha,out);
}
/* Existing callers use this as a boolean; -2 additionally preserves a proven
 * deadline expiry instead of labelling it a changed image generation. */
static int live(const struct bw_source_smb *p){struct timespec at;if(!p->smb||clock_gettime(CLOCK_MONOTONIC,&at))return -1;return ((double)at.tv_sec+(double)at.tv_nsec/1e9)>=p->deadline?-2:0;}
static int listed_time(uint64_t ticks,uint64_t seconds,uint64_t nsec){
    const uint64_t epoch=UINT64_C(116444736000000000);
    return ticks>=epoch&&(ticks-epoch)/10000000==seconds&&((ticks-epoch)%10000000)/10==nsec/1000;
}
static int listed_image(const struct bw_source_info *listed,const struct smb2_stat_64 *actual){
    return !(listed->attributes&0x450u)&&actual->smb2_type==SMB2_TYPE_FILE&&listed->inode==actual->smb2_ino&&listed->size==actual->smb2_size&&
        listed_time(listed->mtime_ticks,actual->smb2_mtime,actual->smb2_mtime_nsec)&&listed_time(listed->ctime_ticks,actual->smb2_ctime,actual->smb2_ctime_nsec);
}
static int fail(struct bw_source_catalog *p,const char *error){if(!p->error)p->error=error;return -1;}
static const char *image_operation(enum bw_container_smb_failure_operation operation){
    static const char *const names[]={"none","admit_stat","admit_metadata","open_readonly","generation_fstat","generation_stat",
        "generation_metadata","read_bounds","max_read","pread","close"};
    return (unsigned)operation<sizeof names/sizeof names[0]?names[operation]:"unknown";
}
static int image_access_refused(const struct bw_container_smb *image){
    return image->first_failure_seen&&image->first_failure_result_known&&
        (image->first_failure_operation==BW_IMAGE_FAILURE_ADMIT_STAT||image->first_failure_operation==BW_IMAGE_FAILURE_FSTAT||
         image->first_failure_operation==BW_IMAGE_FAILURE_GENERATION_STAT||image->first_failure_operation==BW_IMAGE_FAILURE_PREAD)&&
        (image->first_failure_result==-EACCES||image->first_failure_result==-EPERM);
}
struct candidate {char source[1024],name[241];struct bw_source_info info;unsigned depth;};
struct scan {struct bw_source_smb *source;struct bw_source_catalog *catalog;struct candidate *pending;size_t count,capacity;const char *relative;unsigned depth;};
struct logical_metadata {struct bw_source_smb *source;struct bw_pfs_inode boot,param,icon;size_t path_bytes;uint32_t files;int error,expired;};
static int logical(void *opaque,const char *path,const struct bw_pfs_inode *node){
    struct logical_metadata *p=opaque;
    int state=live(p->source);if(state){p->error=BW_CONTAINER_STALE;p->expired=state==-2;return -1;}
    size_t length=strnlen(path,BW_MANIFEST_MAX_PATH+1u);
    if(bw_manifest_validate_path(path,length)){p->error=BW_PFS_PATH;return -1;}
    if(bw_source_excluded(path))return 0;
    if(node->flags&1u){p->error=BW_PFS_UNSUPPORTED;return -1;}
    size_t n=length+1;
    if(p->files==BW_MANIFEST_MAX_FILES||n>BW_MANIFEST_MAX_PATH_BYTES-p->path_bytes){p->error=BW_PFS_LIMIT;return -1;}
    p->files++;p->path_bytes+=n;
    if(!strcmp(path,"eboot.bin"))p->boot=*node;
    if(!strcmp(path,"sce_sys/param.json"))p->param=*node;
    if(!strcmp(path,"sce_sys/icon0.png"))p->icon=*node;
    return 0;
}
static int inspect_image(struct scan *scan,const struct candidate *candidate,struct bw_catalog_item *item){
    struct bw_source_smb *source=scan->source;struct bw_container_smb *image=calloc(1,sizeof *image);uint8_t *json=NULL;int result=-1,bad=0;
    if(!image)return fail(scan->catalog,"catalog_image_allocation_failed");
    if(live(source)){bad=fail(scan->catalog,"catalog_image_scan_expired");goto done;}
    item->container_stage=BW_CATALOG_IMAGE_SIZE;
    if(candidate->info.size<48||candidate->info.size>BW_PFS_MAX_VOLUME){result=BW_PFS_UNSUPPORTED;goto done;}
    item->container_stage=BW_CATALOG_IMAGE_OPEN;
    result=bw_container_smb_open_owned_metadata(image,&source->smb,candidate->source);
    if(result==BW_PFS_IO||result==BW_CONTAINER_STALE){bad=fail(scan->catalog,
        image_access_refused(image)?"catalog_image_access_refused":"catalog_image_generation_or_io_failed");goto done;}
    if(!listed_image(&candidate->info,&image->admitted)){item->container_stage=BW_CATALOG_IMAGE_LISTING;bad=fail(scan->catalog,"catalog_image_listing_changed");goto done;}
    item->image=image->admitted;bw_source_catalog_image_hash(&item->image,item->image_sha256);
    item->container_kind=image->container.kind;
    if(result)goto done;
    item->container_stage=BW_CATALOG_IMAGE_NAMESPACE;
    struct logical_metadata metadata={.source=source};result=bw_container_walk(&image->container,logical,&metadata,NULL);
    item->namespace_files=metadata.files;item->namespace_path_bytes=(uint32_t)metadata.path_bytes;
    if(metadata.error)result=metadata.error;
    if(metadata.expired)bad=fail(scan->catalog,"catalog_image_scan_expired");
    if(result)goto done;
    item->container_stage=BW_CATALOG_IMAGE_BOOT;
    if(!metadata.boot.id||!metadata.boot.logical_size||metadata.boot.logical_size>UINT64_C(2147483648)){result=BW_PFS_FORMAT;goto done;}
    item->container_stage=BW_CATALOG_IMAGE_PARAM;
    if(!metadata.param.id||!metadata.param.logical_size||metadata.param.logical_size>BW_SOURCE_PARAM_LIMIT){result=BW_PFS_FORMAT;goto done;}
    json=malloc((size_t)metadata.param.logical_size);if(!json){bad=fail(scan->catalog,"catalog_image_param_allocation_failed");goto done;}
    item->container_stage=BW_CATALOG_IMAGE_PARAM_READ;
    result=bw_container_read(&image->container,"sce_sys/param.json",0,json,(size_t)metadata.param.logical_size);
    if(result)goto done;
    item->container_stage=BW_CATALOG_IMAGE_PARAM_METADATA;
    if(bw_source_param_metadata(json,(size_t)metadata.param.logical_size,item->title_id,item->title,sizeof item->title)){
        result=BW_PFS_FORMAT;goto done;
    }
    if(live(source)){bad=fail(scan->catalog,"catalog_image_scan_expired");goto done;}
    item->container_stage=BW_CATALOG_IMAGE_GENERATION;
    result=bw_container_validate(&image->container);if(result)goto done;
    item->logical_boot_size=metadata.boot.logical_size;item->state=BW_CATALOG_CONTAINER_READY;
    item->container_stage=BW_CATALOG_IMAGE_VALIDATED;
    if(metadata.icon.id&&metadata.icon.logical_size&&metadata.icon.logical_size<=BW_SOURCE_SMALL_FILE_LIMIT){
        item->logical_icon_size=metadata.icon.logical_size;item->cover=1;
    }
done:
    item->container_error=result;
    uint64_t requests=image->read_calls+2*image->generation_checks+(image->smb?3u:0u);
    if(image->read_bytes>UINT64_MAX-source->content_bytes||requests>UINT32_MAX-source->requests)bad=fail(scan->catalog,"catalog_image_counter_limit");
    else{source->content_bytes+=image->read_bytes;source->requests+=(uint32_t)requests;}
    if(image->handle&&bw_container_smb_close(image))bad=fail(scan->catalog,"catalog_image_close_failed");
    /* open() closes a refused format itself; retain any close/transport error
     * from that path too, and discard this whole partially scanned library. */
    if(image->last_transport_error)bad=fail(scan->catalog,"catalog_image_transport_failed");
    if(result==BW_PFS_IO||result==BW_CONTAINER_STALE)bad=fail(scan->catalog,image_access_refused(image)?"catalog_image_access_refused":"catalog_image_generation_or_io_failed");
    if(bad&&!scan->catalog->failure.source[0]){
        struct bw_catalog_failure *failure=&scan->catalog->failure;
        memcpy(failure->source,candidate->source,strlen(candidate->source)+1);
        const char *stage=bw_source_catalog_stage_name(item);memcpy(failure->stage,stage,strlen(stage)+1);
        const char *operation=image_operation(image->first_failure_operation);memcpy(failure->operation,operation,strlen(operation)+1);
        failure->container_result=result;failure->transport_result=image->first_failure_result;
        failure->transport_result_known=image->first_failure_result_known;
    }
    if(bad)bw_send_log("catalog-image-failure",
        "path=%.1023s stage=%s containerResult=%d containerError=%s catalogReason=%.128s transportResult=%d "
        "connectionPresent=%u containerKind=%d decoderResult=%d imageFailed=%d reads=%llu readBytes=%llu generationChecks=%llu namespaceFiles=%u deadline=%.6f",
        candidate->source,bw_source_catalog_stage_name(item),result,bw_source_catalog_error_name(item),
        scan->catalog->error?scan->catalog->error:"unavailable",image->last_transport_error,source->smb?1u:0u,
        image->container.kind,image->container.decoder_error,image->failed,
        (unsigned long long)image->read_calls,(unsigned long long)image->read_bytes,
        (unsigned long long)image->generation_checks,item->namespace_files,source->deadline);
    if(result){memset(item->title_id,0,sizeof item->title_id);memset(item->title,0,sizeof item->title);item->logical_boot_size=0;}
    free(json);free(image);return bad;
}
int bw_source_catalog_container_cover(struct bw_source_smb *source,const struct bw_catalog_item *item,size_t limit,void **out,size_t *size){
    if(out)*out=NULL;if(size)*size=0;
    if(!source||!item||!out||!size||item->state!=BW_CATALOG_CONTAINER_READY)return -1;
    if(!item->cover||!item->logical_icon_size||item->logical_icon_size>BW_SOURCE_SMALL_FILE_LIMIT||item->logical_icon_size>limit)return 1;
    struct bw_container_smb *image=calloc(1,sizeof *image);void *bytes=NULL;int result=-1;
    if(!image)goto done;
    if(live(source)||bw_container_smb_open_owned_metadata(image,&source->smb,item->source)||
       !bw_source_catalog_image_same(&item->image,&image->admitted)||image->container.kind!=item->container_kind)goto done;
    struct bw_container_file icon={0};
    if(bw_container_file_open(&image->container,"sce_sys/icon0.png",&icon)||icon.size!=item->logical_icon_size)goto done;
    bytes=malloc((size_t)icon.size);if(!bytes)goto done;
    if(live(source)||bw_container_file_read(&icon,0,bytes,(size_t)icon.size)||
       live(source)||bw_container_validate(&image->container))goto done;
    result=0;
done:
    if(image){
        uint64_t requests=image->read_calls+2*image->generation_checks+(image->smb?3u:0u);
        if(image->read_bytes>UINT64_MAX-source->content_bytes||requests>UINT32_MAX-source->requests)result=-1;
        else{source->content_bytes+=image->read_bytes;source->requests+=(uint32_t)requests;}
        if(image->handle&&bw_container_smb_close(image))result=-1;
        if(image->last_transport_error)result=-1;
    }
    if(result){free(bytes);if(!source->error)source->error="catalog_image_cover_generation_or_io_failed";}
    else{*out=bytes;*size=(size_t)item->logical_icon_size;}
    free(image);return result;
}
static int component(const char *name){size_t n=strlen(name);return n&&n<=240&&!strchr(name,'/')&&!bw_manifest_validate_path(name,n);}
static int image(const char *name){
    char extension[16];const char *dot=strrchr(name,'.');if(!dot||strlen(dot)>=sizeof extension)return 0;
    for(size_t i=0;i<=strlen(dot);i++){unsigned char c=(unsigned char)dot[i];extension[i]=(char)(c>='A'&&c<='Z'?c+32:c);}
    return !strcmp(extension,".ffpfsc")||!strcmp(extension,".pfsc")||!strcmp(extension,".pfs");
}
static struct bw_catalog_item *item(struct bw_source_catalog *p,const struct candidate *c){
    if(p->count>=BW_CATALOG_MAX_ITEMS){fail(p,"catalog_game_limit");return NULL;}
    if(p->count==p->capacity){size_t n=p->capacity?p->capacity*2:32;void *items=realloc(p->items,n*sizeof *p->items);
        if(!items){fail(p,"catalog_allocation_failed");return NULL;}p->items=items;p->capacity=n;}
    struct bw_catalog_item *out=&p->items[p->count++];memset(out,0,sizeof *out);memcpy(out->source,c->source,strlen(c->source)+1);memcpy(out->name,c->name,strlen(c->name)+1);return out;
}
static int queue(struct scan *p,const struct candidate *c){
    if(p->count>=BW_CATALOG_MAX_COLLECTIONS)return fail(p->catalog,"catalog_collection_limit");
    if(p->count==p->capacity){size_t n=p->capacity?p->capacity*2:32;void *next=realloc(p->pending,n*sizeof *p->pending);
        if(!next)return fail(p->catalog,"catalog_allocation_failed");p->pending=next;p->capacity=n;}
    p->pending[p->count++]=*c;return 0;
}
/* Examine one candidate folder. Returns 1 when it was admitted as a game
 * folder, 0 when it is not a game folder (the caller may descend into it) and
 * -1 on a scan failure. Startup metadata is bounded; bulk data is not read. */
static int exam_folder(struct scan *p,const char *source,const char *name,unsigned depth){
    struct bw_source_catalog *out=p->catalog;
    struct candidate c={0};c.depth=depth;
    size_t length=strlen(source),name_length=strlen(name);
    if(length>=sizeof c.source||name_length>=sizeof c.name)return fail(out,"catalog_source_path_limit");
    memcpy(c.source,source,length+1);memcpy(c.name,name,name_length+1);
    char path[1280];struct bw_source_info boot;
    int n=snprintf(path,sizeof path,"%s/eboot.bin",c.source);if(n<0||(size_t)n>=sizeof path)return fail(out,"catalog_source_path_limit");
    int status=bw_source_smb_file_info(p->source,path,&boot);
    if(status<0)return fail(out,p->source->error?p->source->error:"catalog_source_failed");
    if(status==BW_SOURCE_MISSING)return 0;
    struct bw_catalog_item *e=item(out,&c);if(!e)return -1;
    if(status||!boot.size||boot.size>UINT64_C(2147483648)){e->state=BW_CATALOG_BLOCKED;return 1;}
    e->boot=boot;
    n=snprintf(path,sizeof path,"%s/sce_sys/param.json",c.source);if(n<0||(size_t)n>=sizeof path)return fail(out,"catalog_source_path_limit");
    void *json=NULL;size_t size=0;
    status=bw_source_smb_small_file(p->source,path,BW_SOURCE_PARAM_LIMIT,&json,&size,&e->param);
    if(status<0){free(json);return fail(out,p->source->error?p->source->error:"catalog_source_failed");}
    if(status||bw_source_param_metadata(json,size,e->title_id,e->title,sizeof e->title)){e->state=BW_CATALOG_BAD_PARAM;free(json);return 1;}
    free(json);e->state=BW_CATALOG_FOLDER;
    n=snprintf(path,sizeof path,"%s/sce_sys/icon0.png",c.source);if(n<0||(size_t)n>=sizeof path)return fail(out,"catalog_source_path_limit");
    status=bw_source_smb_file_info(p->source,path,&e->icon);
    if(status<0)return fail(out,p->source->error?p->source->error:"catalog_source_failed");
    e->cover=!status&&e->icon.size&&e->icon.size<=BW_SOURCE_SMALL_FILE_LIMIT;
    return 1;
}
static int visit(void *opaque,const char *name,const struct bw_source_info *info){
    struct scan *p=opaque;struct bw_source_catalog *out=p->catalog;
    if(++out->entries>16384)return fail(out,"catalog_library_entry_limit");
    if(bw_source_excluded(name)||!component(name)){out->skipped++;return 0;}
    struct candidate c={0};c.info=*info;c.depth=p->depth;
    int n=snprintf(c.source,sizeof c.source,"%s%s%s",p->relative,*p->relative?"/":"",name);
    if(n<0||(size_t)n>=sizeof c.source||bw_manifest_validate_path(c.source,(size_t)n))return fail(out,"catalog_source_path_limit");
    memcpy(c.name,name,strlen(name)+1);
    if(info->attributes&0x440u){struct bw_catalog_item *e=item(out,&c);if(!e)return -1;e->state=BW_CATALOG_BLOCKED;return 0;}
    if(!(info->attributes&0x10u)){
        if(image(name)){struct bw_catalog_item *e=item(out,&c);if(!e)return -1;e->state=BW_CATALOG_CONTAINER;e->container_bytes=info->size;return inspect_image(p,&c,e);}
        else out->skipped++;
        return 0;
    }
    int folder=exam_folder(p,c.source,c.name,c.depth);
    if(folder<0)return -1;
    if(folder)return 0;
    if(c.depth>=BW_CATALOG_MAX_DEPTH){out->unsearched++;return 0;}
    return queue(p,&c);
}
static int compare(const void *a,const void *b){
    const unsigned char *x=(const unsigned char *)((const struct bw_catalog_item *)a)->source,*y=(const unsigned char *)((const struct bw_catalog_item *)b)->source;
    while(*x&&*y){unsigned l=*x++,r=*y++;if(l>='A'&&l<='Z')l+=32;if(r>='A'&&r<='Z')r+=32;if(l!=r)return l<r?-1:1;}
    return *x?1:*y?-1:0;
}
/* Scan one selected folder, or the share root when root is empty. A selected
 * folder that is itself a game folder is admitted once and never descended. */
static int scan_root(struct bw_source_smb *source,struct bw_source_catalog *out,const char *root,unsigned budget){
    struct scan scan={.source=source,.catalog=out,.relative=root?root:"",.depth=0};
    if(++out->collections>budget)return fail(out,"catalog_collection_limit");
    if(root&&*root){
        const char *name=strrchr(root,'/');name=name?name+1:root;
        int folder=exam_folder(&scan,root,name,0);
        if(folder<0)return -1;
        if(folder)return 0;
    }
    int bad=bw_source_smb_list(source,scan.relative,visit,&scan);
    for(size_t i=0;!bad&&i<scan.count;i++){
        /* visit() may grow pending; do not retain a pointer into that array. */
        struct candidate c=scan.pending[i];scan.relative=c.source;scan.depth=c.depth+1;
        if(++out->collections>budget){bad=fail(out,"catalog_collection_limit");break;}
        bad=bw_source_smb_list(source,c.source,visit,&scan);
    }
    free(scan.pending);
    return bad;
}
int bw_source_catalog_scan_roots(struct bw_source_smb *source,struct bw_source_catalog *out,const char *const *roots,unsigned count){
    if(!source||!out||(count&&!roots))return -1;
    memset(out,0,sizeof *out);
    int bad=0;
    /* A whole-share scan stays under the historical bound. A folder the user
     * selected is scanned on its own, so it gets the wider bound: a games
     * folder with hundreds of per-game subfolders is a normal selection, and
     * the entry budget still bounds the work. */
    unsigned budget=count?BW_CATALOG_ROOT_COLLECTIONS:BW_CATALOG_MAX_COLLECTIONS;
    if(!count)bad=scan_root(source,out,"",budget);
    for(unsigned i=0;!bad&&i<count;i++){
        if(!roots[i]||!bw_share_root_valid(roots[i])){bad=fail(out,"catalog_source_invalid_root");break;}
        bad=scan_root(source,out,roots[i],budget);
    }
    if(bad){if(!out->error)fail(out,source->error?source->error:"catalog_source_failed");return -1;}
    if(out->count>1)qsort(out->items,out->count,sizeof *out->items,compare);
    for(size_t i=1;i<out->count;i++)if(!compare(&out->items[i-1],&out->items[i]))return fail(out,"catalog_source_case_collision");
    return 0;
}
int bw_source_catalog_scan(struct bw_source_smb *source,struct bw_source_catalog *out){
    return bw_source_catalog_scan_roots(source,out,NULL,0);
}
void bw_source_catalog_destroy(struct bw_source_catalog *p){if(p){free(p->items);memset(p,0,sizeof *p);}}
struct json {char *bytes;size_t size,capacity;int bad;};
static void append(struct json *p,const char *bytes,size_t n){
    if(p->bad)return;
    if(n>16u*1024u*1024u-p->size-1){p->bad=1;return;}
    if(p->size+n+1>p->capacity){size_t next=p->capacity?p->capacity*2:4096;while(next<p->size+n+1)next*=2;
        void *data=realloc(p->bytes,next);if(!data){p->bad=1;return;}p->bytes=data;p->capacity=next;}
    memcpy(p->bytes+p->size,bytes,n);p->size+=n;p->bytes[p->size]=0;
}
static void text(struct json *p,const char *s){append(p,s,strlen(s));}
static void number(struct json *p,uint64_t value){char b[32];int n=snprintf(b,sizeof b,"%llu",(unsigned long long)value);if(n<0||(size_t)n>=sizeof b)p->bad=1;else append(p,b,(size_t)n);}
static void signed_number(struct json *p,int value){char b[32];int n=snprintf(b,sizeof b,"%d",value);if(n<0||(size_t)n>=sizeof b)p->bad=1;else append(p,b,(size_t)n);}
const char *bw_source_catalog_error_name(const struct bw_catalog_item *p){
    if(bw_source_catalog_kind(p)!=BW_PROVIDER_CONTAINER)return "not_applicable";
    switch(p->container_error){
    case BW_PFS_OK:return "none";case BW_PFS_ARGUMENT:return "invalid_argument";
    case BW_PFS_FORMAT:return "invalid_format";case BW_PFS_IO:return "io_failure";
    case BW_PFS_UNSUPPORTED:return "unsupported_format";case BW_PFS_RANGE:return "out_of_range";
    case BW_PFS_LIMIT:return "metadata_limit";case BW_PFS_MEMORY:return "memory_limit";
    case BW_PFS_PATH:return "invalid_path";case BW_PFS_NOT_FOUND:return "not_found";
    case BW_PFS_CALLBACK:return "callback_refused";case BW_CONTAINER_STALE:return "source_generation";
    case BW_CONTAINER_CODEC:return "codec_failure";case BW_CONTAINER_CANCELED:return "operation_canceled";
    default:return "unknown_error";
    }
}
const char *bw_source_catalog_stage_name(const struct bw_catalog_item *p){
    static const char *const stages[]={"not_checked","image_size","container_open","image_listing","namespace",
        "boot_file","param_file","param_read","param_metadata","generation","validated"};
    return p&&(unsigned)p->container_stage<sizeof stages/sizeof stages[0]?stages[p->container_stage]:"unknown";
}
static void string(struct json *p,const char *s){
    text(p,"\"");for(;*s;s++){unsigned char c=(unsigned char)*s;
        if(c=='"'||c=='\\'){char b[2]={'\\',(char)c};append(p,b,2);}
        else if(c<32){char b[7];snprintf(b,sizeof b,"\\u%04x",c);text(p,b);}
        else append(p,s,1);}
    text(p,"\"");
}
int bw_source_catalog_json(const struct bw_source_catalog *p,char **bytes,size_t *size){
    if(bytes)*bytes=NULL;if(size)*size=0;
    if(!p||!bytes||!size||p->error||p->count>BW_CATALOG_MAX_ITEMS||p->count>p->capacity||(p->count&&!p->items))return -1;
    struct json json={0};uint32_t candidates=0,validated=0,rejected=0;text(&json,"{\"items\":[");
    for(size_t i=0;i<p->count;i++){
        const struct bw_catalog_item *e=&p->items[i];if((unsigned)e->state>BW_CATALOG_CONTAINER_READY){json.bad=1;break;}
        if(i)text(&json,",");text(&json,"{\"source\":");string(&json,e->source);text(&json,",\"name\":");string(&json,e->source);text(&json,",\"folderName\":");string(&json,e->name);
        text(&json,",\"title\":");string(&json,*e->title?e->title:e->name);text(&json,",\"titleId\":");string(&json,e->title_id);
        text(&json,",\"sourceKind\":");string(&json,bw_source_catalog_kind(e)==BW_PROVIDER_CONTAINER?"container":"folder");text(&json,",\"status\":");string(&json,bw_source_catalog_status(e));
        text(&json,",\"sourcePolicy\":");number(&json,bw_source_catalog_available(e)?BW_PROVIDER_POLICY_V1:0);
        text(&json,",\"formatValidated\":");text(&json,e->state==BW_CATALOG_CONTAINER_READY?"true":"false");text(&json,",\"containerFormat\":");string(&json,bw_source_catalog_format(e));
        if(bw_source_catalog_kind(e)==BW_PROVIDER_CONTAINER){candidates++;if(e->state==BW_CATALOG_CONTAINER_READY)validated++;else rejected++;}
        text(&json,",\"containerErrorCode\":");signed_number(&json,e->container_error);text(&json,",\"containerErrorName\":");string(&json,bw_source_catalog_error_name(e));
        text(&json,",\"containerStage\":");string(&json,bw_source_catalog_stage_name(e));text(&json,",\"namespaceFilesObserved\":");number(&json,e->namespace_files);
        text(&json,",\"namespacePathBytesObserved\":");number(&json,e->namespace_path_bytes);
        char generation[65]={0};if(e->state==BW_CATALOG_CONTAINER_READY)for(unsigned j=0;j<32;j++)snprintf(generation+2*j,3,"%02x",e->image_sha256[j]);
        text(&json,",\"imageGenerationSha256\":");string(&json,generation);
        text(&json,",\"bootBytes\":");number(&json,bw_source_catalog_boot_bytes(e));text(&json,",\"containerBytes\":");number(&json,e->container_bytes);text(&json,",\"cover\":");text(&json,e->cover?"true":"false");text(&json,"}");
    }
    text(&json,"],\"containerCandidates\":");number(&json,candidates);text(&json,",\"containersValidated\":");number(&json,validated);
    text(&json,",\"containersRejected\":");number(&json,rejected);text(&json,",\"collections\":");number(&json,p->collections);text(&json,",\"entries\":");number(&json,p->entries);text(&json,",\"skipped\":");number(&json,p->skipped);text(&json,",\"unsearched\":");number(&json,p->unsearched);text(&json,"}");
    if(json.bad){free(json.bytes);return -1;}*bytes=json.bytes;*size=json.size;return 0;
}
