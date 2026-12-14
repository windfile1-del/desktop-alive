// A retained, vertex-painted miniature. Geometry is built twice on load (size,
// then fill), never per frame. Both picking and drawing read the same triangles.
#include "rlgl.h"
#include <stdint.h>

typedef uint32_t Pigment;
#define V(x,y,z) ((Vector3){(x),(y),(z)})
#define INK(c) ((c) | 0x1000000u)
#define LENGTH(a) ((int)(sizeof(a)/sizeof((a)[0])))

enum { LAND, MEADOW, WATERLINE, ROAM_LIGHT, HOME_LIGHT, SHOE, ACTOR, PARTS=ACTOR+VILLAGERS };
enum { BATCH=32, MAX_TRIANGLES=30000 };
typedef struct {
    Mesh mesh;
    BoundingBox *bounds;
    int capacity;
} Cast;
typedef struct Coast {
    Cast part[PARTS];
    Material material;
    Texture2D light[2];
    bool uploaded;
} Coast;

typedef struct {
    Coast *set;
    int target;
    bool fill,failed;
} Pen;

static Pigment pigment(Color c) { return ((unsigned)c.r<<16) | ((unsigned)c.g<<8) | c.b; }
static Pigment rgb(float r,float g,float b) {
    return ((unsigned)Clamp(r,0,255)<<16) | ((unsigned)Clamp(g,0,255)<<8) | (unsigned)Clamp(b,0,255);
}
static Pigment blend_ink(Pigment a,Pigment b,float t) {
    return rgb(Lerp((a>>16)&255,(b>>16)&255,t),Lerp((a>>8)&255,(b>>8)&255,t),Lerp(a&255,b&255,t));
}
static Pigment tone(Pigment c,float k) {
    // Cooler bounce light on the east-facing facets; warm highlights on top.
    return rgb(((c>>16)&255)*k,((c>>8)&255)*(.94f*k+.06f),(c&255)*(.74f*k+.26f)+12*(1-k));
}
static float variation(int i) {
    uint32_t v=(uint32_t)i*0x9e3779b9u;
    v=(v^(v>>16))*0x85ebca6bu;
    return ((v^(v>>13))&65535)/65535.f;
}
static void vertex(Cast *out,Vector3 p,Pigment c) {
    Mesh *m=&out->mesh;
    const int i=m->vertexCount++;
    m->vertices[i*3]=p.x; m->vertices[i*3+1]=p.y; m->vertices[i*3+2]=p.z;
    m->colors[i*4]=(c>>16)&255; m->colors[i*4+1]=(c>>8)&255;
    m->colors[i*4+2]=c&255; m->colors[i*4+3]=255;
    BoundingBox *q=&out->bounds[i/(BATCH*3)];
    const Vector3 margin={.0005f,.0005f,.0005f};
    if (i%(BATCH*3)==0) q->min=q->max=p;
    q->min=Vector3Min(q->min,Vector3Subtract(p,margin));
    q->max=Vector3Max(q->max,Vector3Add(p,margin));
}
static void panel(Pen *b,Vector3 a,Vector3 p,Vector3 q,Pigment ca,Pigment cp,Pigment cq) {
    Cast *out=&b->set->part[b->target];
    if (!b->fill) { out->capacity++; return; }
    if (out->mesh.triangleCount>=out->capacity) { b->failed=true; return; }
    vertex(out,a,ca); vertex(out,p,cp); vertex(out,q,cq);
    out->mesh.triangleCount++;
}
static void facet(Pen *b,Vector3 a,Vector3 p,Vector3 q,Pigment c) {
    if (b->fill && !(c&0x1000000u)) {
        Vector3 n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(p,a),Vector3Subtract(q,a)));
        // The diorama has a fixed viewing quadrant. Paint both sides of cloth,
        // leaves and the lofted hull, rather than depending on engine lights.
        if (Vector3DotProduct(n,V(11,14,14))<0) n=Vector3Negate(n);
        c=tone(c,.825f+.265f*n.y+.15f*n.z-.175f*n.x);
    }
    panel(b,a,p,q,c,c,c);
}
static void quad(Pen *b,Vector3 a,Vector3 p,Vector3 q,Vector3 r,Pigment c) {
    facet(b,a,p,q,c); facet(b,a,q,r,c);
}
static void brick(Pen *b,float x,float y,float z,float w,float h,float d,Pigment c) {
    w*=.5f; h*=.5f; d*=.5f;
    const Vector3 p=V(x-w,y-h,z-d),q=V(x+w,y-h,z-d),r=V(x+w,y-h,z+d),s=V(x-w,y-h,z+d);
    const Vector3 e=V(0,2*h,0);
    const Vector3 t=Vector3Add(p,e),u=Vector3Add(q,e),v=Vector3Add(r,e),a=Vector3Add(s,e);
    quad(b,t,u,v,a,c); quad(b,p,q,r,s,c);
    quad(b,s,r,v,a,c); quad(b,r,q,u,v,c); quad(b,q,p,t,u,c); quad(b,p,s,a,t,c);
}
static Vector3 oval(float x,float y,float z,float w,float d,float angle) {
    return V(x+w*cosf(angle),y,z+d*sinf(angle));
}
// Turned profiles and tapered shafts; the bottom can be buried in the next ring.
static void lathe(Pen *b,float x,float z,float lo,float hi,float r0,float r1,int n,Pigment c) {
    for (int i=0;i<n;i++) {
        float a=i*(2*PI/n),s=(i+1)*(2*PI/n);
        Vector3 p=oval(x,lo,z,r0,r0,a),q=oval(x,lo,z,r0,r0,s);
        Vector3 r=oval(x,hi,z,r1,r1,s),t=oval(x,hi,z,r1,r1,a);
        if (r0>0) facet(b,p,q,t,c);
        if (r1>0) { facet(b,q,r,t,c); facet(b,t,r,V(x,hi,z),c); }
    }
}
static void spar(Pen *b,Vector3 a,Vector3 z,float radius,int n,Pigment c) {
    Vector3 direction=Vector3Normalize(Vector3Subtract(z,a));
    Vector3 u=Vector3Normalize(Vector3Perpendicular(direction));
    Vector3 v=Vector3CrossProduct(direction,u);
    Vector3 prev=Vector3Scale(u,radius);
    for (int i=1;i<=n;i++) {
        const float angle=2*PI*i/n;
        Vector3 r=Vector3Add(Vector3Scale(u,radius*cosf(angle)),Vector3Scale(v,radius*sinf(angle)));
        Vector3 p=Vector3Add(a,prev),q=Vector3Add(a,r),s=Vector3Add(z,r),t=Vector3Add(z,prev);
        quad(b,p,q,s,t,c);
        if (n>4) { facet(b,p,q,a,c); facet(b,s,t,z,c); }
        prev=r;
    }
}
// Vertical chamfers read as a narrow highlight even at desktop scale.
static void bevel(Pen *b,float x,float y,float z,float w,float h,float d,float r,Pigment c) {
    const float a=w*.5f,f=d*.5f;
    const float dx[]={-a+r,a-r,a,a,a-r,-a+r,-a,-a};
    const float dz[]={-f,-f,-f+r,f-r,f,f,f-r,-f+r};
    Vector3 p[8],q[8];
    for (int i=0;i<8;i++) {
        p[i]=V(x+dx[i],y-h*.5f,z+dz[i]); q[i]=p[i]; q[i].y+=h;
    }
    for (int i=0;i<8;i++) {
        int j=(i+1)%8;
        quad(b,p[i],p[j],q[j],q[i],c);
        facet(b,q[i],q[j],V(x,y+h*.5f,z),c);
        facet(b,p[i],p[j],V(x,y-h*.5f,z),c);
    }
}
static void wash(Pen *b,float x,float y,float z,float rx,float rz,Pigment center,Pigment edge) {
    Vector3 prev=V(x+rx,y,z);
    for (int i=1;i<=16;i++) {
        Vector3 next=oval(x,y,z,rx,rz,PI*i/8);
        panel(b,V(x,y,z),prev,next,center,edge,edge);
        prev=next;
    }
}
static void ripple(Pen *b,float x,float y,float z,float rx,float rz,float start,float arc,
                   float width,Pigment c) {
    const int n=1+(int)(fabsf(arc)*4);
    for (int i=0;i<n;i++) {
        float p=start+arc*i/n,q=start+arc*(i+1)/n;
        quad(b,oval(x,y,z,rx,rz,p),oval(x,y,z,rx,rz,q),
             oval(x,y,z,rx-width,rz-width,q),oval(x,y,z,rx-width,rz-width,p),INK(c));
    }
}
