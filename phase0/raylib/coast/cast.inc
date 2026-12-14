// Keep the old 0.60 x 0.44 clearance envelope, foot stride and ID colors.
// The cap crown and bevels share the resident's marker ink.
static void coat(Pen *b,int i) {
    const Pigment suits[]={0xba6342,0x985069,0x37798a};
    const Pigment c=suits[i],mark=pigment(signature[i]);
    bevel(b,0,-.203f,0,.447f,.222f,.278f,.056f,c);
    bevel(b,0,-.137f,0,.511f,.085f,.321f,.064f,mark);
    for (int k=-1;k<=1;k+=2) {
        brick(b,k*.145f,-.357f,.032f,.098f,.141f,.117f,navy);
        bevel(b,k*.235f,-.195f,.019f,.109f,.21f,.163f,.036f,tone(c,.87f));
        bevel(b,k*.233f,-.276f,.069f,.094f,.081f,.103f,.023f,cream);
    }
    brick(b,.026f,-.228f,.147f,.052f,.059f,.027f,brass);
    bevel(b,0,.104f,0,.586f,.41f,.378f,.073f,INK(mark));
    bevel(b,0,.084f,.161f,.479f,.276f,.087f,.042f,0xffdeab);
    for (int k=-1;k<=1;k+=2) {
        rondel(b,k*.105f,.107f,.211f,.037f,0,INK(0x332d3a),9);
        rondel(b,k*.159f,.041f,.209f,.029f,0,INK(0xee8f72),7);
    }
    brick(b,0,.038f,.216f,.068f,.021f,.013f,0x673737);
    if (i==0) {
        // Tinker's waxed visor with two brass-rimmed workshop goggles.
        bevel(b,0,.256f,0,.593f,.08f,.394f,.079f,0x8f5238);
        for (int k=-1;k<=1;k+=2) {
            rondel(b,k*.102f,.281f,.206f,.077f,0,brass,10);
            rondel(b,k*.102f,.281f,.208f,.055f,0,0x3e6172,10);
        }
    } else if (i==1) {
        // A beret, spectacles and a leather document pouch.
        for (int k=-1;k<=1;k+=2)
            rondel(b,k*.104f,.104f,.217f,.075f,.059f,navy,12);
        bevel(b,0,.269f,0,.591f,.052f,.39f,.081f,c);
        lathe(b,-.065f,0,.309f,.405f,.065f,.04f,7,0xa04a56);
        brick(b,-.148f,-.238f,.169f,.165f,.131f,.053f,0x763e2d);
    } else {
        // Sailor collar and a tiny anchor badge.
        bevel(b,0,.263f,0,.589f,.054f,.391f,.068f,navy);
        bevel(b,0,.316f,0,.556f,.054f,.369f,.075f,0xffedc7);
        rondel(b,0,.271f,.202f,.058f,0,brass,8);
        brick(b,0,-.191f,.161f,.083f,.126f,.047f,0xca5148);
    }
}

