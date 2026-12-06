// Desktop Alive interaction sketch. Included by main.c, separate from benchmark path.
enum { VILLAGERS = 3, TRIP_POINTS = 4 };
typedef enum { ROAMING, RECALLING, AT_HOME, REJOINING } VillageMotion;
typedef struct {
    Vector3 points[TRIP_POINTS];
    float lengths[TRIP_POINTS-1];
    float length, progress;
} VillageTrip;
typedef struct {
    VillageTrip trips[VILLAGERS];
    double life, last_pick_time;
    int focus, previous_pick, last_open, opens;
    VillageMotion motion;
} Village;

static const char *villagers[VILLAGERS] = {"Tinker", "Archivist", "Scout"};
static const char *destinations[VILLAGERS] = {"Workshop", "Library", "Lookout"};
static const char *roles[VILLAGERS] = {"DEV TOOLS", "DOCUMENTS", "BROWSER"};
static const Color paper = {246,229,192,255};
static const Color muted = {165,185,182,255};
static const Color wood = {126,86,65,255};

static float distance_xz(Vector3 a, Vector3 b) { return hypotf(a.x-b.x,a.z-b.z); }
static Vector3 base_position(const Scene *s, int i, double time) {
    const int tick = (int)(fmod(time,12.0)*10.0);
    return Vector3Lerp(route_at(s,tick,s->people[i].phase),
        route_at(s,tick+1,s->people[i].phase),(float)(fmod(time,12.0)*10.0-tick));
}
static Vector3 home_position(int i) {
    const Vector3 places[] = {{-5.25f,.55f,2.4f},{5.5f,.55f,2.3f},{-3.5f,.55f,3.1f}};
    return places[i];
}
static VillageTrip village_trip(Vector3 patrol, Vector3 home) {
    // Line up with the bridge on the starting bank before moving across the water.
    VillageTrip trip = {.points={patrol,{patrol.x,patrol.y,0},{home.x,home.y,0},home}};
    for (int i=0;i<TRIP_POINTS-1;i++) {
        trip.lengths[i]=distance_xz(trip.points[i],trip.points[i+1]);
        trip.length+=trip.lengths[i];
    }
    return trip;
}
static Vector3 village_position(const Scene *s,const Village *v,int i) {
    if (v->motion==ROAMING) return base_position(s,i,v->life);
    const VillageTrip *trip=&v->trips[i];
    float progress=trip->progress;
    if (progress<=0) return trip->points[0];
    if (progress>=trip->length) return trip->points[TRIP_POINTS-1];
    for (int leg=0;leg<TRIP_POINTS-1;leg++) {
        const float length=trip->lengths[leg];
        if (progress<length) return Vector3Lerp(trip->points[leg],trip->points[leg+1],progress/length);
        progress-=length;
    }
    return trip->points[TRIP_POINTS-1];
}
static void toggle_recall(const Scene *s,Village *v) {
    if (v->motion==RECALLING || v->motion==AT_HOME) {
        v->motion=REJOINING;
        return;
    }
    if (v->motion==ROAMING) {
        for (int i=0;i<VILLAGERS;i++)
            v->trips[i]=village_trip(base_position(s,i,v->life),home_position(i));
    }
    v->motion=RECALLING;
}
static const float village_speed=5.3f;
static void village_tick(Village *v,float dt) {
    if (v->motion==ROAMING) { v->life+=dt; return; }
    if (v->motion==AT_HOME) return;

    const bool homeward=v->motion==RECALLING;
    const float distance=dt*village_speed;
    float farthest=0;
    for (int i=0;i<VILLAGERS;i++) {
        VillageTrip *trip=&v->trips[i];
        const float remaining=homeward ? trip->length-trip->progress : trip->progress;
        farthest=fmaxf(farthest,remaining);
        // Pin each resident to the endpoint while the others finish their trips.
        if (remaining<=distance) trip->progress=homeward ? trip->length : 0;
        else trip->progress+=homeward ? distance : -distance;
    }
    if (farthest<=distance) {
        v->motion=homeward ? AT_HOME : ROAMING;
        if (!homeward) v->life+=fmaxf(0,dt-farthest/village_speed);
    }
}
static void focus_resident(Village *v,int id) {
    if (id>=0 && id<VILLAGERS) v->focus=id;
}
static void activate_focus(Village *v) {
    if (v->focus<0 || v->focus>=VILLAGERS) return;
    v->last_open=v->focus; v->opens++;
    printf("MOCK_OPEN resident=%s destination=%s events=%d\n",
        villagers[v->focus],destinations[v->focus],v->opens);
}
static void village_click(Village *v,int hit,double now) {
    if (hit < 0 || hit >= VILLAGERS) { v->previous_pick=-1; return; }
    focus_resident(v,hit);
    if (v->previous_pick==hit && now>=v->last_pick_time && now-v->last_pick_time<=.34) {
        activate_focus(v);
        v->previous_pick=-1;
    } else {
        v->previous_pick=hit;
        v->last_pick_time=now;
    }
}
static BoundingBox bounds(Vector3 pos,Vector3 size) {
    Vector3 half=Vector3Scale(size,.5f);
    return (BoundingBox){Vector3Subtract(pos,half),Vector3Add(pos,half)};
}
static const Vector3 house_pos[]={{-4.5f,.8f,-2.7f},{4.5f,.8f,-2.7f}};
static const Vector3 house_size={2.8f,1.6f,1.9f};
static const Vector3 tower_pos={-.0f,.94f,-4.9f};
static const Vector3 tower_size={1.15f,2.2f,1.1f};
static int village_pick(const Scene *s,const Village *v,Ray ray) {
    float near=10000;
    int result=-1;
    for(int i=0;i<3;i++){
        const Vector3 p=i<2?house_pos[i]:tower_pos;
        const Vector3 dimensions=i<2?house_size:tower_size;
        BoundingBox b=bounds(p,dimensions);
        b.max.y+=.70f; // Conservative roof mask: don't open a resident behind a roof.
        RayCollision hit=GetRayCollisionBox(ray,b);
        if(hit.hit&&hit.distance<near) near=hit.distance;
    }
    for(int i=0;i<VILLAGERS;i++){
        RayCollision hit=GetRayCollisionBox(ray,bounds(village_position(s,v,i),(Vector3){.66f,1.05f,.66f}));
        if(hit.hit&&hit.distance<near){ near=hit.distance; result=i; }
    }
    return result;
}
static Village blank_village(void) {
    return (Village){.focus=-1,.previous_pick=-1,.last_open=-1};
}
static bool toggle_in_place(const Scene *s,Village *v,VillageMotion expected) {
    Vector3 before[VILLAGERS];
    for (int i=0;i<VILLAGERS;i++) before[i]=village_position(s,v,i);
    toggle_recall(s,v);
    bool good=v->motion==expected;
    for (int i=0;i<VILLAGERS;i++) good=good && close_vec(before[i],village_position(s,v,i));
    return good;
}
static bool village_check(const Scene *s) {
    Village v=blank_village();
    activate_focus(&v);
    bool good=v.opens==0;
    good=toggle_in_place(s,&v,RECALLING) && good;
    focus_resident(&v,1);
    activate_focus(&v);
    good=good && v.focus==1 && v.last_open==1 && v.opens==1 &&
        !close_vec(village_position(s,&v,1),home_position(1));
    const Vector3 first=village_position(s,&v,1);
    village_tick(&v,.35f);
    good=good && !close_vec(first,village_position(s,&v,1)) && v.motion==RECALLING;
    good=toggle_in_place(s,&v,REJOINING) && good;
    village_tick(&v,.1f);
    good=good && v.motion==REJOINING && v.life==0;
    const Vector3 reversed=village_position(s,&v,1);
    good=toggle_in_place(s,&v,RECALLING) && good;
    village_tick(&v,.05f);
    good=good && !close_vec(reversed,village_position(s,&v,1));
    good=toggle_in_place(s,&v,REJOINING) && good;
    village_tick(&v,.05f);
    good=good && close_vec(reversed,village_position(s,&v,1));
    good=toggle_in_place(s,&v,RECALLING) && good;
    for(int i=0;i<12;i++) village_tick(&v,.25f);
    for(int i=0;i<VILLAGERS;i++) good=good && close_vec(village_position(s,&v,i),home_position(i));
    good=good && v.motion==AT_HOME;
    village_click(&v,2,3);
    village_click(&v,2,3.12);
    village_click(&v,2,3.18);
    good=good && v.opens==2 && v.last_open==2;
    village_click(&v,-1,3.20);
    village_click(&v,2,3.30);
    good=good && v.opens==2;
    Village w=blank_village();
    Vector3 target_pos=village_position(s,&w,0);
    Ray direct={Vector3Add(target_pos,(Vector3){0,2,0}),(Vector3){0,-1,0}};
    good=good && village_pick(s,&w,direct)==0;
    // Put a synthetic resident behind the shop to verify occlusion.
    w.motion=AT_HOME;
    w.trips[0].points[0]=(Vector3){house_pos[0].x,.55f,house_pos[0].z};
    Ray blocked={{house_pos[0].x,7,house_pos[0].z},{0,-1,0}};
    good=good && village_pick(s,&w,blocked)==-1;

    good=toggle_in_place(s,&v,REJOINING) && good;
    village_tick(&v,.1f);
    good=toggle_in_place(s,&v,RECALLING) && good;
    village_tick(&v,.05f);
    good=toggle_in_place(s,&v,REJOINING) && good;
    bool crossed_bridge=false;
    const float step=.02f;
    for (int frame=0;frame<200 && v.motion==REJOINING;frame++) {
        Vector3 before[VILLAGERS];
        for (int i=0;i<VILLAGERS;i++) before[i]=village_position(s,&v,i);
        village_tick(&v,step);
        for (int i=0;i<VILLAGERS;i++) {
            const Vector3 next=village_position(s,&v,i);
            good=good && distance_xz(before[i],next)<=village_speed*step+.0001f;
            if (fabsf(next.x)<.5f) good=good && fabsf(next.z)<=.72f+.0001f;
            if (before[i].x<0 && next.x>=0 && fabsf(next.z)<.0001f) crossed_bridge=true;
        }
        if (v.motion==REJOINING) good=good && v.life==0;
    }
    good=good && crossed_bridge && v.motion==ROAMING && v.focus==2 && v.opens==2;
    const double resumed=v.life;
    const Vector3 joined=village_position(s,&v,2);
    village_tick(&v,.1f);
    good=good && v.life>resumed && !close_vec(joined,village_position(s,&v,2));
    printf("VILLAGE_INTERACTION %s immediate_focus,motion,home,mouse_dedupe,blocked_pick,rapid_reversals,bridge,rejoin\n",good?"PASS":"FAIL");
    return good;
}
static void cube(float x,float y,float z,float w,float h,float d,Color c){
    DrawCube((Vector3){x,y,z},w,h,d,c);
}
static void roof(Vector3 p,Vector3 size,Color one,Color two) {
    const float x=p.x,z=p.z,y=p.y+size.y*.5f;
    const float w=size.x*.59f,d=size.z*.58f;
    const Vector3 a={x-w,y,z-d},b={x+w,y,z-d},c={x+w,y,z+d},q={x-w,y,z+d};
    const Vector3 e={x,y+.72f,z-d},f={x,y+.72f,z+d};
    const Vector3 vs[][3]={{a,e,f},{a,f,q},{b,c,f},{b,f,e},{a,b,e},{q,f,c}};
    for(int i=0;i<6;i++){
        Color color=i<2?one:i<4?two:ColorBrightness(one,-.17f);
        DrawTriangle3D(vs[i][0],vs[i][1],vs[i][2],color);
        DrawTriangle3D(vs[i][1],vs[i][0],vs[i][2],color);
    }
}
static void building(int i) {
    Vector3 p=house_pos[i], z=p;
    Color wall=i==0?(Color){147,97,79,255}:(Color){177,135,105,255};
    DrawCubeV(p,house_size,wall);
    roof(p,house_size,i==0?(Color){48,66,80,255}:(Color){62,91,86,255},
        i==0?(Color){75,95,106,255}:(Color){91,123,106,255});
    z.z+=house_size.z*.5f;
    cube(z.x,.66f,z.z+.02f,2.81f,1.22f,.022f,ColorBrightness(wall,.16f));
    cube(z.x,.43f,z.z+.06f,.47f,.86f,.05f,(Color){57,52,57,255});
    cube(z.x,.07f,z.z+.24f,.65f,.12f,.55f,wood);
    for(int w=-1;w<=1;w+=2){
        const float x=z.x+w*.84f;
        cube(x,.94f,z.z+.056f,.50f,.55f,.07f,(Color){82,64,55,255});
        cube(x,.94f,z.z+.10f,.42f,.47f,.03f,(Color){255,186,107,255});
        cube(x,.94f,z.z+.124f,.04f,.48f,.04f,wood);
        cube(x,.94f,z.z+.124f,.43f,.04f,.04f,wood);
    }
    cube(p.x+.65f,2.02f,p.z-.44f,.27f,.60f,.30f,wall);
    cube(p.x+.65f,2.32f,p.z-.44f,.38f,.15f,.38f,wood);
}
static void tree(float x,float z,float k,int accent){
    cube(x,.39f*k,z,.16f,.78f*k,.16f,wood);
    const Color c=accent?(Color){179,112,78,255}:(Color){73,110,89,255};
    DrawCylinderEx((Vector3){x,.45f*k,z},(Vector3){x,1.58f*k,z},.57f*k,.10f*k,6,c);
    DrawCylinderEx((Vector3){x,.89f*k,z},(Vector3){x,1.87f*k,z},.44f*k,0,6,ColorBrightness(c,.14f));
}
static void lantern(float x,float z) {
    cube(x,.45f,z,.055f,.88f,.055f,(Color){53,63,66,255});
    cube(x,.95f,z,.21f,.20f,.20f,(Color){248,174,98,255});
    cube(x,1.08f,z,.25f,.08f,.24f,(Color){52,64,68,255});
}
static void citizen(Vector3 p,int i,bool focused,double time) {
    if(focused) {
        float r=.40f+.038f*sinf((float)time*3.0f);
        DrawCircle3D((Vector3){p.x,.043f,p.z},r,(Vector3){1,0,0},90,paper);
    }
    float hop=.045f*sinf((float)time*8 + (float)i);
    Color c=signature[i];
    cube(p.x,p.y-.22f+hop,p.z,.47f,.32f,.29f,ColorBrightness(c,-.14f));
    cube(p.x,p.y+.13f+hop,p.z,.60f,.46f,.39f,c);
    cube(p.x,p.y+.13f+hop,p.z+.211f,.57f,.41f,.022f,ColorBrightness(c,.20f));
    Color eye={47,57,65,255};
    cube(p.x-.112f,p.y+.175f+hop,p.z+.229f,.044f,.071f,.016f,eye);
    cube(p.x+.112f,p.y+.175f+hop,p.z+.229f,.044f,.071f,.016f,eye);
    cube(p.x,p.y+.08f+hop,p.z+.231f,.072f,.026f,.02f,eye);
    cube(p.x-.145f,p.y-.455f+hop,p.z+.06f,.105f,.16f,.18f,eye);
    cube(p.x+.145f,p.y-.455f-hop,p.z+.06f,.105f,.16f,.18f,eye);
}
static void village_frame(const Scene *s,const Village *v,double now) {
    const int w=GetScreenWidth(),h=GetScreenHeight();
    Camera3D view=camera();
    view.fovy=19.3f;
    BeginDrawing();
    ClearBackground((Color){22,32,49,255});
    DrawRectangleGradientV(0,0,w,h,(Color){25,33,49,255},(Color){63,66,74,255});
    for(int i=0;i<95;i++){
        const int x=(i*293+73)%w,y=(i*37+71)%h;
        DrawPixel(x,y,(Color){168,168,147,(unsigned char)(25+i%70)});
    }
    BeginMode3D(view);
    cube(0,-1.7f,0,23,.10f,14,(Color){56,84,98,255});
    for(int side=-1;side<=1;side+=2) {
        const float x=side*4.5f;
        cube(x,-.98f,.14f,7.0f,.59f,7.9f,(Color){45,64,72,255});
        cube(x,-.54f,0,7.62f,.40f,8.6f,(Color){71,79,71,255});
        cube(x,-.17f,0,8.0f,.35f,9.0f,
            side<0?(Color){91,112,81,255}:(Color){100,119,86,255});
        cube(x,.016f,0,7.95f,.028f,1.76f,(Color){144,132,98,255});
        for(int i=0;i<6;i++){
            float xx=x-3.7f+i*.26f;
            float zz=3.6f-(i%3)*.53f;
            tree(xx,zz,.74f+(i%4)*.12f,i%3==0);
        }
        cube(x,.044f,2.4f,4.0f,.055f,1.73f,(Color){119,120,85,255});
        lantern(x-1.3f,1.01f); lantern(x+1.9f,-1.05f);
    }
    for(int j=0;j<12;j++)cube(-1.0f+j*.183f,.143f,0,.159f,.18f,2.12f,
        j%2?(Color){161,112,72,255}:(Color){173,126,83,255});
    for(int side=-1;side<=1;side+=2) {
        cube(0,.55f,side*1.02f,2.25f,.07f,.07f,wood);
        for(int i=0;i<4;i++)cube(-1.05f+i*.7f,.41f,side*1.02f,.08f,.47f,.08f,wood);
    }
    building(0); building(1);
    cube(tower_pos.x,tower_pos.y,tower_pos.z,tower_size.x,tower_size.y,tower_size.z,
        (Color){100,111,112,255});
    roof(tower_pos,tower_size,(Color){125,79,90,255},(Color){159,102,105,255});
    cube(0,1.82f,-4.33f,.36f,.27f,.10f,(Color){248,174,98,255});
    for(int i=0;i<VILLAGERS;i++){
        const Vector3 p=village_position(s,v,i);
        citizen(p,i,i==v->focus,now);
    }
    EndMode3D();
    DrawRectangleGradientV(0,0,w,152,(Color){20,28,40,238},(Color){20,28,40,0});
    DrawText("DESKTOP ALIVE  /  INTERACTION STUDY 01",42,33,19,muted);
    DrawText("Lantern Reach",40,60,48,paper);
    const char *status="THREE RESIDENTS ON THEIR EVENING ROUND";
    if (v->motion==RECALLING) status="THE VILLAGERS ARE ON THEIR WAY HOME";
    else if (v->motion==AT_HOME) status="EVERYONE IS HOME";
    else if (v->motion==REJOINING) status="THE VILLAGERS ARE REJOINING THEIR EVENING ROUND";
    DrawText(status,43,117,17,muted);
    const int bottom=h-137;
    DrawRectangleGradientV(0,bottom-30,w,167,(Color){20,28,40,0},(Color){20,28,40,241});
    for(int i=0;i<VILLAGERS;i++){
        const int x=42+i*184;
        DrawRectangleRounded((Rectangle){x,bottom,170,62},.22f,8,
            i==v->focus?(Color){70,78,82,255}:(Color){36,48,62,245});
        DrawCircle(x+18,bottom+18,5,signature[i]);
        DrawText(TextFormat("%d  %s",i+1,villagers[i]),x+30,bottom+10,16,paper);
        DrawText(roles[i],x+12,bottom+37,13,muted);
    }
    DrawText("R  Recall / roam     1-3 or Tab  Focus     Enter / double-click  Preview",42,h-45,17,muted);
    if(v->last_open>=0) {
        const char *msg=TextFormat("TEST OPEN: %s  /  NO FILE OPENED",destinations[v->last_open]);
        DrawText(msg,w-MeasureText(msg,15)-34,h-44,15,paper);
    }
    EndDrawing();
}
static bool village_gallery(const Scene *s) {
    Village v=blank_village();
    v.life=2.5;
    village_frame(s,&v,2.5);
    Image roam=LoadImageFromScreen();
    toggle_recall(s,&v);
    focus_resident(&v,1);
    activate_focus(&v);
    village_tick(&v,.35f);
    village_frame(s,&v,2.85);
    Image recall=LoadImageFromScreen();
    for(int i=0;i<10;i++) village_tick(&v,.25f);
    village_frame(s,&v,5.35);
    Image dock=LoadImageFromScreen();
    bool ok=roam.data&&recall.data&&dock.data&&v.motion==AT_HOME&&v.last_open==1 && v.opens==1 &&
        ExportImage(roam,"village-roaming.png")&&ExportImage(recall,"village-recalling.png")&&
        ExportImage(dock,"village-home.png");
    UnloadImage(roam);UnloadImage(recall);UnloadImage(dock);
    printf("VILLAGE_RENDER %s roaming,recalling,home\n",ok?"PASS":"FAIL");
    return ok;
}
static void village_play(const Scene *s) {
    Village v=blank_village();
    Camera3D c=camera(); c.fovy=19.3f;
    while(!WindowShouldClose()) {
        if(IsKeyPressed(KEY_R)) toggle_recall(s,&v);
        if(IsKeyPressed(KEY_TAB)) focus_resident(&v,(v.focus+1)%VILLAGERS);
        for(int k=0;k<VILLAGERS;k++) if(IsKeyPressed(KEY_ONE+k)) focus_resident(&v,k);
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 m=GetMousePosition();
            int hit=-1;
            const int card_y=GetScreenHeight()-137;
            if (m.y>=card_y && m.y<card_y+62) {
                for(int i=0;i<VILLAGERS;i++) if(m.x>=42+184*i&&m.x<212+184*i)hit=i;
            } else if(m.y>=152&&m.y<card_y) hit=village_pick(s,&v,GetScreenToWorldRay(m,c));
            village_click(&v,hit,GetTime());
        }
        if(IsKeyPressed(KEY_ENTER))activate_focus(&v);
        village_tick(&v,fminf(GetFrameTime(),.1f));
        village_frame(s,&v,GetTime());
    }
}
