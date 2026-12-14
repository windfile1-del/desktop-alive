// Site positions, stripe paints and all 17 switchable colors come from DAWP/1.
// No file names or executable resources are specified by the pack.
static const Pigment navy=0x29465a, brass=0xd8934c, cream=0xffe2ac, pane=0xffc56c;

static void flag(Pen *b,float x,float y,float z,float w,float h,Pigment c) {
    Vector3 a=V(x,y,z),q=V(x+w*.55f,y+.013f,z+.082f),r=V(x+w,y-.025f,z-.022f);
    quad(b,a,q,V(q.x,q.y-h,q.z),V(x,y-h,z),c);
    facet(b,q,r,V(q.x,q.y-h,q.z),c);
    facet(b,V(q.x,q.y-h,q.z),V(r.x,r.y-h,r.z),V(q.x+w*.24f,y-h*.53f,z),c);
}
// Starboard windows, portholes and life rings face +Z.
static void rondel(Pen *b,float x,float y,float z,float r,float inner,Pigment c,int n) {
    for (int i=0;i<n;i++) {
        float a=2*PI*i/n,d=2*PI*(i+1)/n;
        Vector3 p=V(x+r*cosf(a),y+r*sinf(a),z),q=V(x+r*cosf(d),y+r*sinf(d),z);
        if (inner<=0) facet(b,p,q,V(x,y,z),c);
        else quad(b,p,q,V(x+inner*cosf(d),y+inner*sinf(d),z),
                  V(x+inner*cosf(a),y+inner*sinf(a),z),c);
    }
}
static void rail(Pen *b,float x,float z,float y,float r,int n,float height,Pigment c) {
    for (int i=0;i<n;i++) {
        Vector3 p=oval(x,y,z,r,r,2*PI*i/n),q=oval(x,y+height,z,r,r,2*PI*(i+1)/n);
        Vector3 a=p; a.y=q.y;
        spar(b,p,a,.018f,4,c);
        spar(b,a,q,.022f,4,c);
    }
}
static void beacon(Pen *b,const WorldPiece *part) {
    const float x=part[0].pos.x,z=part[0].pos.z;
    const Pigment paint=pigment(part[4].ink[0]);
    const bool west=x<0;
    for (int i=0;i<9;i++) {
        Vector3 p=oval(x,-1.49f,z,.76f,.71f,2*PI*i/9);
        float r=.25f+.11f*variation(i+11);
        nugget(b,p.x,p.y,p.z,r,r*1.28f,r*.88f,i,0x738186);
    }
    ripple(b,x,-1.617f,z,1.13f,1.06f,-.36f,3.f,.054f,0x9ddcd1);
    lathe(b,x,z,-1.69f,-1.24f,.91f,.80f,12,0x495966);
    lathe(b,x,z,-1.24f,-1.02f,.78f,.79f,12,0xac9780);
    lathe(b,x,z,-1.02f,-.93f,.82f,.80f,12,0xdac39a);
    lathe(b,x,z,-.93f,-.72f,.66f,.6f,14,0x334b60);
    // Continually taper through the masonry courses.
    for (int i=0;i<4;i++) {
        float y=-.72f+.45f*i,r=.575f-.058f*i;
        lathe(b,x,z,y,y+.45f,r,r-.058f,16,i%2 ? paint : 0xffeccb);
    }
    for (int i=0;i<3;i++) {
        float y=-.42f+.55f*i,d=.54f-.074f*i;
        brick(b,x,y,z+d,.164f,.25f,.04f,navy);
        brick(b,x,y+.02f,z+d+.026f,.092f,.16f,.02f,INK(pane));
    }
    lathe(b,x,z,1.08f,1.21f,.38f,.66f,16,navy);
    lathe(b,x,z,1.21f,1.27f,.66f,.66f,16,brass);
    rail(b,x,z,1.27f,.612f,12,.24f,navy);
    lathe(b,x,z,1.27f,1.39f,.415f,.41f,12,navy);
    for (int state=0;state<2;state++) {
        b->target=ROAM_LIGHT+state;
        lathe(b,x,z,1.39f,1.86f,.348f,.348f,12,INK(pigment(part[8].ink[state])));
        float direction=west ? -1.f : 1.f;
        if (west) flag(b,x,2.49f,z,direction*.55f,.18f,INK(pigment(part[16].ink[state])));
        else flag(b,x+.33f,2.10f,z,direction*.47f,.17f,INK(pigment(part[16].ink[state])));
        for (int j=0;j<3;j++) {
            const WorldPiece *p=part+17+j;
            float a=x+(j%2 ? .08f : -.04f),d=p->pos.z,r=p->size.x*.43f;
            quad(b,V(a-r,-1.607f,d),V(a,-1.607f,d-.041f),V(a+r,-1.607f,d),
                 V(a,-1.607f,d+.041f),INK(pigment(p->ink[state])));
        }
    }
    b->target=LAND;
    for (int i=0;i<8;i++) {
        Vector3 p=oval(x,0,z,.36f,.36f,2*PI*i/8);
        lathe(b,p.x,p.z,1.38f,1.875f,.025f,.024f,5,navy);
    }
    lathe(b,x,z,1.85f,1.91f,.48f,.5f,12,0x543b39);
    lathe(b,x,z,1.91f,1.96f,.52f,.52f,12,brass);
    lathe(b,x,z,1.96f,2.13f,.49f,.23f,12,west ? 0x99503d : 0x378284);
    lathe(b,x,z,2.13f,2.25f,.23f,.05f,12,west ? 0xcc7346 : 0x41766c);
    lathe(b,x,z,2.25f,west ? 2.53f : 2.34f,.029f,.026f,6,brass);
    if (!west) lathe(b,x+.33f,z,1.91f,2.14f,.024f,.024f,6,brass);
}
static void hull(Pen *b,float x,float z,float lo,float hi,float bottom,float top,Pigment c) {
    // Curved stem, flared gunwale and squared stern. Width changes at each station.
    const float u[]={-1.50f,-1.36f,-.97f,.37f,.80f,1.19f,1.47f,1.66f};
    const float w[]={.29f,.50f,.59f,.61f,.56f,.43f,.22f,0};
    for (int i=1;i<LENGTH(u);i++) {
        float a=x+u[i-1]*top,d=x+u[i]*top;
        float p=hi+.046f*fmaxf(u[i-1],0),q=hi+.046f*fmaxf(u[i],0);
        for (int side=-1;side<=1;side+=2) {
            float s=side*w[i-1],t=side*w[i];
            quad(b,V(x+u[i-1]*bottom,lo+.046f*fmaxf(u[i-1],0),z+s*bottom),
                 V(x+u[i]*bottom,lo+.046f*fmaxf(u[i],0),z+t*bottom),V(d,q,z+t*top),V(a,p,z+s*top),c);
        }
        quad(b,V(a,p,z-w[i-1]*top),V(a,p,z+w[i-1]*top),V(d,q,z+w[i]*top),V(d,q,z-w[i]*top),c);
    }
    quad(b,V(x-1.5f*bottom,lo,z-.29f*bottom),V(x-1.5f*bottom,lo,z+.29f*bottom),
         V(x-1.5f*top,hi,z+.29f*top),V(x-1.5f*top,hi,z-.29f*top),c);
}
static void steamer(Pen *b,const WorldPiece *part) {
    float x=part->pos.x,z=part->pos.z;
    Pigment paint=pigment(part[1].ink[0]);
    for (int j=0;j<3;j++) {
        ripple(b,x-.45f*j,-1.619f,z,1.69f+.06f*j,.69f+.082f*j,.07f,2.11f-.4f*j,
               .066f-.009f*j,j ? 0x61afa8 : 0xb8e4cf);
    }
    for (int j=16;j<22;j++) {
        Vector3 p=part[j].pos;
        float r=part[j].size.x*.56f;
        quad(b,V(p.x-r,-1.613f,p.z),V(p.x,-1.613f,p.z-.046f),
             V(p.x+r,-1.613f,p.z),V(p.x,-1.613f,p.z+.065f),INK(pigment(part[j].ink[0])));
    }
    hull(b,x,z,-1.69f,-1.40f,.82f,.96f,navy);
    hull(b,x,z,-1.40f,-1.17f,.96f,1.f,paint);
    hull(b,x,z,-1.17f,-1.095f,1.f,1.015f,cream);
    hull(b,x,z,-1.095f,-1.045f,1.015f,1.018f,0xb37242);
    for (int i=0;i<6;i++) {
        float a=x-.94f+.30f*i;
        rondel(b,a,-1.29f,z+.607f,.064f,0,brass,10);
        rondel(b,a,-1.29f,z+.611f,.041f,0,navy,10);
    }
    bevel(b,x,-.765f,z,1.99f,.57f,.92f,.10f,cream);
    bevel(b,x,-.743f,z,2.01f,.33f,.935f,.10f,navy);
    for (int state=0;state<2;state++) {
        b->target=ROAM_LIGHT+state;
        for (int j=4;j<9;j++)
            brick(b,part[j].pos.x,-.74f,z+.474f,.247f,.232f,.03f,INK(pigment(part[j].ink[state])));
        brick(b,x+1.01f,-.74f,z,.022f,.228f,.64f,INK(pigment(part[9].ink[state])));
    }
    b->target=LAND;
    bevel(b,x,-.448f,z,2.16f,.103f,1.08f,.14f,navy);
    bevel(b,x,-.39f,z,2.09f,.039f,1.03f,.13f,brass);
    // Raised pilot house, flared funnel, brass steam whistle and short pennant.
    bevel(b,x+.573f,-.222f,z,.632f,.33f,.723f,.09f,cream);
    bevel(b,x+.573f,-.209f,z,.649f,.176f,.74f,.09f,0x427784);
    for (int k=-1;k<=1;k++) brick(b,x+.573f+k*.205f,-.208f,z+.374f,.04f,.20f,.03f,cream);
    bevel(b,x+.573f,-.024f,z,.802f,.091f,.83f,.1f,paint);
    float a=x-.39f;
    lathe(b,a,z,-.37f,-.23f,.305f,.243f,12,navy);
    lathe(b,a,z,-.23f,.08f,.199f,.19f,12,paint);
    lathe(b,a,z,.08f,.17f,.197f,.19f,12,cream);
    lathe(b,a,z,.17f,.28f,.219f,.224f,12,navy);
    lathe(b,a,z,.28f,.293f,.153f,.151f,12,0x152d40);
    lathe(b,x-.79f,z+.16f,-.37f,.072f,.06f,.048f,8,brass);
    lathe(b,x-.79f,z+.16f,.072f,.142f,.049f,.085f,8,brass);
    lathe(b,x+.61f,z,.02f,.50f,.027f,.021f,6,brass);
    flag(b,x+.61f,.47f,z,-.46f,.18f,INK(paint));
    for (int k=-1;k<=1;k+=2) {
        float u=x+k*1.26f,d=z+.32f;
        spar(b,V(u-.18f,-.85f,d+.10f*k),V(u+.18f,-.85f,d-.18f*k),.025f,5,cream);
        for (int i=-1;i<=1;i++)
            lathe(b,u+i*.17f,d-i*k*.13f,-1.08f,-.83f,.017f,.019f,5,cream);
    }
    rondel(b,x-.58f,-.936f,z+.55f,.158f,.082f,0xed7345,16);
    for (int i=-1;i<=1;i+=2) {
        brick(b,x-.58f+.125f*i,-.936f,z+.556f,.077f,.065f,.02f,cream);
        brick(b,x-.58f,-.936f+.125f*i,z+.556f,.064f,.075f,.02f,cream);
    }
}
static void buoy(Pen *b,const WorldPiece *part) {
    // Moored off the chart anchor so the buoy clears the east tower's cap
    // in silhouette. The short tether runs back to the original position.
    float x=part->pos.x+.89f,z=part->pos.z-.25f;
    spar(b,V(part->pos.x,-1.62f,part->pos.z),V(x,-1.4f,z),.023f,5,navy);
    ripple(b,x,-1.623f,z,.64f,.58f,-.7f,4.7f,.055f,0x89d2cb);
    lathe(b,x,z,-1.66f,-1.42f,.36f,.48f,12,pigment(part->ink[0]));
    lathe(b,x,z,-1.42f,-1.28f,.48f,.31f,12,cream);
    lathe(b,x,z,-1.28f,-.49f,.23f,.085f,8,brass);
    lathe(b,x,z,-.49f,-.42f,.21f,.21f,8,navy);
    for (int state=0;state<2;state++) {
        b->target=ROAM_LIGHT+state;
        lathe(b,x,z,-.42f,-.11f,.156f,.156f,8,INK(pigment(part[3].ink[state])));
    }
    b->target=LAND;
    lathe(b,x,z,-.11f,.04f,.225f,.04f,8,navy);
}
