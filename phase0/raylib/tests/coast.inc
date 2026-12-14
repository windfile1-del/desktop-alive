// The two boxes conservatively contain the animated meshes. Check every
// triangle, not just each vertex: no triangle may bridge the gap at a cuff.
static BoundingBox triangle_bounds(const Mesh *m,int i) {
    const float *v=m->vertices+i*9;
    Vector3 a=coast_vertex(v),p=coast_vertex(v+3),q=coast_vertex(v+6);
    return (BoundingBox){Vector3Min(a,Vector3Min(p,q)),Vector3Max(a,Vector3Max(p,q))};
}
static const BoundingBox head_coat={{-.30f,-.32f,-.20f},{.30f,.435f,.23f}};
static const BoundingBox lower_leg={{-.1975f,-.535f,-.03f},{.1975f,-.229f,.15f}};
static bool inside_clearance(BoundingBox envelope,BoundingBox part) {
    const float eps=.00001f;
    return part.min.x>=envelope.min.x-eps && part.max.x<=envelope.max.x+eps &&
           part.min.y>=envelope.min.y-eps && part.max.y<=envelope.max.y+eps &&
           part.min.z>=envelope.min.z-eps && part.max.z<=envelope.max.z+eps;
}
static bool fits_envelopes(const Coast *set) {
    for (int i=SHOE;i<PARTS;i++) {
        const Mesh *m=&set->part[i].mesh;
        for (int j=0;j<m->triangleCount;j++) {
            BoundingBox t=triangle_bounds(m,j);
            if (i==SHOE) {
                t.min=Vector3Add(t.min,(Vector3){-.145f,-.455f,.06f});
                t.max=Vector3Add(t.max,(Vector3){.145f,-.41f,.06f});
            } else t.max.y+=.0225f;
            REQUIRE(inside_clearance(head_coat,t) || inside_clearance(lower_leg,t));
        }
    }
    return true;
}
static bool clear_of_scenery(const Coast *set,Vector3 p) {
    BoundingBox body={Vector3Add(p,head_coat.min),Vector3Add(p,head_coat.max)};
    BoundingBox feet={Vector3Add(p,lower_leg.min),Vector3Add(p,lower_leg.max)};
    // Ignore the sole's plane of contact (0.1 mm). The compass inlay on
    // MEADOW is a floor decal with an additional 5 mm depth offset.
    feet.min.y+=.0001f;
    BoundingBox all=body;
    all.min.y=feet.min.y;
    for (int k=LAND;k<=HOME_LIGHT;k++) {
        const Cast *c=&set->part[k];
        BoundingBox step=feet;
        if (k==MEADOW) step.min.y+=.005f;
        for (int j=0;j<c->mesh.triangleCount;j+=BATCH) {
            if (!CheckCollisionBoxes(c->bounds[j/BATCH],all)) continue;
            for (int t=j;t<j+BATCH && t<c->mesh.triangleCount;t++) {
                BoundingBox tri=triangle_bounds(&c->mesh,t);
                if (CheckCollisionBoxes(tri,body) || CheckCollisionBoxes(tri,step)) {
                    fprintf(stderr,"Coast overlap: group=%d triangle=%d pose=(%.4f %.4f %.4f)\n",
                            k,t,p.x,p.y,p.z);
                    return false;
                }
            }
        }
    }
    return true;
}
static bool coast_sweep(const Scene *s) {
    if (!s->coast) return true;
    REQUIRE(fits_envelopes(s->coast));
    const int sizes[][2]={{1920,1080},{1280,720},{850,560}};
    int patrol=0,returning=0,projected=0;
    for (int start=0;start<360;start++) {
        Village v=blank_village();
        v.life=start/30.;
        for (int i=0;i<VILLAGERS;i++) {
            Vector3 p=village_position(s,&v,i);
            REQUIRE(clear_of_scenery(s->coast,p));
            patrol++;
            p.y+=.13f;
            for (int k=0;k<3;k++) {
                int w=sizes[k][0],h=sizes[k][1];
                Vector2 m=GetWorldToScreenEx(p,village_camera(),w,h);
                REQUIRE(m.x>=0 && m.x<w && m.y>=152 && m.y<card_rect(0,h).y);
                m=(Vector2){floorf(m.x)+.5f,floorf(m.y)+.5f};
                const Ray ray=GetScreenToWorldRayEx(m,village_camera(),w,h);
                Probe world={ray,INFINITY},actor={ray,INFINITY};
                coast_world(&world,s->coast,false);
                coast_actor(&actor,s->coast,village_position(s,&v,i),i,v.life);
                // Exclude other actors here. Genuine overlapping residents can
                // be ambiguous; a foreground prop must not hide any patrol head.
                if (!(actor.depth+.0001f<world.depth)) {
                    fprintf(stderr,"Blocked patrol head: resident=%d frame=%d width=%d\n",i,start,w);
                    return false;
                }
                projected++;
            }
        }
        if (start%3) continue; // All 120 fixture phases; reversal uses the same lanes.
        toggle_recall(s,&v);
        for (int frame=0;frame<90;frame++) {
            village_tick(&v,1.f/30);
            for (int i=0;i<VILLAGERS;i++) {
                REQUIRE(clear_of_scenery(s->coast,village_position(s,&v,i)));
                returning++;
            }
        }
        REQUIRE(v.motion==AT_HOME);
        for (int i=0;i<VILLAGERS;i++) {
            Vector3 p=village_position(s,&v,i);
            p.y+=.13f;
            Vector2 m=GetWorldToScreenEx(p,village_camera(),850,560);
            REQUIRE(same_target(pick_at(s,&v,m,5.35,850,560),(Pick){WORLD,i}));
        }
    }
    printf("COAST_CLEARANCE PASS patrol=%d recall=%d head_rays=%d compact_home=3\n",
           patrol,returning,projected);
    return true;
}
