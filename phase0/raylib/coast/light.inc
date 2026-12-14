// Bake soft projected silhouettes into two tiny receiver textures. The sun and
// ground are fixed; no per-frame shadow pass, shader pack or texture files.
// The same actual island, building, railing and tree triangles cast both maps.
enum { MAP_W=576, MAP_H=360, SAMPLES=MAP_W*MAP_H };
static void cast_shadow(unsigned char *mask,const Mesh *m,float floor_y,bool overhead) {
    for (int i=0;i<m->triangleCount;i++) {
        Vector2 v[3];
        float highest=-10;
        for (int j=0;j<3;j++) {
            const float *p=m->vertices+9*i+j*3;
            float h=p[1]-floor_y;
            highest=fmaxf(highest,h);
            float x=p[0]+(overhead ? 0 : h*.62f),z=p[2]+(overhead ? 0 : h*.285f);
            v[j]=(Vector2){(x/24+.5f)*MAP_W,(z/15+.5f)*MAP_H};
        }
        if (highest<.078f) continue;
        const Vector2 a=v[0],u=Vector2Subtract(v[1],a),r=Vector2Subtract(v[2],a);
        const float det=u.x*r.y-u.y*r.x;
        if (fabsf(det)<.0001f) continue;
        int x0=(int)fmaxf(0,fminf(a.x,fminf(v[1].x,v[2].x)));
        int y0=(int)fmaxf(0,fminf(a.y,fminf(v[1].y,v[2].y)));
        int x1=(int)fminf(MAP_W-1,fmaxf(a.x,fmaxf(v[1].x,v[2].x)));
        int y1=(int)fminf(MAP_H-1,fmaxf(a.y,fmaxf(v[1].y,v[2].y)));
        for (int y=y0;y<=y1;y++) for (int x=x0;x<=x1;x++) {
            float dx=x+.5f-a.x,dy=y+.5f-a.y;
            float s=(dx*r.y-dy*r.x)/det,t=(dy*u.x-dx*u.y)/det;
            if (s>=0 && t>=0 && s+t<=1) mask[y*MAP_W+x]=255;
        }
    }
}
static void feather(unsigned char *mask,unsigned char *tmp,int radius) {
    // Separable box filters, clipped to the image. Two passes soften hard steps.
    for (int j=0;j<2;j++) {
        for (int y=0;y<MAP_H;y++) for (int x=0;x<MAP_W;x++) {
            int a=x<radius ? 0 : x-radius, z=x+radius<MAP_W ? x+radius : MAP_W-1;
            int value=0;
            for (int k=a;k<=z;k++) value+=mask[y*MAP_W+k];
            tmp[y*MAP_W+x]=(unsigned char)(value/(z-a+1));
        }
        for (int y=0;y<MAP_H;y++) for (int x=0;x<MAP_W;x++) {
            int a=y<radius ? 0 : y-radius, z=y+radius<MAP_H ? y+radius : MAP_H-1;
            int value=0;
            for (int k=a;k<=z;k++) value+=tmp[k*MAP_W+x];
            mask[y*MAP_W+x]=(unsigned char)(value/(z-a+1));
        }
    }
}
static float pool(float dx,float dz,float k) {
    float f=1-k*(dx*dx+dz*dz);
    return f>0 ? f*f : 0;
}
static bool bake_light(Coast *set,int which) {
    bool sea=which==WATERLINE;
    float level=sea ? -1.65f : .018f;
    unsigned char *sun=MemAlloc(SAMPLES*3);
    Color *light=MemAlloc(SAMPLES*sizeof(*light));
    if (!sun || !light) { MemFree(sun); MemFree(light); return false; }
    memset(sun,0,SAMPLES*3);
    unsigned char *ambient=sun+SAMPLES,*scratch=ambient+SAMPLES;
    for (int i=LAND;i<which;i++) {
        cast_shadow(sun,&set->part[i].mesh,level,false);
        cast_shadow(ambient,&set->part[i].mesh,level,true);
    }
    feather(sun,scratch,sea ? 4 : 2);
    feather(ambient,scratch,sea ? 6 : 4);
    for (int i=0;i<SAMPLES;i++) {
        float x=((i%MAP_W+.5f)/MAP_W-.5f)*24,z=((i/MAP_W+.5f)/MAP_H-.5f)*15;
        float shade=(.38f*sun[i]+.29f*ambient[i])/255;
        float warmth=0,brightness=1;
        if (sea) {
            // Broken, elongated glints rather than a flat single-colour plane.
            float wave=sinf(14*z+1.7f*sinf(3*x))+sinf(9*z+4*x)+sinf(1.41f*x+4*z);
            brightness=.937f+wave*.032f;
        } else {
            for (int s=-1;s<=1;s+=2) {
                float u=x-s*4.5f;
                warmth+=pool(u+1.342f,z-1.249f,.61f)+pool(u-1.82f,z+1.249f,.63f);
                warmth+=pool(u*.55f,z+1.693f,.53f);
                for (int k=-1;k<=1;k+=2) warmth+=pool(x-s*1.05f,z-k*1.10f,.65f);
            }
            brightness=.929f+.026f*sinf(2*x-3*z);
        }
        light[i]=(Color){(unsigned char)Clamp(255*(brightness-shade+.46f*warmth),0,255),
                         (unsigned char)Clamp(255*(brightness-.79f*shade+.082f*warmth),0,255),
                         (unsigned char)Clamp(255*(brightness-.45f*shade-.25f*warmth),0,255),255};
    }
    Texture2D *texture=&set->light[which-MEADOW];
    *texture=LoadTextureFromImage((Image){light,MAP_W,MAP_H,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
    MemFree(light); MemFree(sun);
    if (!texture->id) return false;
    SetTextureFilter(*texture,TEXTURE_FILTER_BILINEAR);
    return true;
}
// Actor contact shadows are translated with the current foot position. They are
// visual markers on the floor, not independently selectable world geometry.
static void footfall(Vector3 p,bool focused,double time) {
    float floor_y=ground(p.x,p.z+.06f,.1975f,.09f);
    float y=floor_y+.009f;
    for (int i=0;i<16;i++) {
        float a=2*PI*i/16,d=2*PI*(i+1)/16;
        DrawTriangle3D(V(p.x+.046f,y,p.z),oval(p.x+.046f,y,p.z,.337f,.254f,d),
                       oval(p.x+.046f,y,p.z,.337f,.254f,a),(Color){29,25,39,111});
    }
    if (focused) {
        float radius=.444f+.023f*sinf((float)time*3);
        y=ground(p.x,p.z,radius,radius)+.014f;
        for (int i=0;i<13;i++) {
            const Color c=i<3 || i>10 ? (Color){45,44,55,255} : (Color){255,233,142,255};
            DrawCircle3D(V(p.x,y,p.z),radius-.065f+i*.009f,V(1,0,0),90,c);
        }
    }
}
