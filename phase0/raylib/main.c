#include "raylib.h"
#include "raymath.h"
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { Vector3 pos, size; Color color; } Box;
typedef struct { int phase; Vector3 home; } Resident;
typedef struct { Vector2 pos; int ticks; } Leg;
typedef struct { Box boxes[6]; Resident people[50]; Leg route[4]; int cycle; } Scene;
static const Color bg = {36, 51, 69, 255};
static const Color signature[] = {{255,225,154,255},{251,187,217,255},{129,226,210,255}};

static FILE *table(const char *dir, const char *name) {
    char path[1024], header[256];
    const int size = snprintf(path, sizeof(path), "%s/%s", dir, name);
    if (size < 0 || (size_t)size >= sizeof(path)) return NULL;
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return NULL; }
    if (!fgets(header, sizeof(header), f)) { fclose(f); return NULL; }
    return f;
}
static bool finished(FILE *f) {
    char line[256];
    return fgets(line, sizeof(line), f) == NULL && !ferror(f);
}
static bool read_scene(Scene *scene, const char *dir) {
    char line[256], name[48];
    FILE *f = table(dir, "scene.csv");
    if (!f) return false;
    for (size_t i = 0; i < 6; ++i) {
        Box *b = &scene->boxes[i];
        unsigned rgb;
        if (!fgets(line, sizeof(line), f) ||
            sscanf(line, "%47[^,],%f,%f,%f,%f,%f,%f,%6x", name, &b->pos.x, &b->pos.y,
                &b->pos.z, &b->size.x, &b->size.y, &b->size.z, &rgb) != 8) {
            fclose(f); return false;
        }
        b->color = GetColor((rgb << 8) | 255u);
    }
    bool valid = finished(f);
    fclose(f);
    if (!valid || !(f = table(dir, "route.csv"))) return false;
    for (size_t i = 0; i < 4; ++i) {
        Leg *leg = &scene->route[i];
        if (!fgets(line, sizeof(line), f) ||
            sscanf(line, "%f,%f,%d", &leg->pos.x, &leg->pos.y, &leg->ticks) != 3 ||
            leg->ticks < 1 || leg->ticks > 120) { fclose(f); return false; }
        scene->cycle += leg->ticks;
    }
    valid = finished(f);
    fclose(f);
    if (scene->cycle != 120 || !valid || !(f = table(dir, "residents.csv"))) return false;
    for (int i = 0; i < 50; ++i) {
        int id;
        Resident *r = &scene->people[i];
        if (!fgets(line, sizeof(line), f) ||
            sscanf(line, "%d,%d,%f,%f", &id, &r->phase, &r->home.x, &r->home.z) != 4 ||
            id != i + 1 || r->phase < 0 || r->phase >= scene->cycle) { fclose(f); return false; }
        r->home.y = .55f;
    }
    valid = finished(f);
    fclose(f);
    return valid;
}
static Vector3 route_at(const Scene *s, int tick, int phase) {
    int t = ((tick + phase) % s->cycle + s->cycle) % s->cycle;
    for (int i = 0; i < 4; ++i) {
        const Leg *a = &s->route[i], *b = &s->route[(i + 1) % 4];
        if (t < a->ticks) {
            Vector2 p = Vector2Lerp(a->pos, b->pos, (float)t / a->ticks);
            return (Vector3){p.x, .55f, p.y};
        }
        t -= a->ticks;
    }
    return (Vector3){0};
}
static Vector3 position_at(const Scene *s, int i, int tick, bool recalled) {
    return recalled ? s->people[i].home : route_at(s, tick, s->people[i].phase);
}
static bool close_vec(Vector3 a, Vector3 b) { return Vector3Distance(a, b) < .0001f; }
static bool self_test(const Scene *s, int count) {
    bool good = close_vec(route_at(s, 0, 0), (Vector3){-5,.55f,-.72f}) &&
        close_vec(route_at(s, 26, 0), (Vector3){0,.55f,-.72f}) &&
        close_vec(route_at(s, 60, 0), (Vector3){5,.55f,.72f});
    for (int i = 0; i < count; ++i) {
        good = good && close_vec(position_at(s, i, 0, false), position_at(s, i, 120, false));
        good = good && close_vec(position_at(s, i, 29, true), s->people[i].home);
    }
    printf("RAYLIB_FIXTURE %s residents=%d tests=fixture,route,recall\n", good ? "PASS":"FAIL", count);
    return good;
}
static Camera3D camera(void) {
    return (Camera3D){.position={11,14,14},.target={0,0,0},.up={0,1,0},
        .fovy=22,.projection=CAMERA_ORTHOGRAPHIC};
}
static void draw(const Scene *s, int count, int tick, bool recalled) {
    BeginDrawing();
    ClearBackground(bg);
    BeginMode3D(camera());
    for (int i = 0; i < 6; ++i)
        DrawCubeV(s->boxes[i].pos, s->boxes[i].size, s->boxes[i].color);
    for (int i = 0; i < count; ++i) {
        const Color c = i < 3 ? signature[i] : (Color){250,240,190,255};
        DrawCubeV(position_at(s, i, tick, recalled), (Vector3){.28f,.6f,.28f}, c);
    }
    EndMode3D();
    EndDrawing();
}
static Vector3 color_position(Camera3D c, const Scene *s, bool recalled) {
    const Vector2 p = GetWorldToScreen(position_at(s, 0, 0, recalled), c);
    return (Vector3){p.x,p.y,0};
}
static bool neighborhood(Image img, Vector3 p, Color want) {
    int cx = (int)p.x, cy = (int)p.y;
    for (int y = cy-6; y <= cy+6; ++y)
        for (int x = cx-6; x <= cx+6; ++x)
            if (x >= 0 && x < img.width && y >= 0 && y < img.height) {
                Color found = GetImageColor(img, x, y);
                if (abs(found.r-want.r)<8 && abs(found.g-want.g)<8 && abs(found.b-want.b)<8) return true;
            }
    return false;
}
static bool smoke(const Scene *s, int count) {
    const Camera3D c = camera();
    const Vector3 walking = color_position(c,s,false), home = color_position(c,s,true);
    draw(s,count,0,false);
    Image first = LoadImageFromScreen();
    draw(s,count,0,true);
    Image second = LoadImageFromScreen();
    const bool valid = first.data && second.data && neighborhood(first,walking,signature[0]) &&
        neighborhood(second,home,signature[0]) && !neighborhood(second,walking,signature[0]);
    if (valid) {
        bool saved_first = ExportImage(first,"raylib-walking.png");
        bool saved_second = ExportImage(second,"raylib-recalled.png");
        if (!saved_first || !saved_second) {
            UnloadImage(first); UnloadImage(second); return false;
        }
    }
    UnloadImage(first); UnloadImage(second);
    printf("RAYLIB_PIXELS %s residents=%d\n", valid ? "PASS":"FAIL", count);
    return valid;
}
#include "village.inc"

