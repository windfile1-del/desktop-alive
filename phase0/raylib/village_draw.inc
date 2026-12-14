// The same primitive stream serves rendering (probe == NULL) and ray tests.
// In particular the eyes/feet animate, and rails, trees and roof eaves occlude.
typedef struct { Ray ray; float depth; } Probe;
static BoundingBox bounds(Vector3 pos,Vector3 size) {
    Vector3 half=Vector3Scale(size,.5f);
    return (BoundingBox){Vector3Subtract(pos,half),Vector3Add(pos,half)};
}
static const Vector3 house_pos[]={{-4.5f,.8f,-2.7f},{4.5f,.8f,-2.7f}};
static const Vector3 house_size={2.8f,1.6f,1.9f};
static const Vector3 tower_pos={-.0f,.94f,-4.9f};
static const Vector3 tower_size={1.15f,2.2f,1.1f};
static void probe_depth(Probe *probe,RayCollision hit) {
    if (hit.hit && hit.distance>=0 && hit.distance<probe->depth) probe->depth=hit.distance;
}
static void cube(Probe *probe,float x,float y,float z,float w,float h,float d,Color c) {
    const Vector3 p={x,y,z}, size={w,h,d};
    if (probe) probe_depth(probe,GetRayCollisionBox(probe->ray,bounds(p,size)));
    else DrawCubeV(p,size,c);
}
static void triangle(Probe *probe,Vector3 a,Vector3 b,Vector3 c,Color color) {
    if (probe) probe_depth(probe,GetRayCollisionTriangle(probe->ray,a,b,c));
    else DrawTriangle3D(a,b,c,color);
}
static void foliage(Probe *probe,Vector3 base,Vector3 top,float lower,float upper,Color color) {
    // Upright six-sided frustum, matching the original low-poly canopy.
    Vector3 bottom_prev=Vector3Add(base,(Vector3){lower,0,0});
    Vector3 top_prev=Vector3Add(top,(Vector3){upper,0,0});
    for (int j=1;j<=6;j++) {
        const float angle=j*PI/3;
        const Vector3 ray={cosf(angle),0,-sinf(angle)};
        const Vector3 b=Vector3Add(base,Vector3Scale(ray,lower));
        const Vector3 t=Vector3Add(top,Vector3Scale(ray,upper));
        triangle(probe,base,b,bottom_prev,color);
        triangle(probe,bottom_prev,b,top_prev,color);
        if (upper>0) {
            triangle(probe,b,t,top_prev,color);
            triangle(probe,top,top_prev,t,color);
        }
        bottom_prev=b; top_prev=t;
    }
}
static void roof(Probe *probe,Vector3 p,Vector3 size,Color one,Color two) {
    const float x=p.x,z=p.z,y=p.y+size.y*.5f;
    const float w=size.x*.59f,d=size.z*.58f;
    const Vector3 a={x-w,y,z-d},b={x+w,y,z-d},c={x+w,y,z+d},q={x-w,y,z+d};
    const Vector3 e={x,y+.72f,z-d},f={x,y+.72f,z+d};
    const Vector3 vs[][3]={{a,e,f},{a,f,q},{b,c,f},{b,f,e},{a,b,e},{q,f,c}};
    for(int i=0;i<6;i++){
        Color color=i<2?one:i<4?two:ColorBrightness(one,-.17f);
        triangle(probe,vs[i][0],vs[i][1],vs[i][2],color);
        if (!probe) DrawTriangle3D(vs[i][1],vs[i][0],vs[i][2],color);
    }
}
static void building(Probe *probe,int i) {
    Vector3 p=house_pos[i], z=p;
    Color wall=i==0?(Color){147,97,79,255}:(Color){177,135,105,255};
    cube(probe,p.x,p.y,p.z,house_size.x,house_size.y,house_size.z,wall);
    roof(probe,p,house_size,i==0?(Color){48,66,80,255}:(Color){62,91,86,255},
        i==0?(Color){75,95,106,255}:(Color){91,123,106,255});
    z.z+=house_size.z*.5f;
    cube(probe,z.x,.66f,z.z+.02f,2.81f,1.22f,.022f,ColorBrightness(wall,.16f));
    cube(probe,z.x,.43f,z.z+.06f,.47f,.86f,.05f,(Color){57,52,57,255});
    cube(probe,z.x,.07f,z.z+.24f,.65f,.12f,.55f,wood);
    for(int w=-1;w<=1;w+=2){
        const float x=z.x+w*.84f;
        cube(probe,x,.94f,z.z+.056f,.50f,.55f,.07f,(Color){82,64,55,255});
        cube(probe,x,.94f,z.z+.10f,.42f,.47f,.03f,(Color){255,186,107,255});
        cube(probe,x,.94f,z.z+.124f,.04f,.48f,.04f,wood);
        cube(probe,x,.94f,z.z+.124f,.43f,.04f,.04f,wood);
    }
    cube(probe,p.x+.65f,2.02f,p.z-.44f,.27f,.60f,.30f,wall);
    cube(probe,p.x+.65f,2.32f,p.z-.44f,.38f,.15f,.38f,wood);
}
static void tree(Probe *probe,float x,float z,float k,int accent){
    cube(probe,x,.39f*k,z,.16f,.78f*k,.16f,wood);
    const Color c=accent?(Color){179,112,78,255}:(Color){73,110,89,255};
    foliage(probe,(Vector3){x,.45f*k,z},(Vector3){x,1.58f*k,z},.57f*k,.10f*k,c);
    foliage(probe,(Vector3){x,.89f*k,z},(Vector3){x,1.87f*k,z},.44f*k,0,ColorBrightness(c,.14f));
}
static void lantern(Probe *probe,float x,float z) {
    cube(probe,x,.45f,z,.055f,.88f,.055f,(Color){53,63,66,255});
    cube(probe,x,.95f,z,.21f,.20f,.20f,(Color){248,174,98,255});
    cube(probe,x,1.08f,z,.25f,.08f,.24f,(Color){52,64,68,255});
}
#include "coast/mesh.inc"
#include "coast/terrain.inc"
#include "coast/harbor.inc"
#include "coast/houses.inc"
#include "coast/gardens.inc"
#include "coast/light.inc"
#include "coast/cast.inc"
static void citizen(Probe *probe,const Scene *s,Vector3 p,int i,bool focused,double time) {
    if (s->coast) {
        if (!probe) footfall(p,focused,time);
        coast_actor(probe,s->coast,p,i,time);
        return;
    }
    if(!probe && focused) {
        float r=.40f+.038f*sinf((float)time*3.0f);
        const float top=ground(p.x,p.z,r,r);
        DrawCircle3D((Vector3){p.x,top+.013f,p.z},r,(Vector3){1,0,0},90,paper);
    }
    const float stride=.045f*sinf((float)time*8 + (float)i);
    const float hop=.5f*fabsf(stride);
    Color c=signature[i];
    cube(probe,p.x,p.y-.22f+hop,p.z,.47f,.32f,.29f,ColorBrightness(c,-.14f));
    cube(probe,p.x,p.y+.13f+hop,p.z,.60f,.46f,.39f,c);
    cube(probe,p.x,p.y+.13f+hop,p.z+.211f,.57f,.41f,.022f,ColorBrightness(c,.20f));
    Color eye={47,57,65,255};
    cube(probe,p.x-.112f,p.y+.175f+hop,p.z+.229f,.044f,.071f,.016f,eye);
    cube(probe,p.x+.112f,p.y+.175f+hop,p.z+.229f,.044f,.071f,.016f,eye);
    cube(probe,p.x,p.y+.08f+hop,p.z+.231f,.072f,.026f,.02f,eye);
    cube(probe,p.x-.145f,p.y-.455f+fmaxf(0,stride),p.z+.06f,.105f,.16f,.18f,eye);
    cube(probe,p.x+.145f,p.y-.455f+fmaxf(0,-stride),p.z+.06f,.105f,.16f,.18f,eye);
}
static void village_world(Probe *probe,const Scene *s,const Village *v) {
    const WorldPack *w=&s->world;
    const bool recalled=v->motion==RECALLING || v->motion==AT_HOME;
    if (s->coast) {
        coast_world(probe,s->coast,recalled);
        return;
    }
    cube(probe,0,-1.7f,0,23,.10f,14,w->count ? w->palette[WP_WATER] : (Color){56,84,98,255});
    for (int j=0;j<w->count;j++) {
        const WorldPiece *piece=&w->pieces[j];
        const Vector3 p=piece->pos,d=piece->size;
        cube(probe,p.x,p.y,p.z,d.x,d.y,d.z,piece->ink[recalled]);
    }
    for(int side=-1;side<=1;side+=2) {
        const float x=side*4.5f;
        cube(probe,x,-.98f,.14f,7.0f,.59f,7.9f,(Color){45,64,72,255});
        cube(probe,x,-.54f,0,7.62f,.40f,8.6f,(Color){71,79,71,255});
        cube(probe,x,island_top-.175f,0,8.0f,.35f,9.0f,
            w->count ? w->palette[side<0 ? WP_WEST : WP_EAST] :
            side<0?(Color){91,112,81,255}:(Color){100,119,86,255});
        cube(probe,x,path_top-.014f,0,7.95f,.028f,1.76f,(Color){144,132,98,255});
        for(int i=0;i<6;i++){
            float xx=x-3.7f+i*.26f;
            float zz=3.6f-(i%3)*.53f;
            tree(probe,xx,zz,.74f+(i%4)*.12f,i%3==0);
        }
        cube(probe,x,pad_top-.0275f,2.4f,4.0f,.055f,1.73f,(Color){119,120,85,255});
        lantern(probe,x-1.3f,1.01f); lantern(probe,x+1.9f,-1.05f);
    }
    for(int j=0;j<PLANKS;j++)cube(probe,bridge_start+j*board_stride,bridge_top-.09f,0,board_width,.18f,2.12f,
        j%2?(Color){161,112,72,255}:(Color){173,126,83,255});
    for(int side=-1;side<=1;side+=2) {
        cube(probe,0,.55f,side*1.02f,2.25f,.07f,.07f,wood);
        for(int i=0;i<4;i++)cube(probe,-1.05f+i*.7f,.41f,side*1.02f,.08f,.47f,.08f,wood);
    }
    building(probe,0); building(probe,1);
    cube(probe,tower_pos.x,tower_pos.y,tower_pos.z,tower_size.x,tower_size.y,tower_size.z,
        (Color){100,111,112,255});
    roof(probe,tower_pos,tower_size,(Color){125,79,90,255},(Color){159,102,105,255});
    cube(probe,0,1.82f,-4.33f,.36f,.27f,.10f,(Color){248,174,98,255});
}

