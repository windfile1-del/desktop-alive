// Two readable landmarks: a cooper's workshop beneath a tiled gable and a
// chart archive with a copper reading rotunda. Doors clear all three residents.
static void aperture(Pen *b,float x,float y,float z,float w,float h) {
    brick(b,x,y,z,w+.095f,h+.102f,.07f,0x673e37);
    brick(b,x,y,z+.038f,w,h,.035f,INK(pane));
    brick(b,x,y,z+.073f,.044f,h,.03f,0x865331);
    brick(b,x,y+.061f,z+.073f,w,.043f,.03f,0x865331);
    brick(b,x,y-h*.5f-.044f,z+.052f,w+.185f,.072f,.158f,cream);
}
static void porch(Pen *b,float x,float z,Pigment c) {
    brick(b,x,.65f,z,.908f,1.14f,.096f,0x4d373a);
    brick(b,x,.64f,z+.054f,.772f,1.09f,.064f,c);
    for (int i=-1;i<=1;i++) {
        brick(b,x+i*.25f,.85f,z+.089f,.181f,.36f,.028f,INK(pane));
        brick(b,x+i*.25f,.398f,z+.089f,.196f,.31f,.02f,tone(c,.75f));
    }
    for (int i=-1;i<=1;i+=2) brick(b,x+.47f*i,.684f,z+.072f,.097f,1.26f,.097f,cream);
    brick(b,x,1.256f,z+.071f,1.09f,.113f,.124f,cream);
    brick(b,x+.31f,.585f,z+.109f,.078f,.082f,.045f,brass);
    brick(b,x,.059f,z+.295f,1.37f,.11f,.574f,0x887568);
    brick(b,x,.14f,z+.197f,1.21f,.11f,.397f,0xd5ad7e);
}
static void workshop(Pen *b,float x,float z) {
    const float f=z+.993f;
    const Pigment timber=0x8f5039,roof=0x9e4433;
    bevel(b,x,.17f,z,3.06f,.34f,2.025f,.11f,0x645959);
    brick(b,x,.983f,z,2.94f,1.414f,1.962f,0xffca86);
    for (int i=-1;i<=1;i+=2) {
        brick(b,x+i*1.425f,.977f,f,.129f,1.43f,.105f,timber);
        aperture(b,x+i*.928f,.889f,f+.032f,.48f,.623f);
        for (int j=-1;j<=1;j+=2) {
            brick(b,x+i*.928f+j*.344f,.902f,f+.086f,.119f,.69f,.063f,0x427679);
            brick(b,x+1.484f,.92f,z+j*.43f,.084f,.719f,.56f,timber);
            brick(b,x+1.534f,.92f,z+j*.43f,.03f,.582f,.445f,INK(0xffb555));
            brick(b,x+1.556f,.92f,z+j*.43f,.024f,.592f,.043f,timber);
            brick(b,x+1.556f,.938f,z+j*.43f,.024f,.047f,.481f,timber);
        }
    }
    brick(b,x,1.555f,f+.02f,2.98f,.124f,.095f,timber);
    porch(b,x,f+.05f,0x376364);
    // Triangular half-timber, brass wheel sign and broad canvas awning.
    facet(b,V(x-1.53f,1.596f,f),V(x+1.53f,1.596f,f),V(x,2.782f,f),0xffc77c);
    for (int i=-1;i<=1;i+=2) {
        spar(b,V(x+i*1.49f,1.625f,f+.035f),V(x,2.712f,f+.035f),.077f,4,timber);
        spar(b,V(x+i*.887f,1.586f,f+.07f),V(x+i*.51f,2.22f,f+.07f),.05f,4,timber);
        spar(b,V(x+i*.612f,.99f,f+.097f),V(x+i*.612f,1.25f,f+.591f),.033f,5,brass);
    }
    rondel(b,x,2.029f,f+.06f,.339f,0,navy,20);
    rondel(b,x,2.029f,f+.073f,.279f,.174f,brass,18);
    rondel(b,x,2.029f,f+.079f,.077f,0,cream,10);
    for (int i=0;i<8;i++) {
        float a=2*PI*i/8;
        spar(b,V(x,2.029f,f+.077f),V(x+.326f*cosf(a),2.029f+.326f*sinf(a),f+.077f),.027f,4,brass);
    }
    for (int i=0;i<7;i++) {
        float l=x-.745f+i*.213f,r=l+.214f;
        Pigment c=i%2 ? 0xffdfaa : 0x2f7472;
        quad(b,V(l,1.51f,f+.08f),V(r,1.51f,f+.08f),V(r,1.27f,f+.611f),V(l,1.27f,f+.611f),c);
        brick(b,(l+r)/2,1.205f,f+.611f,.212f,.13f,.036f,c);
    }
    // Overlapping roof courses, broad enough for the downsized view.
    for (int sign=-1;sign<=1;sign+=2) {
        const float l=z-1.198f,r=z+1.204f;
        for (int i=0;i<6;i++) {
            float u=i*.296f,v=u+.296f,d=x+sign*u,e=x+sign*v;
            float y=2.832f-.714f*u,h=2.864f-.714f*v;
            Pigment tile=blend_ink(roof,0xff9f55,.26f+.10f*variation(i+4));
            quad(b,V(d,y,l),V(e,h,l),V(e,h,r),V(d,y,r),tile);
            quad(b,V(e,h-.049f,l),V(e,h,l),V(e,h,r),V(e,h-.049f,r),roof);
            for (int j=0;j<5;j++) {
                float t=l+.201f+(j+.45f*(i%2))*.461f;
                quad(b,V(d,y+.006f,t),V(e,h+.006f,t),V(e,h+.006f,t+.039f),V(d,y+.006f,t+.039f),roof);
            }
        }
        spar(b,V(x,2.836f,r),V(x+sign*1.788f,1.551f,r),.081f,6,0x733d34);
        spar(b,V(x,2.878f,r+.042f),V(x+sign*1.77f,1.604f,r+.042f),.037f,5,0xffb666);
    }
    spar(b,V(x,2.844f,z-1.284f),V(x,2.844f,z+1.288f),.103f,8,roof);
    brick(b,x+.821f,2.633f,z-.476f,.383f,1.243f,.411f,0xb85a3d);
    for (int j=0;j<3;j++) brick(b,x+.821f,2.685f+j*.142f,z-.476f,.394f,.029f,.419f,0xe5965d);
    brick(b,x+.821f,3.23f,z-.476f,.498f,.165f,.518f,0x774b43);
    brick(b,x+.821f,3.318f,z-.476f,.274f,.025f,.283f,0x39323b);
}
static void archive(Pen *b,float x,float z) {
    const Pigment jade=0x417d7f,plaster=0xf4ce94;
    const float f=z+1.06f;
    bevel(b,x,.19f,z,3.245f,.38f,2.21f,.181f,0x766761);
    bevel(b,x,1.054f,z,3.112f,1.469f,2.08f,.144f,plaster);
    for (int i=-1;i<=1;i+=2) {
        float u=x+i*1.034f;
        aperture(b,u,.858f,f,.477f,.714f);
        rondel(b,u,1.204f,f+.041f,.283f,0,0x674735,14);
        rondel(b,u,1.204f,f+.05f,.225f,0,INK(pane),14);
        brick(b,u,1.189f,f+.088f,.553f,.048f,.06f,navy);
        brick(b,u,1.278f,f+.084f,.046f,.261f,.066f,navy);
        brick(b,x+i*1.397f,1.004f,f,.164f,1.491f,.164f,cream);
    }
    porch(b,x,f,0x455b68);
    bevel(b,x,1.38f,f+.23f,1.46f,.122f,.65f,.087f,jade);
    for (int j=-1;j<=1;j+=2) {
        float u=x+j*.614f;
        lathe(b,u,f+.42f,.133f,1.342f,.067f,.058f,8,cream);
        lathe(b,u,f+.42f,.113f,.25f,.092f,.093f,8,brass);
    }
    bevel(b,x,1.752f,z,3.513f,.186f,2.424f,.165f,navy);
    // A hipped seam roof and skylights, perpendicular to the workshop ridge.
    for (int k=-1;k<=1;k+=2) {
        float a=z+k*1.236f;
        quad(b,V(x-1.8f,1.84f,a),V(x+1.8f,1.84f,a),
             V(x+1.095f,2.552f,z),V(x-1.095f,2.552f,z),jade);
        facet(b,V(x+1.8f*k,1.84f,z-1.236f),V(x+1.8f*k,1.84f,z+1.236f),V(x+1.095f*k,2.552f,z),jade);
        for (int i=-3;i<=3;i++)
            spar(b,V(x+i*.352f,1.855f,a),V(x+i*.337f,2.57f,z),.025f,4,0x7ea092);
        for (int i=-1;i<=1;i+=2)
            spar(b,V(x+i*1.8f,1.86f,a),V(x+i*1.095f,2.57f,z),.055f,5,0x8ab298);
    }
    spar(b,V(x-1.23f,2.573f,z),V(x+1.23f,2.573f,z),.066f,8,brass);
    // Reading rotunda with coloured glass and a ribbed copper dome.
    float u=x+1.353f,v=z-.234f;
    lathe(b,u,v,0,.381f,.872f,.857f,12,0x766863);
    lathe(b,u,v,.38f,1.561f,.786f,.786f,12,cream);
    lathe(b,u,v,.602f,1.388f,.796f,.796f,12,INK(0xffb558));
    for (int j=0;j<12;j++) {
        Vector3 p=oval(u,0,v,.801f,.801f,2*PI*j/12);
        lathe(b,p.x,p.z,.51f,1.503f,.053f,.053f,6,navy);
    }
    lathe(b,u,v,1.06f,1.12f,.823f,.823f,12,navy);
    lathe(b,u,v,1.56f,1.802f,.864f,.888f,12,jade);
    lathe(b,u,v,1.802f,2.236f,.777f,.777f,12,0xf0c18c);
    lathe(b,u,v,2.234f,2.332f,.93f,.94f,16,brass);
    const float radii[]={.908f,.855f,.716f,.507f,.272f,.087f};
    const float heights[]={2.33f,2.641f,2.909f,3.113f,3.233f,3.267f};
    for (int i=1;i<LENGTH(radii);i++) {
        float h=heights[i-1],t=heights[i],r=radii[i-1],s=radii[i];
        lathe(b,u,v,h,t,r,s,16,0x3e8992);
        for (int j=0;j<8;j++)
            spar(b,oval(u,h,v,r+.012f,r+.012f,PI*j/4),oval(u,t,v,s+.012f,s+.012f,PI*j/4),
                 .028f,4,0xacc39e);
    }
    lathe(b,u,v,3.239f,3.439f,.116f,.078f,8,brass);
    lathe(b,u,v,3.435f,3.782f,.07f,0,8,0xffce75);
}
static void mill(Pen *b) {
    // The original lone grey column becomes a mill grounded on a skerry.
    float z=-4.969f;
    for (int i=0;i<8;i++) {
        Vector3 p=oval(0,-1.04f,z,.671f,.57f,i*PI/4);
        nugget(b,p.x,p.y,p.z,.548f,.973f,.519f,i+17,0x80756b);
    }
    lathe(b,0,z,-1.649f,-.157f,.961f,.766f,12,0x786761);
    lathe(b,0,z,-.165f,.02f,.922f,.911f,12,0x878951);
    lathe(b,0,z,.02f,1.996f,.682f,.459f,12,0xf9ce94);
    lathe(b,0,z,1.315f,1.398f,.739f,.746f,12,0x685048);
    rail(b,0,z,1.396f,.705f,12,.216f,0x73534b);
    lathe(b,0,z,1.955f,2.16f,.663f,.554f,12,0xa34537);
    lathe(b,0,z,2.16f,2.748f,.562f,.045f,12,0xb85339);
    brick(b,0,.518f,z+.669f,.511f,.912f,.182f,0x4d4343);
    brick(b,.136f,.454f,z+.767f,.074f,.076f,.047f,brass);
    brick(b,.46f,1.702f,z+.166f,.076f,.31f,.212f,INK(pane));
    const float h=1.94f,f=z+.804f;
    for (int j=0;j<4;j++) {
        float a=j*PI*.5f+.411f,u=cosf(a),v=sinf(a);
        Vector3 p=V(1.176f*u,h+1.176f*v,f),q=V(.331f*u,h+.331f*v,f);
        spar(b,V(0,h,f),p,.047f,5,0x604034);
        quad(b,p,q,V(q.x+.169f*v,q.y-.169f*u,f),V(p.x+.303f*v,p.y-.303f*u,f),cream);
        for (int i=1;i<=3;i++) {
            float r=.33f+.26f*i;
            spar(b,V(r*u,h+r*v,f+.015f),V(r*u+.20f*v,h+r*v-.20f*u,f+.015f),.016f,4,0xb37545);
        }
    }
    spar(b,V(0,h,f-.417f),V(0,h,f+.14f),.155f,10,navy);
    rondel(b,0,h,f+.147f,.098f,0,brass,12);
}
