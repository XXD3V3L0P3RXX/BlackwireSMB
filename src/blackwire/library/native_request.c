#include "native_request.h"
#include "native_json.h"
struct parser {const unsigned char *bytes;size_t size,at;};
void bw_native_sensitive_clear(void *memory,size_t size){volatile unsigned char *p=memory;while(size--)*p++=0;}
static void space(struct parser *p){while(p->at<p->size&&(p->bytes[p->at]==' '||p->bytes[p->at]=='\t'||p->bytes[p->at]=='\r'||p->bytes[p->at]=='\n'))p->at++;}
static int hex(struct parser *p,uint32_t *out){
    if(p->size-p->at<4)return -1;uint32_t value=0;
    for(unsigned i=0;i<4;i++){unsigned c=p->bytes[p->at++],n;if(c>='0'&&c<='9')n=c-'0';else if(c>='a'&&c<='f')n=c-'a'+10;else if(c>='A'&&c<='F')n=c-'A'+10;else return -1;value=(value<<4)|n;}
    *out=value;return 0;
}
static int add(char *out,size_t capacity,size_t *used,uint32_t c){
    unsigned char bytes[4];size_t size;
    if(c<0x80){bytes[0]=(unsigned char)c;size=1;}
    else if(c<0x800){bytes[0]=(unsigned char)(0xc0|(c>>6));bytes[1]=(unsigned char)(0x80|(c&63));size=2;}
    else if(c<0x10000){bytes[0]=(unsigned char)(0xe0|(c>>12));bytes[1]=(unsigned char)(0x80|((c>>6)&63));bytes[2]=(unsigned char)(0x80|(c&63));size=3;}
    else{bytes[0]=(unsigned char)(0xf0|(c>>18));bytes[1]=(unsigned char)(0x80|((c>>12)&63));bytes[2]=(unsigned char)(0x80|((c>>6)&63));bytes[3]=(unsigned char)(0x80|(c&63));size=4;}
    if(c<32||c==127||size>=capacity-*used)return -1;memcpy(out+*used,bytes,size);*used+=size;return 0;
}
static int string(struct parser *p,char *out,size_t capacity){
    if(p->at>=p->size||p->bytes[p->at++]!='"')return -1;size_t used=0;
    while(p->at<p->size){
        unsigned char c=p->bytes[p->at++];if(c=='"'){out[used]=0;return bw_json_utf8(out)?0:-1;}
        if(c=='\\'){
            if(p->at>=p->size)return -1;c=p->bytes[p->at++];
            if(c=='u'){
                uint32_t value;if(hex(p,&value))return -1;
                if(value>=0xd800&&value<=0xdbff){
                    if(p->size-p->at<6||p->bytes[p->at]!='\\'||p->bytes[p->at+1]!='u')return -1;
                    p->at+=2;uint32_t low;if(hex(p,&low)||low<0xdc00||low>0xdfff)return -1;value=0x10000+((value-0xd800)<<10)+(low-0xdc00);
                }else if(value>=0xdc00&&value<=0xdfff)return -1;
                if(add(out,capacity,&used,value))return -1;continue;
            }
            if(c!='"'&&c!='\\'&&c!='/')return -1;
        }
        if(c<32||c==127||used+1>=capacity)return -1;out[used++]=(char)c;
    }return -1;
}
static int number(struct parser *p,uint32_t *out){
    if(p->at>=p->size||p->bytes[p->at]<'0'||p->bytes[p->at]>'9')return -1;
    uint32_t value=0;size_t start=p->at;
    while(p->at<p->size&&p->bytes[p->at]>='0'&&p->bytes[p->at]<='9'){
        unsigned c=p->bytes[p->at++]-'0';if(value>(UINT32_MAX-c)/10)return -1;value=value*10+c;
    }
    if(p->at-start>1&&p->bytes[start]=='0')return -1;*out=value;return 0;
}
static int root_same(const char *a,const char *b){
    while(*a&&*b){unsigned x=(unsigned char)*a++,y=(unsigned char)*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}
    return !*a&&!*b;
}
/* Flat array of selected share-relative folders. Every entry is structurally
 * validated here so a later scan never receives an absolute or traversing
 * path, and a case-insensitive duplicate is refused before it can collide in
 * the catalogue. */