static void model_coast(Pen *b,const WorldPack *w) {
    b->target=LAND;
    inlet(b,pigment(w->palette[WP_WATER]));
    for (int s=-1;s<=1;s+=2) {
        float x=s*4.5f;
        Pigment turf=pigment(w->palette[s<0 ? WP_WEST : WP_EAST]);
        shore(b,s,turf);
        b->target=MEADOW;
        if (s>0) court(b,3.69f,.062f,3.562f,1.03f,.61f,2,2,0xb58e69,28);
        court(b,x,path_top,0,7.33f,1.76f,11,4,0xc5996d,47*s);
        court(b,x,pad_top,2.4f,4,1.73f,7,3,0xb38a66,36*s);
        compass(b,x);
        b->target=LAND;
        gardens(b,s);
    }
    crossings(b);
    quay(b);
    workshop(b,house_pos[0].x,house_pos[0].z);
    archive(b,house_pos[1].x,house_pos[1].z);
    mill(b);
    beacon(b,w->pieces);
    steamer(b,w->pieces+20);
    beacon(b,w->pieces+42);
    buoy(b,w->pieces+62);
    for (int i=0;i<VILLAGERS;i++) { b->target=ACTOR+i; coat(b,i); }
    b->target=SHOE;
    bevel(b,0,0,0,.105f,.16f,.18f,.026f,0x303943);
}
// This is an optional host skin for one known layout. Don't infer landmarks
// from arbitrary box groups. Fingerprint centimetres and signal membership
// (not palette) after full DAWP validation. This is not an integrity check.
static bool coastal_layout(const WorldPack *w) {
    if (w->count!=67 || w->signals!=17) return false;
    uint32_t hash=2166136261u;
    for (int i=0;i<w->count;i++) {
        Vector3 p=w->pieces[i].pos,d=w->pieces[i].size;
        float fields[]={p.x,p.y,p.z,d.x,d.y,d.z};
        for (int j=0;j<6;j++) hash=(hash^(uint32_t)lroundf(fields[j]*100))*16777619u;
        const Color *ink=w->pieces[i].ink;
        hash=(hash^(pigment(ink[0])!=pigment(ink[1])))*16777619u;
    }
    return hash==0x72108a46u;
}
static void drop_coast(Coast *set) {
    for (int i=0;i<PARTS;i++) {
        const Cast *c=&set->part[i];
        MemFree(c->bounds);
        if (set->uploaded) UnloadMesh(c->mesh);
        else {
            MemFree(c->mesh.vertices); MemFree(c->mesh.texcoords); MemFree(c->mesh.colors);
        }
    }
    if (set->uploaded) {
        for (int j=0;j<2;j++) if (set->light[j].id) UnloadTexture(set->light[j]);
        UnloadMaterial(set->material);
    }
}
static bool cast_coast(Coast *set,const WorldPack *w) {
    Pen b={.set=set};
    model_coast(&b,w);
    int triangles=0;
    size_t cpu=0,vertices=0;
    for (int i=0;i<PARTS;i++) {
        Cast *p=&set->part[i];
        triangles+=p->capacity;
        if (p->capacity<=0 || triangles>MAX_TRIANGLES) return false;
        const unsigned count=(unsigned)p->capacity*3;
        const unsigned groups=(unsigned)(p->capacity+BATCH-1)/BATCH;
        p->bounds=MemAlloc(groups*sizeof(*p->bounds));
        p->mesh.vertices=MemAlloc(count*3*sizeof(float));
        p->mesh.colors=MemAlloc(count*4);
        if (!p->bounds || !p->mesh.vertices || !p->mesh.colors) return false;
        vertices+=count*(3*sizeof(float)+4);
        cpu+=groups*sizeof(*p->bounds);
    }
    b.fill=true;
    model_coast(&b,w);
    for (int i=0;i<PARTS;i++)
        if (set->part[i].mesh.triangleCount!=set->part[i].capacity) return false;
    printf("COAST_MESH triangles=%d static=%d cpu_bytes=%zu vertex_buffer_bytes=%zu light_bytes=%zu limit=%d\n",
           triangles,set->part[LAND].capacity+set->part[MEADOW].capacity+set->part[WATERLINE].capacity,
           vertices+cpu,vertices+triangles*3*2*sizeof(float),2*SAMPLES*sizeof(Color),MAX_TRIANGLES);
    return !b.failed;
}
static bool upload_coast(Coast *set) {
    set->material=LoadMaterialDefault();
    set->uploaded=true;
    if (!bake_light(set,MEADOW) || !bake_light(set,WATERLINE)) return false;
    for (int i=0;i<PARTS;i++) {
        Mesh *m=&set->part[i].mesh;
        // The default shader samples a white texel. Raylib always enables
        // texture coordinates on upload; initialize them instead of using
        // undefined GPU data. CPU picking needs only positions afterwards.
        unsigned bytes=(unsigned)m->vertexCount*2*sizeof(float);
        m->texcoords=MemAlloc(bytes);
        if (!m->texcoords) return false;
        memset(m->texcoords,0,bytes);
        if (i==MEADOW || i==WATERLINE) for (int j=0;j<m->vertexCount;j++) {
            m->texcoords[j*2]=m->vertices[j*3]/24+.5f;
            m->texcoords[j*2+1]=m->vertices[j*3+2]/15+.5f;
        }
        UploadMesh(m,false);
        if (!m->vboId || !m->vboId[0]) return false;
        MemFree(m->texcoords); m->texcoords=NULL;
    }
    return true;
}
static Vector3 coast_vertex(const float *p) { return V(p[0],p[1],p[2]); }
static void instance(Probe *probe,const Coast *set,int which,Vector3 pos) {
    const Cast *c=&set->part[which];
    if (!probe) {
        MaterialMap *diffuse=&set->material.maps[MATERIAL_MAP_DIFFUSE];
        const Texture2D white=diffuse->texture;
        if (which==MEADOW || which==WATERLINE) diffuse->texture=set->light[which-MEADOW];
        DrawMesh(c->mesh,set->material,MatrixTranslate(pos.x,pos.y,pos.z));
        diffuse->texture=white;
        return;
    }
    Ray ray=probe->ray;
    ray.position=Vector3Subtract(ray.position,pos);
    const int count=c->mesh.triangleCount;
    for (int i=0;i<count;i+=BATCH) {
        if (!GetRayCollisionBox(ray,c->bounds[i/BATCH]).hit) continue;
        for (int j=i;j<i+BATCH && j<count;j++) {
            const float *v=c->mesh.vertices+9*j;
            probe_depth(probe,GetRayCollisionTriangle(ray,coast_vertex(v),coast_vertex(v+3),coast_vertex(v+6)));
        }
    }
}
static void coast_actor(Probe *probe,const Coast *set,Vector3 p,int id,double shown) {
    float stride=.045f*sinf((float)shown*8+id);
    instance(probe,set,ACTOR+id,V(p.x,p.y+.5f*fabsf(stride),p.z));
    for (int k=-1;k<=1;k+=2)
        instance(probe,set,SHOE,V(p.x+.145f*k,p.y-.455f+fmaxf(0,-k*stride),p.z+.06f));
}
static void coast_world(Probe *probe,const Coast *set,bool recalled) {
    instance(probe,set,WATERLINE,V(0,0,0));
    instance(probe,set,MEADOW,V(0,0,0));
    instance(probe,set,LAND,V(0,0,0));
    instance(probe,set,ROAM_LIGHT+recalled,V(0,0,0));
}

#undef V
#undef INK
#undef LENGTH