static int village_pick(const Scene *s,const Village *v,Ray ray,double shown) {
    float nearest=INFINITY,second=INFINITY;
    int selected=-1;
    for (int i=0;i<VILLAGERS;i++) {
        Probe part={ray,INFINITY};
        citizen(&part,s,village_position(s,v,i),i,false,shown);
        if (part.depth<nearest) {
            second=nearest;
            nearest=part.depth;
            selected=i;
        } else second=fminf(second,part.depth);
    }
    // Don't turn almost coincident bodies into an ID-order tie-break.
    if (selected<0 || second-nearest<=.05f) return -1;
    Probe world={ray,INFINITY};
    village_world(&world,s,v);
    return nearest+.0001f<world.depth ? selected : -1;
}
static Camera3D village_camera(void) {
    Camera3D view=camera();
    view.fovy=19.3f;
    return view;
}
static Rectangle card_rect(int i,int height) {
    return (Rectangle){42+184*i,height-137,170,62};
}
static const float card_round=.22f;
static Pick pick_at(const Scene *s,const Village *v,Vector2 m,double shown,int w,int h) {
    if (m.x<0 || m.x>=w || m.y<152 || m.y>=h) return (Pick){0};
    if (m.y>=card_rect(0,h).y) {
        for (int i=0;i<VILLAGERS;i++) {
            const Rectangle card=card_rect(i,h);
            const float r=card.height*card_round*.5f;
            const Vector2 center={Clamp(m.x,card.x+r,card.x+card.width-r),
                                  Clamp(m.y,card.y+r,card.y+card.height-r)};
            if (Vector2Distance(center,m)<=r) return (Pick){CARD,i};
        }
        return (Pick){0};
    }
    const Vector2 pixel={floorf(m.x)+.5f,floorf(m.y)+.5f};
    const Ray ray=GetScreenToWorldRayEx(pixel,village_camera(),w,h);
    const int id=village_pick(s,v,ray,shown);
    return id<0 ? (Pick){0} : (Pick){WORLD,id};
}