static int roots_array(struct parser *p,char (*roots)[BW_SHARE_ROOT_MAX],unsigned *count){
    space(p);if(p->at>=p->size||p->bytes[p->at++]!='[')return -1;
    space(p);if(p->at<p->size&&p->bytes[p->at]==']'){p->at++;*count=0;return 0;}
    for(;;){
        char value[BW_SHARE_ROOT_MAX];
        if(string(p,value,sizeof value)||!bw_share_root_valid(value)||*count==BW_SHARE_MAX_ROOTS)return -1;
        for(unsigned i=0;i<*count;i++)if(root_same(value,roots[i]))return -1;
        memcpy(roots[*count],value,sizeof value);(*count)++;
        space(p);if(p->at>=p->size)return -1;unsigned c=p->bytes[p->at++];if(c==']')return 0;if(c!=',')return -1;
    }
}
/* One object inside connections[]. Every field is explicit except the password,
 * which may be kept from the saved connection with that address and share. */
static int connection_object(struct parser *p,struct bw_share_config *out,unsigned *keep){
    space(p);if(p->at>=p->size||p->bytes[p->at++]!='{')return -1;
    unsigned seen=0;
    for(;;){
        space(p);char key[32];if(string(p,key,sizeof key))return -1;space(p);
        if(p->at==p->size||p->bytes[p->at++]!=':')return -1;space(p);
        unsigned bit=0;char *target=NULL;size_t capacity=0;
        if(!strcmp(key,"server")){bit=1;target=out->server;capacity=sizeof out->server;}
        else if(!strcmp(key,"share")){bit=2;target=out->share;capacity=sizeof out->share;}
        else if(!strcmp(key,"smbUser")){bit=4;target=out->user;capacity=sizeof out->user;}
        else if(!strcmp(key,"smbPassword")){bit=8;target=out->password;capacity=sizeof out->password;}
        else if(!strcmp(key,"roots")){bit=16;}
        else if(!strcmp(key,"keepCredentials"))bit=32;
        else return -1;
        if(seen&bit)return -1;seen|=bit;
        if(bit==16){if(roots_array(p,out->roots,&out->root_count))return -1;}
        else if(target){if(string(p,target,capacity))return -1;}
        else if(p->size-p->at>=4&&!memcmp(p->bytes+p->at,"true",4)){*keep=1;p->at+=4;}
        else if(p->size-p->at>=5&&!memcmp(p->bytes+p->at,"false",5)){*keep=0;p->at+=5;}
        else return -1;
        space(p);if(p->at>=p->size)return -1;unsigned c=p->bytes[p->at++];
        if(c=='}')break;if(c!=',')return -1;
    }
    if((seen&7)!=7||!*out->server||!*out->share)return -1;
    if(strpbrk(out->server,"/\\"))return -1;
    if(strpbrk(out->share,"/:\\"))return -1;
    /* A kept password is resolved against the saved connection for exactly this
     * address and share, so an empty one is only acceptable there. Sending both
     * a password and the keep flag would leave two answers to one question. */
    if(*keep)return (seen&8)?-1:0;
    if(!(seen&8)||!*out->password)return -1;
    return 0;
}
static int connections_array(struct parser *p,struct bw_native_setup_request *out){
    space(p);if(p->at>=p->size||p->bytes[p->at++]!='[')return -1;
    space(p);if(p->at<p->size&&p->bytes[p->at]==']')return -1;
    for(;;){
        if(out->values.count==BW_SHARE_MAX_CONNECTIONS)return -1;
        struct bw_share_config *conn=&out->values.conn[out->values.count];
        unsigned keep=0;
        if(connection_object(p,conn,&keep))return -1;
        out->keep[out->values.count]=keep;
        out->values.count++;
        space(p);if(p->at>=p->size)return -1;unsigned c=p->bytes[p->at++];
        if(c==']')return 0;if(c!=',')return -1;
    }
}
int bw_native_setup_request_parse(const void *bytes,size_t size,struct bw_native_setup_request *out){
    if(!out)return -1;memset(out,0,sizeof *out);
    if(!bytes||!size||size>BW_SHARE_SET_MAX||memchr(bytes,0,size))return -1;
    struct parser p={bytes,size,0};unsigned seen=0;space(&p);if(p.at==size||p.bytes[p.at++]!='{')goto bad;
    space(&p);if(p.at<size&&p.bytes[p.at]=='}')goto bad;
    for(;;){
        char key[32];if(string(&p,key,sizeof key))goto bad;space(&p);if(p.at==size||p.bytes[p.at++]!=':')goto bad;space(&p);
        unsigned bit=0;char *target=NULL;size_t capacity=0;
        if(!strcmp(key,"connections"))bit=512;
        else if(!strcmp(key,"server")){bit=1;target=out->values.conn[0].server;capacity=sizeof out->values.conn[0].server;}
        else if(!strcmp(key,"share")){bit=2;target=out->values.conn[0].share;capacity=sizeof out->values.conn[0].share;}
        else if(!strcmp(key,"share2")){bit=64;target=out->values.conn[0].share2;capacity=sizeof out->values.conn[0].share2;out->share2_present=1;}
        else if(!strcmp(key,"roots")){bit=128;if(seen&bit)goto bad;out->roots_present=1;if(roots_array(&p,out->values.conn[0].roots,&out->values.conn[0].root_count))goto bad;}
        else if(!strcmp(key,"roots2")){bit=256;if(seen&bit)goto bad;out->roots2_present=1;if(roots_array(&p,out->values.conn[0].roots2,&out->values.conn[0].root2_count))goto bad;}
        else if(!strcmp(key,"smbUser")){bit=4;target=out->values.conn[0].user;capacity=sizeof out->values.conn[0].user;}
        else if(!strcmp(key,"smbPassword")){bit=8;target=out->values.conn[0].password;capacity=sizeof out->values.conn[0].password;}
        else if(!strcmp(key,"revision"))bit=16;else if(!strcmp(key,"keepCredentials"))bit=32;else goto bad;
        if(seen&bit)goto bad;seen|=bit;
        if(bit==512){out->connections_present=1;if(connections_array(&p,out))goto bad;goto separator;}
        if(bit==128||bit==256)goto separator;
        if(target){if(string(&p,target,capacity))goto bad;}
        else if(bit==16){if(number(&p,&out->revision))goto bad;}
        else if(p.size-p.at>=4&&!memcmp(p.bytes+p.at,"true",4)){out->keep_credentials=1;p.at+=4;}
        else if(p.size-p.at>=5&&!memcmp(p.bytes+p.at,"false",5)){out->keep_credentials=0;p.at+=5;}
        else goto bad;
separator:
        space(&p);if(p.at==size)goto bad;unsigned c=p.bytes[p.at++];if(c=='}')break;if(c!=',')goto bad;space(&p);
    }
    space(&p);
    if(p.at!=size||(seen&16)!=16||!out->revision)goto bad;
    if(out->connections_present){
        /* The connections form owns its own shape: mixing the legacy flat keys
         * would leave two competing definitions of the first connection. */
        if(seen!=(16u|512u)||!out->values.count)goto bad;
        for(unsigned i=0;i<out->values.count;i++)
            for(unsigned j=i+1;j<out->values.count;j++){
                const char *a_server=out->values.conn[i].server,*b_server=out->values.conn[j].server;
                if(root_same(a_server,b_server)&&root_same(out->values.conn[i].share,out->values.conn[j].share))goto bad;
            }
        return 0;
    }
    out->values.count=1;
    if((seen&51)!=51||!*out->values.conn[0].server||!*out->values.conn[0].share||
       strpbrk(out->values.conn[0].server,"/\\")||strpbrk(out->values.conn[0].share,"/\\:")||strpbrk(out->values.conn[0].share2,"/\\:")||
       (out->keep_credentials?(seen&12)!=0:(seen&12)!=12)||(out->values.conn[0].root2_count&&!*out->values.conn[0].share2))goto bad;
    return 0;
bad:
    bw_native_sensitive_clear(out,sizeof *out);return -1;
}
int bw_native_browse_request_parse(const void *bytes,size_t size,struct bw_native_browse_request *out){
    if(!out)return -1;memset(out,0,sizeof *out);
    if(!bytes||!size||size>4096||memchr(bytes,0,size))return -1;
    struct parser p={bytes,size,0};unsigned seen=0;space(&p);if(p.at==size||p.bytes[p.at++]!='{')goto bad;
    space(&p);if(p.at<size&&p.bytes[p.at]=='}')goto bad;
    for(;;){
        char key[32];if(string(&p,key,sizeof key))goto bad;space(&p);if(p.at==size||p.bytes[p.at++]!=':')goto bad;space(&p);
        unsigned bit=0;char *target=NULL;size_t capacity=0;
        if(!strcmp(key,"server")){bit=1;target=out->server;capacity=sizeof out->server;}
        else if(!strcmp(key,"share")){bit=2;target=out->share;capacity=sizeof out->share;}
        else if(!strcmp(key,"smbUser")){bit=4;target=out->user;capacity=sizeof out->user;}
        else if(!strcmp(key,"smbPassword")){bit=8;target=out->password;capacity=sizeof out->password;}
        else if(!strcmp(key,"path")){bit=16;target=out->path;capacity=sizeof out->path;}
        else if(!strcmp(key,"keepCredentials"))bit=32;
        else goto bad;
        if(seen&bit)goto bad;seen|=bit;
        if(target){if(string(&p,target,capacity))goto bad;}
        else if(p.size-p.at>=4&&!memcmp(p.bytes+p.at,"true",4)){out->keep_credentials=1;p.at+=4;}
        else if(p.size-p.at>=5&&!memcmp(p.bytes+p.at,"false",5)){out->keep_credentials=0;p.at+=5;}
        else goto bad;
        space(&p);if(p.at==size)goto bad;unsigned c=p.bytes[p.at++];if(c=='}')break;if(c!=',')goto bad;space(&p);
    }
    space(&p);
    if(p.at!=size||(seen&3)!=3||!*out->server||!*out->share||
       strpbrk(out->server,"/\\")||strpbrk(out->share,"/\\:"))goto bad;
    if(!out->keep_credentials&&!*out->user)goto bad;
    if(*out->path&&!bw_share_root_valid(out->path))goto bad;
    return 0;
bad:
    bw_native_sensitive_clear(out,sizeof *out);return -1;
}
int bw_native_send_request_parse(const void *bytes,size_t size,struct bw_native_send_request *out){
    if(!out)return -1;memset(out,0,sizeof *out);if(!bytes||!size||size>4096||memchr(bytes,0,size))return -1;
    struct parser p={bytes,size,0};unsigned seen=0;space(&p);if(p.at==size||p.bytes[p.at++]!='{')goto bad;
    for(;;){
        space(&p);char key[32];if(string(&p,key,sizeof key))goto bad;space(&p);if(p.at==size||p.bytes[p.at++]!=':')goto bad;space(&p);unsigned bit=0;
        if(!strcmp(key,"name"))bit=1;else if(!strcmp(key,"libraryGeneration"))bit=2;else if(!strcmp(key,"settingsRevision"))bit=4;else if(!strcmp(key,"sourceBinding"))bit=8;else goto bad;
        if(seen&bit)goto bad;seen|=bit;
        if(bit==1){if(string(&p,out->source,sizeof out->source))goto bad;}
        else if(bit==8){
            if(string(&p,out->source_binding,sizeof out->source_binding)||strlen(out->source_binding)!=74||memcmp(out->source_binding,"PPSA",4)||out->source_binding[9]!='_')goto bad;
            for(unsigned i=4;i<9;i++)if(out->source_binding[i]<'0'||out->source_binding[i]>'9')goto bad;
            if(strspn(out->source_binding+10,"0123456789abcdef")!=64)goto bad;
        }
        else if(bit==4){if(number(&p,&out->settings_revision))goto bad;}
        else{
            if(p.at==size||p.bytes[p.at]<'0'||p.bytes[p.at]>'9')goto bad;size_t start=p.at;uint64_t value=0;
            while(p.at<size&&p.bytes[p.at]>='0'&&p.bytes[p.at]<='9'){unsigned c=p.bytes[p.at++]-'0';if(value>(UINT64_C(9007199254740991)-c)/10)goto bad;value=value*10+c;}
            if(p.at-start>1&&p.bytes[start]=='0')goto bad;out->library_generation=value;
        }
        space(&p);if(p.at==size)goto bad;unsigned c=p.bytes[p.at++];if(c=='}')break;if(c!=',')goto bad;
    }
    space(&p);if(p.at!=size||(seen&7)!=7||!out->library_generation||!out->settings_revision||bw_manifest_validate_path(out->source,strlen(out->source)))goto bad;
    return 0;
bad:
    bw_native_sensitive_clear(out,sizeof *out);return -1;
}
