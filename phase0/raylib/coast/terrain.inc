// The sea, cut basalt shores and cobbled courtyards share the original walking
// heights. Only the perimeter changes shape; the bridge still joins level paths.
static void inlet(Pen *b,Pigment water) {
    b->target=WATERLINE;
    const Pigment deep=blend_ink(water,0x163759,.48f), surf=blend_ink(water,0x74c7be,.24f);
    const Vector2 rim[]={
        {-11.5f,-5.7f},{-11.22f,-6.52f},{-10.32f,-7},{10.3f,-7},
        {11.12f,-6.65f},{11.5f,-5.68f},{11.5f,5.7f},{11.22f,6.53f},
        {10.34f,7},{-10.32f,7},{-11.12f,6.65f},{-11.5f,5.7f}
    };
    for (int i=0;i<LENGTH(rim);i++) {
        Vector2 l=rim[i],r=rim[(i+1)%LENGTH(rim)];
        Vector3 p=V(l.x,-1.65f,l.y),q=V(r.x,-1.65f,r.y);
        Vector3 a=V(.997f*l.x,-2,.995f*l.y),d=V(.997f*r.x,-2,.995f*r.y);
        panel(b,p,q,V(0,-1.65f,0),deep,deep,surf);
        panel(b,p,q,a,0x448e98,0x448e98,0x182f4d);
        panel(b,a,d,q,0x182f4d,0x182f4d,0x448e98);
        quad(b,a,d,V(d.x-.04f,-2.08f,d.z-.025f),V(a.x-.04f,-2.08f,a.z-.025f),0xc39151);
    }
    // Staggered flecks aligned to the cross-shore breeze.
    for (int i=1;i<220;i++) {
        float x=-10.8f+21.6f*variation(i*19),z=-6.75f+13.5f*variation(i*53);
        if (fabsf(z)<4.1f && fabsf(x)<8.3f) continue;
        if (fabsf(x)>9.9f && fabsf(z)>5.9f) continue;
        float w=.095f+.44f*variation(i*37);
        Pigment ink=blend_ink(deep,0x92e6d2,.08f+.47f*variation(i*51));
        quad(b,V(x-w,-1.646f,z),V(x,-1.646f,z-.037f),V(x+w,-1.646f,z+.015f),
             V(x,-1.646f,z+.04f),INK(ink));
    }
    b->target=LAND;
}
// A hewn stone, seed pod or tree crown. An offset equator breaks regularity.
static void nugget(Pen *b,float x,float y,float z,float rx,float ry,float rz,int seed,Pigment c) {
    Vector3 p[7],q[7];
    for (int i=0;i<7;i++) {
        float a=2*PI*i/7+seed*.7f;
        float r=.81f+.23f*variation(seed*53+i);
        p[i]=oval(x,y-ry*.24f,z,rx*r,rz*r,a);
        q[i]=oval(x+.06f*rx,y+ry*(.42f+.32f*variation(i-seed)),z,rx*r*.74f,rz*r*.74f,a+.32f);
    }
    for (int i=0;i<7;i++) {
        int j=(i+1)%7;
        facet(b,V(x,y-ry,z),p[i],p[j],tone(c,.68f));
        quad(b,p[i],p[j],q[j],q[i],tone(c,.89f+.15f*variation(seed+i)));
        facet(b,q[i],q[j],V(x-rx*.15f,y+ry,z),tone(c,1.13f));
    }
}
static void shore(Pen *b,int side,Pigment turf) {
    const Vector2 profile[]={
        {.60f,-1.06f},{1.13f,-1.84f},{.98f,-2.75f},{1.58f,-3.76f},
        {2.79f,-4.38f},{4.92f,-4.26f},{6.46f,-4.61f},{7.52f,-4.13f},
        {8.36f,-3.17f},{8.17f,-1.82f},{8.59f,-.73f},{8.42f,.78f},
        {8.15f,1.36f},{8.35f,2.49f},{7.64f,3.58f},{6.32f,4.18f},
        {4.85f,3.95f},{3.29f,4.18f},{2.28f,3.86f},{1.87f,3.29f},
        {1.37f,2.96f},{1.16f,1.96f},{.62f,1.01f}
    };
    enum { N=sizeof(profile)/sizeof(*profile) };
    Vector3 levels[6][N];
    const float x=4.5f*side;
    for (int i=0;i<N;i++) {
        const float u=profile[i].x*side,v=profile[i].y;
        const float s=variation(57*i+side);
        const float r=(i==0 || i==N-1) ? 0 : s-.5f;
        float dx=u-x, dz=v;
        levels[0][i]=V(u+.22f*r,island_top,v+.38f*r);
        levels[1][i]=V(u+dx*.013f,-.11f-.08f*s,v+dz*.01f);
        levels[2][i]=V(u-dx*.024f,-.27f-.23f*s,v-dz*.03f);
        levels[3][i]=V(u+dx*r*.13f,-.75f-.36f*s,v+dz*r*.11f);
        levels[4][i]=V(u+dx*(.03f+.09f*s),-1.68f,v+dz*(.01f+.06f*s));
        levels[5][i]=V(u+dx*(.12f+.09f*s),-1.637f,v+dz*(.12f+.06f*s));
    }
    const Pigment rim=tone(turf,1.13f), shadow=blend_ink(turf,0x173940,.31f);
    for (int i=0;i<N;i++) {
        int j=(i+1)%N,seed=side*175+i*29;
        Pigment basalt=blend_ink(0x525465,0xb59579,.85f*variation(seed));
        Vector3 a=levels[0][i],d=levels[0][j];
        b->target=MEADOW;
        panel(b,a,d,V(x,island_top,0),turf,turf,shadow);
        b->target=LAND;
        quad(b,a,d,levels[1][j],levels[1][i],tone(rim,.96f+.24f*variation(seed+9)));
        quad(b,levels[1][i],levels[1][j],levels[2][j],levels[2][i],0x605845);
        facet(b,levels[2][i],levels[2][j],levels[3][j],basalt);
        facet(b,levels[2][i],levels[3][j],levels[3][i],tone(basalt,.82f));
        quad(b,levels[3][i],levels[3][j],levels[4][j],levels[4][i],blend_ink(basalt,0x20435b,.5f));
        Vector3 l=levels[4][i],m=levels[4][j],n=levels[5][j],p=levels[5][i];
        l.y=m.y=-1.638f;
        b->target=WATERLINE;
        panel(b,l,m,n,0x1c445a,0x1c445a,0x468f8f);
        panel(b,l,n,p,0x1c445a,0x468f8f,0x468f8f);
        b->target=LAND;
        if (i>1 && i<N-2 && (i%3 || side<0)) {
            const float size=.21f+.31f*variation(seed+17);
            nugget(b,l.x,-1.46f,l.z,size,size*1.4f,size*.85f,seed,tone(basalt,.90f));
            ripple(b,l.x,-1.624f,l.z,size+.13f,size+.1f,.17f,2.28f,.052f,0x97d7c9);
        }
    }
}
static void court(Pen *b,float x,float y,float z,float w,float d,int nx,int nz,
                  Pigment base,int seed) {
    bevel(b,x,y-.045f,z,w,.08f,d,.15f,0x726051);
    for (int j=0;j<nz;j++) {
        float dz=d/nz,dx=w/nx;
        const float shift=(j%2)*.5f;
        for (int k=0;k<nx+(j%2);k++) {
            float u=fmaxf(0,(k-shift)*dx),v=fminf(w,(k+1-shift)*dx);
            Pigment stone=tone(base,.87f+.20f*variation(k+seed+j*19));
            float l=x-w*.5f+u+.012f,r=x-w*.5f+v-.012f;
            float f=z-d*.5f+j*dz+.012f,g=f+dz-.024f;
            if (k==0) l+=.045f;
            if (k==nx+(j%2)-1) r-=.045f;
            quad(b,V(l,y,f),V(r,y,f),V(r,y,g),V(l,y,g),INK(stone));
        }
    }
}
static void compass(Pen *b,float x) {
    float y=pad_top+.002f;
    wash(b,x,y,2.4f,.69f,.69f,0x356360,0x4b7467);
    ripple(b,x,y+.001f,2.4f,.62f,.62f,0,2*PI,.043f,0xe1bc77);
    for (int j=0;j<8;j++) {
        float a=PI*j*.25f;
        float r=j%2 ? .34f : .54f;
        Vector3 top=oval(x,y+.003f,2.4f,r,r,a),o=V(x,y+.003f,2.4f);
        facet(b,top,oval(x,o.y,2.4f,.135f,.135f,a+.72f),o,INK(0xffdfa0));
        facet(b,top,oval(x,o.y,2.4f,.135f,.135f,a-.72f),o,INK(0xbf905e));
    }
}
static void crossings(Pen *b) {
    // Curved laminated stringers under the walkable flat deck; existing
    // board centres, rail height and lane travel stay authoritative.
    for (int side=-1;side<=1;side+=2) {
        float z=side*1.105f;
        for (int i=0;i<10;i++) {
            float a=(float)i/10,p=a+.1f;
            float h=-1.17f+1.20f*sqrtf(1-powf(2*a-1,2));
            float k=-1.17f+1.20f*sqrtf(fmaxf(0,1-powf(2*p-1,2)));
            float u=-1.10f+2.2f*a,v=-1.10f+2.2f*p;
            quad(b,V(u,.113f,z),V(v,.113f,z),V(v,k,z),V(u,h,z),0x69463c);
            spar(b,V(u,h,z+.015f),V(v,k,z+.015f),.075f,5,0xcb8250);
        }
        for (int j=0;j<4;j++) {
            float x=-1.05f+.70f*j;
            lathe(b,x,z,.12f,.625f,.075f,.065f,8,0x72463d);
            lathe(b,x,z,.56f,.675f,.088f,.082f,8,0xd79956);
            if (j==0 || j==3) {
                lathe(b,x,z,.675f,.83f,.072f,.094f,8,INK(0xffce74));
                lathe(b,x,z,.83f,.94f,.128f,.02f,8,0x365463);
            }
        }
        brick(b,0,.55f,z,2.26f,.072f,.085f,0xa95d3e);
        brick(b,0,.59f,z,2.25f,.023f,.083f,0xe0a55f);
        for (int i=0;i<3;i++) {
            float x=-1.05f+i*.70f;
            spar(b,V(x,.289f,z),V(x+.70f,.52f,z),.02f,4,0xc38650);
            spar(b,V(x,.52f,z),V(x+.70f,.289f,z),.02f,4,0xc38650);
        }
    }
    for (int i=0;i<PLANKS;i++) {
        float x=bridge_start+board_stride*i;
        brick(b,x,bridge_top-.076f,0,board_width,.152f,2.28f,i%2 ? 0xba764d : 0xc98958);
        for (int k=-1;k<=1;k+=2) {
            float z=k*.958f;
            lathe(b,x,z,bridge_top,bridge_top+.004f,.022f,.022f,5,0x654337);
        }
    }
}