int main(int argc, char **argv) {
    const char *dir = "godot";
    bool checks = false, graphics_smoke = false, village = false, village_test = false, gallery = false;
    int count = 3;
    for (int i=1; i<argc; ++i) {
        if (strcmp(argv[i], "--self-test")==0) checks=true;
        else if (strcmp(argv[i], "--graphics-smoke")==0) graphics_smoke=true;
        else if (strcmp(argv[i], "--village")==0) village=true;
        else if (strcmp(argv[i], "--village-test")==0) village_test=true;
        else if (strcmp(argv[i], "--village-gallery")==0) gallery=true;
        else if (strcmp(argv[i], "--fixture")==0 && i+1<argc) dir=argv[++i];
        else if (strcmp(argv[i], "--residents=3")==0) count=3;
        else if (strcmp(argv[i], "--residents=30")==0) count=30;
        else if (strcmp(argv[i], "--residents=50")==0) count=50;
        else { fprintf(stderr,"Unknown argument: %s\n",argv[i]); return 2; }
    }
    Scene scene = {0};
    if (!read_scene(&scene, dir)) { fprintf(stderr,"Invalid fixture: %s\n",dir); return 2; }
    if (checks) return self_test(&scene,count) ? 0 : 1;
    if (village_test) return village_check(&scene) ? 0 : 1;
    if (village) SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(village ? 1280:1920,village ? 720:1080,"Desktop Alive - Raylib");
    if (!IsWindowReady()) return 3;
    SetTargetFPS(30);
    if (gallery || village) {
        if (village) SetWindowMinSize(850,560);
        const bool passed = gallery ? village_gallery(&scene) : (village_play(&scene), true);
        CloseWindow(); return passed ? 0 : 1;
    }
    if (graphics_smoke) {
        const bool passed = smoke(&scene,count);
        CloseWindow(); return passed ? 0 : 1;
    }
    bool paused = false, recalled = false;
    double seconds = 0.0;
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_P)) paused = !paused;
        if (IsKeyPressed(KEY_R)) recalled = !recalled;
        if (paused) { PollInputEvents(); WaitTime(.015); continue; }
        seconds = fmod(seconds + fmin(GetFrameTime(), .1f), 12.0);
        draw(&scene,count,(int)(seconds*10),recalled);
    }
    CloseWindow();
    return 0;
}
