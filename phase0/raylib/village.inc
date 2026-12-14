// Desktop Alive interaction sketch. Kept separate from the benchmark route.
enum { VILLAGERS=3, TRIP_POINTS=4, LEGS=TRIP_POINTS-1 };
typedef enum { ROAMING, RECALLING, AT_HOME, REJOINING } VillageMotion;
typedef struct {
    Vector3 points[TRIP_POINTS];
    float lengths[LEGS];
} VillageTrip;
typedef enum { EMPTY, CARD, WORLD } PickSurface;
typedef struct { PickSurface surface; int id; } Pick;
typedef struct { Pick target; Vector2 point; double time; } Click;
typedef struct {
    VillageTrip trips[VILLAGERS];
    float leg_end[LEGS], progress;
    double life;
    Click press, previous;
    int focus, last_open, opens;
    VillageMotion motion;
} Village;

static const char *villagers[VILLAGERS] = {"Tinker", "Archivist", "Scout"};
static const char *destinations[VILLAGERS] = {"Workshop", "Library", "Lookout"};
static const char *roles[VILLAGERS] = {"DEV TOOLS", "DOCUMENTS", "BROWSER"};
static const Color paper = {246,229,192,255};
static const Color muted = {165,185,182,255};
static const Color wood = {126,86,65,255};