static const char *help="R  Recall / roam     1-3 or Tab  Focus     Enter / double-click  Preview";
static const char *preview(int id) {
    return TextFormat("TEST OPEN: %s  /  NO FILE OPENED",destinations[id]);
}
typedef struct { Rectangle keys,notice; } Footer;
static Footer footer(int w,int h,const char *message) {
    const int hint_width=MeasureText(help,17), msg_width=message ? MeasureText(message,15) : 0;
    Footer f={{42,h-45,hint_width,17},{w-34-msg_width,h-44,msg_width,15}};
    if (message && f.notice.x<f.keys.x+f.keys.width+18) {
        f.keys.y=h-61;
        f.notice.x=f.keys.x;
        f.notice.y=h-33;
    }
    return f;
}
static void village_frame(const Scene *s,const Village *v,double now,Camera3D view) {
    const int w=GetScreenWidth(),h=GetScreenHeight();
    if (w<1 || h<1) { PollInputEvents(); WaitTime(.015); return; }
    BeginDrawing();
    ClearBackground((Color){22,32,49,255});
    const WorldPack *pack=&s->world;
    DrawRectangleGradientV(0,0,w,h,
        pack->count ? pack->palette[WP_SKY] : (Color){25,33,49,255},
        pack->count ? pack->palette[WP_HORIZON] : (Color){63,66,74,255});
    for(int i=0;i<95;i++){
        const int x=(i*293+73)%w,y=(i*37+71)%h;
        DrawPixel(x,y,(Color){168,168,147,(unsigned char)(25+i%70)});
    }
    BeginMode3D(view);
    if (s->coast) rlDisableBackfaceCulling();
    village_world(NULL,s,v);
    for(int i=0;i<VILLAGERS;i++){
        const Vector3 p=village_position(s,v,i);
        citizen(NULL,s,p,i,i==v->focus,now);
    }
    if (s->coast) rlEnableBackfaceCulling();
    EndMode3D();
    DrawRectangleGradientV(0,0,w,152,(Color){20,28,40,238},(Color){20,28,40,0});
    DrawText("DESKTOP ALIVE  /  INTERACTION STUDY 01",42,33,19,muted);
    DrawText(pack->count ? pack->title : "Lantern Reach",40,60,48,paper);
    const char *status="THREE RESIDENTS ON THEIR EVENING ROUND";
    if (v->motion==RECALLING) status="THE VILLAGERS ARE ON THEIR WAY HOME";
    else if (v->motion==AT_HOME) status="EVERYONE IS HOME";
    else if (v->motion==REJOINING) status="THE VILLAGERS ARE REJOINING THEIR EVENING ROUND";
    DrawText(status,43,117,17,muted);
    const int bottom=(int)card_rect(0,h).y;
    DrawRectangleGradientV(0,bottom-30,w,167,(Color){20,28,40,0},(Color){20,28,40,241});
    for(int i=0;i<VILLAGERS;i++){
        const Rectangle card=card_rect(i,h);
        const int x=(int)card.x;
        DrawRectangleRounded(card,card_round,8,
            i==v->focus?(Color){70,78,82,255}:(Color){36,48,62,245});
        DrawCircle(x+18,bottom+18,5,signature[i]);
        DrawText(TextFormat("%d  %s",i+1,villagers[i]),x+30,bottom+10,16,paper);
        DrawText(roles[i],x+12,bottom+37,13,muted);
    }
    const char *msg=v->last_open>=0 ? preview(v->last_open) : NULL;
    const Footer f=footer(w,h,msg);
    DrawText(help,(int)f.keys.x,(int)f.keys.y,17,muted);
    if (msg) DrawText(msg,(int)f.notice.x,(int)f.notice.y,15,paper);
    EndDrawing();
}
