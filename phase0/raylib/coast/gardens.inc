// Graded foliage masses, distinct sky lines and a little working quay.
static void copse(Pen *b,float x,float z,float h,Pigment c,int seed) {
    lathe(b,x,z,0,h*.641f,h*.067f,h*.036f,7,0x764e40);
    for (int i=0;i<4;i++) {
        Vector3 p=oval(x,h*(.52f+.11f*variation(i-seed)),z,h*.174f,h*.174f,i*PI*.5f+seed);
        float r=h*(.187f+.069f*variation(i+seed));
        spar(b,V(x,.22f*h,z),p,.055f,5,0x664533);
        nugget(b,p.x,p.y,p.z,r,r*1.097f,r*.915f,i+seed,tone(c,.82f+.30f*variation(seed*13+i)));
    }
    nugget(b,x,h*.790f,z,h*.276f,h*.272f,h*.25f,seed,tone(c,1.05f));
}
static void cypress(Pen *b,float x,float z,float h,int seed) {
    lathe(b,x,z,0,.49f,.087f,.063f,6,0x734638);
    for (int j=0;j<3;j++) {
        float r=h*(.166f-.03f*j);
        nugget(b,x+j*.033f,h*(.318f+j*.209f),z,r,h*.274f,r*.91f,seed+j,
               j==0 ? 0x26605b : j==1 ? 0x39816a : 0x659353);
    }
}
static void posy(Pen *b,float x,float z,float k,int seed) {
    const Pigment flowers[]={0xffc55d,0xf19e60,0xffe5ba,0xdf7766,0xf4c36a};
    nugget(b,x,.162f*k,z,.348f*k,.31f*k,.305f*k,seed,0x3e7351);
    for (int j=0;j<4;j++) {
        float a=j*1.55f+seed;
        Vector3 p=oval(x,k*(.324f+.098f*variation(seed+j)),z,.195f*k,.154f*k,a);
        nugget(b,p.x,p.y,p.z,.082f*k,.083f*k,.089f*k,seed+j,flowers[(j+seed)%5]);
    }
}
static void gardens(Pen *b,int s) {
    const float x=4.5f*s;
    cypress(b,s*7.421f,-2.669f,s<0 ? 2.43f : 2.066f,12);
    cypress(b,s*7.893f,-2.144f,1.436f,18);
    copse(b,s*2.183f,-2.691f,s<0 ? 1.864f : 1.606f,s<0 ? 0xe78541 : 0xc97343,32);
    copse(b,s*7.139f,2.65f,s<0 ? 2.042f : 1.836f,s<0 ? 0xd77540 : 0x91a740,23);
    cypress(b,s*7.721f,1.948f,1.58f,s*17);
    if (s<0) copse(b,-6.749f,3.036f,1.16f,0xe89d46,12);
    float u=s*2.112f;
    nugget(b,u,.132f,2.481f,.577f,.45f,.552f,25,0x7f8743);
    nugget(b,u+.22f,.163f,2.971f,.374f,.318f,.321f,28,0x45684e);
    for (int i=0;i<5;i++) {
        if (s<0 || i>1) posy(b,x+.44f*i-1.04f,3.623f+.06f*(i%2),.62f+.15f*(i%3),i+12);
        posy(b,s*(6.366f+.358f*i),-1.205f+.046f*(i%2),.698f+.087f*(i%3),i+9);
    }
    posy(b,x-1.31f,-1.448f,.865f,6);
    posy(b,x+1.266f,-1.373f,.746f,7);
    posy(b,s*2.318f,1.907f,.857f,3);
    posy(b,s*6.226f,1.318f,.741f,1);
    // Flat trail stones and meadow tufts leave the lanes and turnouts open.
    for (int i=0;i<36;i++) {
        float a=s*(1.569f+6.019f*variation(i+6)),d=1.049f+.392f*variation(i-15);
        if (i%2) d=-d;
        if (fabsf(a-x)<1.60f) continue;
        if (i%3) {
            nugget(b,a,.044f,d,.11f,.079f,.121f,i,0xd9af7a);
            continue;
        }
        for (int k=-1;k<=1;k++) {
            facet(b,V(a-.057f,.01f,d),V(a+.057f,.01f,d),
                  V(a+k*.109f,.132f+.102f*variation(i+k),d+.014f*k),k ? 0x9dad54 : 0xd4b956);
        }
    }
    // Nautical lamps flank the approach, outside the three walking lanes.
    for (int i=-1;i<=1;i+=2) {
        float a=x+(i<0 ? 1.82f : -1.342f),d=i*1.249f;
        // Foreground bollards stay below a passing resident's sight line.
        const float h=i>0 ? .55f : 1;
        lathe(b,a,d,.005f,.198f*h,.112f,.094f,8,navy);
        lathe(b,a,d,.191f*h,.874f*h,.047f,.033f,8,navy);
        lathe(b,a,d,.82f*h,.887f*h,.129f,.117f,8,brass);
        lathe(b,a,d,.887f*h,1.094f*h,.094f,.136f,6,INK(0xffce6b));
        lathe(b,a,d,1.094f*h,1.238f*h,.177f,.037f,8,navy);
        lathe(b,a,d,1.232f*h,1.305f*h,.037f,.027f,6,brass);
    }
}
static void quay(Pen *b) {
    // Stepped landing against the exposed east cliff. Embedded feet prevent
    // the boardwalk reading like an unattached floating plank.
    for (int i=0;i<6;i++) {
        float z=3.708f+.164f*i;
        brick(b,3.69f,-.015f-i*.154f,z,1.19f,.186f,.215f,0xad7750);
    }
    for (int i=0;i<13;i++)
        brick(b,2.287f+i*.262f,-.854f,5.013f,.25f,.143f,.94f,i%2 ? 0x9e6847 : 0xc18956);
    for (int i=0;i<4;i++) {
        float x=2.349f+1.004f*i;
        for (int j=-1;j<=1;j+=2) {
            float z=5.014f+j*.383f;
            lathe(b,x,z,-1.691f,-.565f,.077f,.095f,7,0x704c3f);
            lathe(b,x,z,-.661f,-.608f,.114f,.114f,7,0xdfb77e);
            ripple(b,x,-1.617f,z,.203f,.177f,.136f,2.74f,.041f,0x6fa6a0);
        }
    }
    for (int j=0;j<2;j++) {
        float x=4.56f+.454f*j;
        lathe(b,x,4.969f,-.78f,-.50f,.173f,.212f,10,0xbe7944);
        lathe(b,x,4.969f,-.50f,-.244f,.212f,.17f,10,0xbd834d);
        for (int k=0;k<2;k++) lathe(b,x,4.969f,-.668f+k*.28f,-.611f+k*.28f,.211f,.211f,10,navy);
    }
}