// Walkable tops are used by the mesh, the soles, and the highlight. Treat the
// narrow gaps between planks as continuous, and step up before a sole clips.
static const float island_top=.005f, path_top=.030f, pad_top=.0715f, bridge_top=.233f;
static const float board_width=.159f, board_stride=.183f, bridge_start=-1.f;
enum { PLANKS=12 };
static float ground(float x,float z,float rx,float rz) {
    if (x+rx>=bridge_start-board_width*.5f &&
        x-rx<=bridge_start+(PLANKS-1)*board_stride+board_width*.5f && fabsf(z)<=1.06f+rz)
        return bridge_top;
    const float dx=fabsf(fabsf(x)-4.5f);
    if (dx<=2.f+rx && fabsf(z-2.4f)<=.865f+rz) return pad_top;
    if (dx<=3.975f+rx && fabsf(z)<=.88f+rz) return path_top;
    return island_top;
}
static Vector3 standing(Vector3 p) {
    p.y=ground(p.x,p.z+.06f,.1975f,.09f)+.535f;
    return p;
}
static float distance_xz(Vector3 a,Vector3 b) { return hypotf(a.x-b.x,a.z-b.z); }
static Vector3 base_position(const Scene *s,int i,double time) {
    const double t=fmod(time,12.0)*10.0;
    return standing(Vector3Lerp(route_at(s,(int)t,s->people[i].phase),
        route_at(s,(int)t+1,s->people[i].phase),(float)(t-(int)t)));
}
static Vector3 home_position(int i) {
    const Vector3 places[]={{-5.25f,0,2.4f},{5.5f,0,2.3f},{-3.5f,0,3.1f}};
    return standing(places[i]);
}
static Vector3 village_position(const Scene *s,const Village *v,int i) {
    if (v->motion==ROAMING) return base_position(s,i,v->life);
    const VillageTrip *trip=&v->trips[i];
    float start=0;
    for (int leg=0;leg<LEGS;leg++) {
        if (v->progress<v->leg_end[leg]) {
            const float length=trip->lengths[leg];
            const float fraction=length>0 ? fminf(1,(v->progress-start)/length) : 1;
            return standing(Vector3Lerp(trip->points[leg],trip->points[leg+1],fraction));
        }
        start=v->leg_end[leg];
    }
    return trip->points[TRIP_POINTS-1];
}
static void plan_recall(const Scene *s,Village *v) {
    // Keep the initial depth ordering while lining up. All three must be in
    // their own lane before crossing, and at their own home X before turning.
    // One shared distance (including waits) also makes reversals exact.
    Vector3 patrol[VILLAGERS];
    float longest[LEGS]={0};
    for (int i=0;i<VILLAGERS;i++) patrol[i]=base_position(s,i,v->life);
    for (int i=0;i<VILLAGERS;i++) {
        int rank=0;
        for (int j=0;j<VILLAGERS;j++) {
            if (patrol[j].z<patrol[i].z || (patrol[j].z==patrol[i].z && j<i)) rank++;
        }
        const float lane=(rank-1)*.62f;
        const Vector3 home=home_position(i);
        VillageTrip *trip=&v->trips[i];
        trip->points[0]=patrol[i];
        trip->points[1]=(Vector3){patrol[i].x,0,lane};
        trip->points[2]=(Vector3){home.x,0,lane};
        trip->points[3]=home;
        for (int leg=0;leg<LEGS;leg++) {
            trip->lengths[leg]=distance_xz(trip->points[leg],trip->points[leg+1]);
            longest[leg]=fmaxf(longest[leg],trip->lengths[leg]);
        }
    }
    v->progress=0;
    for (int leg=0;leg<LEGS;leg++)
        v->leg_end[leg]=(leg ? v->leg_end[leg-1] : 0)+longest[leg];
}
static void toggle_recall(const Scene *s,Village *v) {
    if (v->motion==ROAMING) plan_recall(s,v);
    v->motion=(v->motion==RECALLING || v->motion==AT_HOME) ? REJOINING : RECALLING;
}
static const float village_speed=5.3f;
static void village_tick(Village *v,float dt) {
    if (v->motion==ROAMING) v->life+=dt;
    else if (v->motion==RECALLING) {
        v->progress=fminf(v->progress+dt*village_speed,v->leg_end[LEGS-1]);
        if (v->progress>=v->leg_end[LEGS-1]) v->motion=AT_HOME;
    } else if (v->motion==REJOINING) {
        v->progress-=dt*village_speed;
        if (v->progress<=0) {
            v->life-=v->progress/village_speed;
            v->progress=0;
            v->motion=ROAMING;
        }
    }
}
static Village blank_village(void) {
    return (Village){.focus=-1,.last_open=-1};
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
static bool same_target(Pick a,Pick b) {
    return a.surface!=EMPTY && a.surface==b.surface && a.id==b.id;
}
static void reset_clicks(Village *v) {
    v->press=(Click){0};
    v->previous=(Click){0};
}
static void village_key(const Scene *s,Village *v,int key) {
    reset_clicks(v);
    if (key==KEY_R) toggle_recall(s,v);
    else if (key==KEY_TAB) focus_resident(v,(v->focus+1)%VILLAGERS);
    else if (key>=KEY_ONE && key<KEY_ONE+VILLAGERS) focus_resident(v,key-KEY_ONE);
    else if (key==KEY_ENTER) activate_focus(v);
}
static void village_pointer(Village *v,Pick hit,Vector2 at,double now,bool pressed,bool released) {
    const double window=.34;
    const float slop=6.f; // Logical window pixels.
    if (pressed) {
        if (hit.surface==EMPTY || hit.id<0 || hit.id>=VILLAGERS) {
            reset_clicks(v);
            return;
        }
        if (v->press.target.surface!=EMPTY) reset_clicks(v);
        v->press=(Click){hit,at,now};
        focus_resident(v,hit.id);
    }
    if (v->press.target.surface==EMPTY) return;
    // Track the whole drag, not only its endpoint. A moving or covered target
    // must still be visible under the pointer when the button comes up.
    if (!same_target(hit,v->press.target) || Vector2Distance(at,v->press.point)>slop ||
        now<v->press.time || now-v->press.time>window) {
        reset_clicks(v);
        return;
    }
    if (!released) return;
    const double elapsed=v->press.time-v->previous.time;
    if (same_target(hit,v->previous.target) && elapsed>=0 && elapsed<=window &&
        Vector2Distance(v->previous.point,v->press.point)<=slop) {
        activate_focus(v);
        reset_clicks(v);
    } else {
        v->previous=v->press;
        v->press=(Click){0};
    }
}

#include "village_draw.inc"

typedef struct {
    Vector2 point;
    int width,height;
    bool focused,interrupted,pressed,down,released;
} MouseFrame;
static void village_input(const Scene *s,Village *v,MouseFrame m,double shown,double now) {
    if (!m.focused || m.interrupted) { reset_clicks(v); return; }
    if (!m.pressed && v->press.target.surface==EMPTY) return;
    if (!m.released && !m.down) { reset_clicks(v); return; }
    const Pick target=pick_at(s,v,m.point,shown,m.width,m.height);
    village_pointer(v,target,m.point,now,m.pressed,m.released);
}
static void village_play(const Scene *s) {
    Village v=blank_village();
    double shown=GetTime();
    while(!WindowShouldClose()) {
        // Input belongs to the last visible pose, not the next animation tick.
        const double now=GetTime();
        MouseFrame m={
            .point=GetMousePosition(),.width=GetScreenWidth(),.height=GetScreenHeight(),
            .focused=IsWindowFocused(),
            .interrupted=IsWindowResized() || !IsCursorOnScreen() ||
                IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE),
            .pressed=IsMouseButtonPressed(MOUSE_BUTTON_LEFT),
            .down=IsMouseButtonDown(MOUSE_BUTTON_LEFT),
            .released=IsMouseButtonReleased(MOUSE_BUTTON_LEFT)
        };
        for (int key=GetKeyPressed();key;key=GetKeyPressed()) {
            if (m.focused) village_key(s,&v,key);
            m.interrupted=true;
        }
        village_input(s,&v,m,shown,now);
        village_tick(&v,fminf(GetFrameTime(),.1f));
        shown=now;
        village_frame(s,&v,shown,village_camera());
    }
}

#include "tests/village.inc"
