// Drive only the dedicated Null-backend test executable through its --village loop.
#include "raylib.h"
#include <stdio.h>
// IDs from the pinned raylib 5.5 AutomationEventType (rcore.c, not a public enum).
enum { KEY_UP_EVENT=1, KEY_DOWN_EVENT=2, BUTTON_UP_EVENT=5, BUTTON_DOWN_EVENT=6, MOVE_EVENT=7 };
static int frame;
static void event(int type,int a,int b) {
    PlayAutomationEvent((AutomationEvent){.type=(unsigned)type,.params={a,b}});
}
// GLFW Null has no OS cursor-enter events; supply only presence and frame ticks.
bool __wrap_IsCursorOnScreen(void) {return true;}
double __wrap_GetTime(void) {return frame/30.;}
float __wrap_GetFrameTime(void) {return 1.f/30;}
bool __wrap_WindowShouldClose(void) {
    frame++;
    // Recall, let everyone settle, then switch from a card to the same actor.
    if (frame==1) event(KEY_DOWN_EVENT,KEY_R,0);
    if (frame==2) event(KEY_UP_EVENT,KEY_R,0);
    if (frame==91 || frame==113 || frame==115 || frame==119) event(MOVE_EVENT,85,GetScreenHeight()-110);
    if (frame==94) {
        Camera3D view={.position={11,14,14},.up={0,1,0},.fovy=19.3f,.projection=CAMERA_ORTHOGRAPHIC};
        Vector2 p=GetWorldToScreen((Vector3){-5.25f,.7365f,2.4f},view);
        event(MOVE_EVENT,(int)p.x,(int)p.y);
    }
    // Two presses on Archivist, then a keyboard activation and a canceled drag.
    if (frame==100) event(MOVE_EVENT,270,GetScreenHeight()-110);
    if (frame==116) event(MOVE_EVENT,120,GetScreenHeight()-110);
    if (frame==117) event(MOVE_EVENT,85,GetScreenHeight()-110);
    if (frame==91||frame==94||frame==97||frame==100||frame==103||frame==113||frame==115||frame==119)
        event(BUTTON_DOWN_EVENT,MOUSE_BUTTON_LEFT,0);
    if (frame==92||frame==95||frame==98||frame==101||frame==104||frame==114||frame==118||frame==120)
        event(BUTTON_UP_EVENT,MOUSE_BUTTON_LEFT,0);
    if (frame==106) event(KEY_DOWN_EVENT,KEY_THREE,0);
    if (frame==107) event(KEY_UP_EVENT,KEY_THREE,0);
    if (frame==109) event(KEY_DOWN_EVENT,KEY_ENTER,0);
    if (frame==110) event(KEY_UP_EVENT,KEY_ENTER,0);
    if (frame>90) printf("PLAY frame=%d\n",frame);
    return frame==122;
}
