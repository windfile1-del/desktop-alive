// DAWP/1 is data, not an engine resource. Parse the whole file before InitWindow.
// No arbitrary filenames, model imports, or native/script callbacks.
enum { WP_SKY, WP_HORIZON, WP_WATER, WP_WEST, WP_EAST, WP_COLORS, WP_LIMIT=96 };
typedef struct { Vector3 pos,size; Color ink[2]; } WorldPiece;
typedef struct {
    char title[19];
    Color palette[WP_COLORS];
    WorldPiece pieces[WP_LIMIT];
    int count,signals;
} WorldPack;

static bool world_ink(const char *s,Color *out) {
    if (strlen(s)!=6 || strspn(s,"0123456789ABCDEF")!=6) return false;
    *out=GetColor(((unsigned)strtoul(s,NULL,16)<<8)|255u);
    return true;
}
static bool world_piece(const char **fields,WorldPiece *out) {
    int cm[6];
    for (int i=0;i<6;i++) {
        const char *raw=fields[i],*digits=raw+(*raw=='-');
        const size_t n=strlen(digits);
        if (!n || n>4 || (digits[0]=='0' && (n>1 || digits!=raw)) ||
            strspn(digits,"0123456789")!=n) return false;
        cm[i]=atoi(raw);
        if (i>=3 && (cm[i]<1 || cm[i]>300)) return false;
    }
    // Doubled centimetres include the full half-extent. Decorations cannot
    // intersect the islands, bridge, tower, or home and patrol lanes.
    const int x=2*abs(cm[0]),y=2*cm[1],z=2*abs(cm[2]),w=cm[3],h=cm[4],d=cm[5];
    const bool side=x-w>=1760;
    const bool channel=z-d>=930 && (cm[2]>0 || x-w>=200);
    if ((!side && !channel) || x+w>2240 || z+d>1360 || y-h< -350 ||
        y+h>(side || cm[2]<0 ? 510 : 110)) return false;
    out->pos=(Vector3){cm[0]/100.f,cm[1]/100.f,cm[2]/100.f};
    out->size=(Vector3){w/100.f,h/100.f,d/100.f};
    return world_ink(fields[6],&out->ink[0]) && world_ink(fields[7],&out->ink[1]);
}
static bool world_rows(FILE *f,const char *id,WorldPack *pack) {
    Row r;
    const char **v=r.field;
    const char *letters="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    if (!row(f,&r,5) || strcmp(v[0],"DAWP") || strcmp(v[1],"1") || strcmp(v[2],id) ||
        !v[3][0] || !strchr(letters,v[3][0]) || strlen(v[3])>=sizeof pack->title ||
        strspn(v[3],"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ")!=strlen(v[3]) ||
        !natural(v[4],&pack->count) || pack->count<1 || pack->count>WP_LIMIT) return false;
    memcpy(pack->title,v[3],strlen(v[3])+1);
    if (!row(f,&r,WP_COLORS+1) || strcmp(v[0],"paint")) return false;
    for (int i=0;i<WP_COLORS;i++) if (!world_ink(v[i+1],&pack->palette[i])) return false;
    for (int i=0;i<pack->count;i++) {
        if (!row(f,&r,8) || !world_piece(v,&pack->pieces[i])) return false;
        if (strcmp(v[6],v[7])!=0) pack->signals++;
    }
    return pack->signals>0;
}
static bool read_world(WorldPack *pack,const char *dir,const char *id) {
    if (*id<'a' || *id>'z' || strlen(id)>24 ||
        strspn(id,"abcdefghijklmnopqrstuvwxyz0123456789-")!=strlen(id)) return false;
    char path[1024];
    const int n=snprintf(path,sizeof path,"%s/worlds/wp_%s.daw",dir,id);
    if (n<0 || (size_t)n>=sizeof path) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    const bool valid=world_rows(f,id,pack);
    return end_table(f) && valid;
}
