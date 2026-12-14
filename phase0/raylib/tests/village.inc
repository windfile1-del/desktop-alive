// Deterministic event replay through the same HUD, ray and gesture path as --village.
#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr,"Village check %s:%d: %s\n",__FILE__,__LINE__,#expr); return false; \
} } while (0)

static MouseFrame mouse_at(Vector2 point) {
    return (MouseFrame){.point=point,.width=850,.height=560,.focused=true};
}
static void tap(const Scene *s,Village *v,Vector2 point,double time) {
    MouseFrame m=mouse_at(point);
    m.pressed=m.down=true;
    village_input(s,v,m,0,time);
    m.pressed=m.down=false;
    m.released=true;
    village_input(s,v,m,0,time+.02);
}
static bool gestures(const Scene *s) {
    Village v=blank_village();
    const Vector2 card={78,450},other={270,450},miss={37,446};
    Vector3 head=village_position(s,&v,0);
    head.y+=.13f;
    const Vector2 world=GetWorldToScreenEx(head,village_camera(),850,560);
    REQUIRE(same_target(pick_at(s,&v,card,0,850,560),(Pick){CARD,0}));
    REQUIRE(same_target(pick_at(s,&v,world,0,850,560),(Pick){WORLD,0}));
    REQUIRE(pick_at(s,&v,(Vector2){42,423},0,850,560).surface==EMPTY);
    tap(s,&v,card,0);
    tap(s,&v,world,.1);
    tap(s,&v,card,.2);
    REQUIRE(v.opens==0 && v.focus==0);
    tap(s,&v,(Vector2){149,450},.3); // Same card, too far away.
    tap(s,&v,other,.4);
    tap(s,&v,card,.5);
    tap(s,&v,card,.9); // Outside the time window.
    tap(s,&v,miss,.95);
    tap(s,&v,card,1);
    REQUIRE(v.opens==0);
    MouseFrame m=mouse_at(card);
    m.pressed=m.down=true;
    village_input(s,&v,m,0,1.05);
    m.pressed=false;
    m.point.x+=12;
    village_input(s,&v,m,0,1.07);
    m.point=card; m.down=false; m.released=true;
    village_input(s,&v,m,0,1.09);
    tap(s,&v,card,1.12);
    REQUIRE(v.opens==0);
    m=mouse_at(card); m.focused=false;
    village_input(s,&v,m,0,1.13);
    tap(s,&v,card,1.14);
    village_key(s,&v,KEY_TAB);
    REQUIRE(v.focus==1);
    tap(s,&v,card,1.16);
    village_key(s,&v,KEY_ONE);
    tap(s,&v,card,1.20);
    REQUIRE(v.opens==0);
    tap(s,&v,(Vector2){79,452},1.30);
    tap(s,&v,card,1.40);
    REQUIRE(v.opens==1 && v.last_open==0);
    tap(s,&v,world,1.50);
    tap(s,&v,world,1.60);
    REQUIRE(v.opens==2 && v.last_open==0);
    tap(s,&v,world,1.70);
    m=mouse_at(world); m.pressed=m.down=true;
    village_input(s,&v,m,0,1.75);
    village_tick(&v,1.f); // The actor moved out from under the held button.
    m.pressed=m.down=false; m.released=true;
    village_input(s,&v,m,0,1.85);
    REQUIRE(v.opens==2 && v.previous.target.surface==EMPTY);
    village_key(s,&v,KEY_R);
    village_key(s,&v,KEY_THREE);
    village_key(s,&v,KEY_ENTER);
    REQUIRE(v.opens==3 && v.last_open==2 && v.motion==RECALLING);
    puts("VILLAGE_GESTURES PASS cross_surface=0 drag=0 focus_loss=0 keyboard_reset=0 valid_pairs=2");
    return true;
}
static bool occlusion(const Scene *s) {
    Village v=blank_village();
    const Vector3 p=village_position(s,&v,0);
    Ray ray={{p.x,5,p.z},{0,-1,0}};
    REQUIRE(village_pick(s,&v,ray,0)==0);
    ray.position.x+=.32f; // Inside old proxy box, outside the visible head.
    REQUIRE(village_pick(s,&v,ray,0)==-1);
    v.motion=AT_HOME;
    for (int i=0;i<VILLAGERS;i++) v.trips[i].points[3]=home_position(i);
    for (int i=0;i<2;i++) {
        const float x=house_pos[0].x+i*1.5f; // Wall, then overhanging roof.
        v.trips[0].points[3]=standing((Vector3){x,0,house_pos[0].z});
        ray.position=(Vector3){x,5,house_pos[0].z};
        REQUIRE(village_pick(s,&v,ray,0)==-1);
    }
    v.trips[0].points[3]=standing((Vector3){0});
    REQUIRE(village_pick(s,&v,(Ray){{0,.55f,2},{0,0,-1}},0)==-1); // Near rail.
    ray.position=(Vector3){0,5,0};
    REQUIRE(village_pick(s,&v,ray,0)==0);
    v.trips[1].points[3]=standing((Vector3){.0005f,0,0});
    REQUIRE(village_pick(s,&v,ray,0)==-1); // Ambiguous, never use iteration order.
    return true;
}
static bool lane_sweep(const Scene *s) {
    const float dt=1.f/30;
    for (int start=0;start<360;start++) {
        Village v=blank_village();
        v.life=start/30.;
        for (int direction=0;direction<2;direction++) {
            toggle_recall(s,&v);
            for (int frame=0;frame<90;frame++) {
                Vector3 p[VILLAGERS];
                for (int i=0;i<VILLAGERS;i++) p[i]=village_position(s,&v,i);
                village_tick(&v,dt);
                for (int i=0;i<VILLAGERS;i++) {
                    const Vector3 next=village_position(s,&v,i);
                    REQUIRE(distance_xz(next,p[i])<=village_speed*dt+.0001f);
                    p[i]=next;
                    if (fabsf(next.x)<.5f)
                        REQUIRE(fabsf(next.z)<=.7201f && fabsf(next.y-.535f-bridge_top)<.0001f);
                    for (int j=0;j<i;j++) {
                        // Entire head + face + eyes: width .60 and depth < .44.
                        REQUIRE(fabsf(next.x-p[j].x)>=.60f || fabsf(next.z-p[j].z)>=.44f);
                    }
                }
            }
            REQUIRE(v.motion==(direction ? ROAMING : AT_HOME));
        }
    }
    puts("VILLAGE_LANES PASS fixture_starts=120 extra_starts=240 frames=64800 intersections=0");
    return true;
}
static bool toggle_in_place(const Scene *s,Village *v,VillageMotion expected) {
    Vector3 before[VILLAGERS];
    for (int i=0;i<VILLAGERS;i++) before[i]=village_position(s,v,i);
    toggle_recall(s,v);
    bool good=v->motion==expected;
    for (int i=0;i<VILLAGERS;i++) good=good && close_vec(before[i],village_position(s,v,i));
    return good;
}
#include "coast.inc"
static bool village_check(const Scene *s) {
    REQUIRE(coast_sweep(s));
    REQUIRE(gestures(s));
    REQUIRE(occlusion(s));
    REQUIRE(lane_sweep(s));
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
    tap(s,&v,(Vector2){442,450},3);
    tap(s,&v,(Vector2){442,450},3.12);
    tap(s,&v,(Vector2){442,450},3.18);
    good=good && v.opens==2 && v.last_open==2;
    tap(s,&v,(Vector2){12,450},3.20);
    tap(s,&v,(Vector2){442,450},3.30);
    good=good && v.opens==2;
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
            if (before[i].x<0 && next.x>=0 && fabsf(next.z)<=.6201f) crossed_bridge=true;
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
static bool matches(Color a,Color b) {
    return a.r==b.r && a.g==b.g && a.b==b.b;
}
static bool visible_picks(const Scene *s) {
    Village v=blank_village();
    v.life=7.9; // Former three-way pileup.
    toggle_recall(s,&v);
    for (int i=0;i<20;i++) village_tick(&v,1.f/30);
    const double shown=7.9+20./30;
    village_frame(s,&v,shown,village_camera());
    Image image=LoadImageFromScreen();
    REQUIRE(image.data);
    int pixels[VILLAGERS]={0},wrong=0,missed=0;
    for (int y=152;y<card_rect(0,image.height).y;y++) {
        for (int x=0;x<image.width;x++) {
            Color color=GetImageColor(image,x,y);
            for (int i=0;i<VILLAGERS;i++) {
                if (!matches(color,signature[i])) continue;
                const Pick hit=pick_at(s,&v,(Vector2){x,y},shown,image.width,image.height);
                pixels[i]++;
                if (hit.surface==EMPTY) missed++;
                else if (hit.surface!=WORLD || hit.id!=i) wrong++;
            }
        }
    }
    const bool saved=ExportImage(image,"village-crossing.png");
    UnloadImage(image);
    printf("VILLAGE_VISIBLE start=7.90 frame=20 head_pixels=%d,%d,%d wrong=%d missed=%d\n",
        pixels[0],pixels[1],pixels[2],wrong,missed);
    REQUIRE(saved && wrong==0 && missed==0);
    for (int i=0;i<VILLAGERS;i++) REQUIRE(pixels[i]>0);
    return true;
}
static bool highlight(const Scene *s,Village v,Camera3D view,const char *name) {
    v.focus=-1;
    village_frame(s,&v,3,view);
    Image plain=LoadImageFromScreen();
    v.focus=0;
    village_frame(s,&v,3,view);
    Image focused=LoadImageFromScreen();
    REQUIRE(plain.data && focused.data);
    int changed=0;
    for (int y=152;y<card_rect(0,plain.height).y;y++)
        for (int x=0;x<plain.width;x++)
            if (!matches(GetImageColor(plain,x,y),GetImageColor(focused,x,y))) changed++;
    printf("VILLAGE_RING %s changed_world_pixels=%d\n",name,changed);
    const bool saved=ExportImage(focused,name);
    UnloadImage(plain);
    UnloadImage(focused);
    REQUIRE(saved && changed>5);
    return true;
}
static bool check_footer(const Scene *s,Village *v,int w,int h,const char *file) {
    if (w!=GetScreenWidth() || h!=GetScreenHeight()) {
        SetWindowSize(w,h);
        PollInputEvents();
    }
    REQUIRE(GetScreenWidth()==w && GetScreenHeight()==h);
    for (int i=0;i<VILLAGERS;i++) {
        const Footer f=footer(w,h,preview(i));
        REQUIRE(!CheckCollisionRecs(f.keys,f.notice));
        const Rectangle line[]={f.keys,f.notice};
        for (int j=0;j<2;j++) {
            REQUIRE(line[j].x>=0 && line[j].x+line[j].width<=w && line[j].y+line[j].height<=h);
            REQUIRE(line[j].y>=card_rect(0,h).y+card_rect(0,h).height);
        }
    }
    village_frame(s,v,5.35,village_camera());
    Image result=LoadImageFromScreen();
    REQUIRE(result.data && result.width==w && result.height==h);
    const bool saved=ExportImage(result,file);
    UnloadImage(result);
    REQUIRE(saved);
    printf("VILLAGE_HUD PASS %dx%d messages=3\n",w,h);
    return true;
}
static bool world_signals(const Scene *s,Village v,Image roaming) {
    if (!s->world.count) return true;
    REQUIRE(roaming.data);
    // The same pose, timestamp and camera on both sides of R. Only the
    // declared signal colors should change in the unobscured scene region.
    village_key(s,&v,KEY_R);
    village_frame(s,&v,2.5,village_camera());
    Image lit=LoadImageFromScreen();
    REQUIRE(lit.data && lit.width==roaming.width && lit.height==roaming.height);
    int changed=0,unexpected=0;
    for (int y=152;y<lit.height-167;y++) {
        for (int x=0;x<lit.width;x++) {
            const Color a=GetImageColor(roaming,x,y),b=GetImageColor(lit,x,y);
            if (matches(a,b)) continue;
            bool declared=false;
            for (int i=0;i<s->world.count;i++) {
                const Color *ink=s->world.pieces[i].ink;
                if (matches(a,ink[0]) && matches(b,ink[1])) { declared=true; break; }
            }
            if (declared) changed++;
            else unexpected++;
        }
    }
    printf("WORLD_SIGNAL changed=%d unexpected=%d\n",changed,unexpected);
    const bool saved=ExportImage(lit,"village-signal.png");
    UnloadImage(lit);
    REQUIRE(saved && changed>0 && unexpected==0);
    return true;
}
static bool village_gallery(const Scene *s) {
    Village v=blank_village();
    v.life=2.5;
    village_frame(s,&v,2.5,village_camera());
    Image roam=LoadImageFromScreen();
    if (s->coast) {
        Camera3D detail=village_camera();
        const Vector3 offset={-3.7f,-.17f,1.18f};
        detail.position=Vector3Add(detail.position,offset);
        detail.target=Vector3Add(detail.target,offset);
        detail.fovy=11.6f;
        village_frame(s,&v,2.5,detail);
        Image image=LoadImageFromScreen();
        REQUIRE(image.data);
        const bool saved=ExportImage(image,"village-detail.png");
        UnloadImage(image);
        REQUIRE(saved);
    }
    REQUIRE(world_signals(s,v,roam));
    toggle_recall(s,&v);
    focus_resident(&v,1);
    activate_focus(&v);
    village_tick(&v,.35f);
    village_frame(s,&v,2.85,village_camera());
    Image recall=LoadImageFromScreen();
    for(int i=0;i<12;i++) village_tick(&v,.25f);
    village_frame(s,&v,5.35,village_camera());
    Image dock=LoadImageFromScreen();
    bool ok=roam.data&&recall.data&&dock.data&&v.motion==AT_HOME&&v.last_open==1 && v.opens==1 &&
        ExportImage(roam,"village-roaming.png")&&ExportImage(recall,"village-recalling.png")&&
        ExportImage(dock,"village-home.png");
    UnloadImage(roam);UnloadImage(recall);UnloadImage(dock);
    REQUIRE(ok);
    REQUIRE(visible_picks(s));
    Village bridge=blank_village();
    bridge.life=2.6;
    Camera3D lower=village_camera();
    lower.position.y=7.f;
    REQUIRE(highlight(s,bridge,village_camera(),"village-bridge.png"));
    REQUIRE(highlight(s,bridge,lower,"village-bridge-low.png"));
    REQUIRE(highlight(s,v,village_camera(),"village-pad.png"));
    REQUIRE(highlight(s,v,lower,"village-pad-low.png"));
    REQUIRE(check_footer(s,&v,1920,1080,"village-wide.png"));
    REQUIRE(check_footer(s,&v,1280,720,"village-medium.png"));
    REQUIRE(check_footer(s,&v,850,560,"village-compact.png"));
    printf("VILLAGE_RENDER %s roaming,recalling,home\n",ok?"PASS":"FAIL");
    return ok;
}

#undef REQUIRE
