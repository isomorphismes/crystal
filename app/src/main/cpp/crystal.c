#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "crystal_frame.h"
#include "crystal_model.h"
#include "crystal_render.h"
#include "crystal_growth.h"
#include "crystal_growth_surface.h"
#include "crystal_surface_shader.h"
#if defined(__ANDROID__)
#include <unistd.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <android/input.h>
#include <android_native_app_glue.h>
extern struct android_app *GetAndroidApp(void);
extern FILE *__real_fopen(const char *path,const char *mode);
#endif

#include "crystal_preset.h"

#ifndef CRYSTAL_KIND
#define CRYSTAL_KIND 0
#endif

#ifndef CRYSTAL_TITLE
#define CRYSTAL_TITLE "Crystal"
#endif

#ifndef CRYSTAL_EMULATOR_TEST
#define CRYSTAL_EMULATOR_TEST 0
#endif

#define MAX_NET_NODES 160
#define MAX_NET_FACETS 192
#define MAX_FACET_NODES 4
#define MAX_TRIANGLES 512
#define MAX_NET_EDGES (MAX_NET_FACETS * MAX_FACET_NODES)
#ifndef CRYSTAL_SOURCE_COMMIT
#define CRYSTAL_SOURCE_COMMIT "UNKNOWN"
#endif
#ifndef CRYSTAL_PACKAGE_ID
#define CRYSTAL_PACKAGE_ID "UNKNOWN"
#endif

#if defined(__ANDROID__)
/* Preserve legacy Bismuth bytes. Its old cubed-sphere indices cannot
 * identify the new polar deposition cells. Other checkpoints stay valid. */
#define GROWTH_STATE_FILE ((GrowthMaterial)CRYSTAL_KIND==GROWTH_BISMUTH ? "crystal-basal.state" : "crystal-growth.state")
static CrystalGrowth *persistent_growth;
static CrystalViewer *persistent_view;
static bool discard_elapsed;
static void (*previous_android_command)(struct android_app *,int32_t);
static int32_t (*previous_android_input)(struct android_app *,AInputEvent *);
static bool suspended;
static ViewInput pending[64];
static int pending_count;
static void cancel_inputs(void) {
    pending[0]=(ViewInput){.phase=VIEW_CANCEL};
    pending_count=1;
}
/* Raylib polls the Android queue at EndDrawing. Capture each transition,
   including DOWN and UP in the same frame, after raylib maps coordinates. */
static int32_t crystal_android_input(struct android_app *app,AInputEvent *event) {
    int32_t result=previous_android_input ? previous_android_input(app,event) : 0;
    if(AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION ||
       !(AInputEvent_getSource(event)&AINPUT_SOURCE_CLASS_POINTER)) return result;
    int action=AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;
    if(suspended || action==AMOTION_EVENT_ACTION_CANCEL || pending_count==64) {
        cancel_inputs();
        return result;
    }
    if(action!=AMOTION_EVENT_ACTION_DOWN && action!=AMOTION_EVENT_ACTION_UP &&
       action!=AMOTION_EVENT_ACTION_POINTER_DOWN && action!=AMOTION_EVENT_ACTION_POINTER_UP &&
       action!=AMOTION_EVENT_ACTION_MOVE) return result;
    int count=GetTouchPointCount();
    ViewInput input={.phase=VIEW_MOVE,.count=count,.id=-1,.other=-1};
    if(action==AMOTION_EVENT_ACTION_DOWN) input.phase=VIEW_DOWN;
    if(action==AMOTION_EVENT_ACTION_UP) {
        input.phase=VIEW_UP;
        input.id=AMotionEvent_getPointerId(event,0);
        /* The pinned backend retains the last mapped position on ACTION_UP. */
        input.position=GetTouchPosition(0);
    } else if(count>0) {
        input.id=GetTouchPointId(0);
        input.position=GetTouchPosition(0);
    }
    if(count>1) { input.other=GetTouchPointId(1); input.second=GetTouchPosition(1); }
    pending[pending_count++]=input;
    return result;
}
static bool checkpoint_growth(struct android_app *app) {
    if(!persistent_growth || !app || !app->activity || !app->activity->internalDataPath) return false;
    char temporary[4096],destination[4096];
    int first=snprintf(temporary,sizeof(temporary),"%s/%s.tmp",app->activity->internalDataPath,GROWTH_STATE_FILE);
    int second=snprintf(destination,sizeof(destination),"%s/%s",app->activity->internalDataPath,GROWTH_STATE_FILE);
    if(first<0 || second<0 || (size_t)first>=sizeof(temporary) || (size_t)second>=sizeof(destination)) return false;
    CrystalGrowth checkpoint=*persistent_growth;
    if(persistent_view) checkpoint.paused=persistent_view->paused;
    FILE *file=__real_fopen(temporary,"w");
    if(!file) return false;
    bool saved=growth_save(file,&checkpoint);
    if(saved && persistent_view) saved=viewer_save(file,persistent_view);
    if(fflush(file)!=0 || fsync(fileno(file))!=0) saved=false;
    if(fclose(file)!=0) saved=false;
    if(saved && rename(temporary,destination)==0) return true;
    remove(temporary); return false;
}
static void crystal_android_command(struct android_app *app,int32_t command) {
    if(command==APP_CMD_PAUSE || command==APP_CMD_STOP) suspended=true;
    if(command==APP_CMD_RESUME) suspended=false;
    if(suspended || command==APP_CMD_LOST_FOCUS) {
        cancel_inputs();
        discard_elapsed=true;
    }
    if(command==APP_CMD_SAVE_STATE || command==APP_CMD_PAUSE || command==APP_CMD_LOST_FOCUS || command==APP_CMD_STOP)
        if(!checkpoint_growth(app)) __android_log_write(ANDROID_LOG_ERROR,"CrystalState","simulation checkpoint failed; previous checkpoint retained");
    if(previous_android_command) previous_android_command(app,command);
}
static void restore_growth(CrystalGrowth *growth,CrystalViewer *view) {
    struct android_app *app=GetAndroidApp();
    if(!app || !app->activity || !app->activity->internalDataPath) return;
    char path[4096];
    int size=snprintf(path,sizeof(path),"%s/%s",app->activity->internalDataPath,GROWTH_STATE_FILE);
    if(size<0 || (size_t)size>=sizeof(path)) return;
    FILE *file=__real_fopen(path,"r");
    if(!file) return;
    CrystalGrowth restored;
    GrowthMetrics stats;
    if(growth_load(file,&restored) && restored.law.material==(GrowthMaterial)CRYSTAL_KIND &&
       growth_validate(&restored,&stats)) {
        *growth=restored;
        view->paused=restored.paused;
        viewer_seed(view,(float)stats.maximum_radius,GetScreenWidth(),GetScreenHeight());
        viewer_restore(file,view);
    } else __android_log_write(ANDROID_LOG_ERROR,"CrystalState","checkpoint rejected; seed retained");
    fclose(file);
}
#endif

static void json_safe(const char *input, char *output, size_t capacity) {
    size_t used=0;
    for (size_t i=0; input[i] && used+2<capacity; i++) {
        unsigned char c=(unsigned char)input[i];
        if (c=='"' || c=='\\') output[used++]='\\';
        output[used++]=(c<32)?'?':(char)c;
    }
    output[used]=0;
}

static void process_session(char *output, size_t capacity) {
    snprintf(output, capacity, "UNKNOWN");
#if defined(__ANDROID__)
    FILE *file=fopen("/proc/self/stat", "r");
    char stat[2048];
    if (file && fgets(stat, sizeof(stat), file)) {
        char *tail=strrchr(stat, ')');
        if (tail) {
            char *token=strtok(tail+1, " ");
            for (int field=3; token && field<22; field++) token=strtok(NULL, " ");
            if (token) snprintf(output, capacity, "%ld-%s", (long)getpid(), token);
        }
    }
    if (file) fclose(file);
#endif
}

#if !defined(CRYSTAL_HOST_TEST)
int main(void) {
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(576, 1152, CRYSTAL_TITLE);
    SetTargetFPS(60);

    CrystalPreset preset;
    if(!crystal_preset(CRYSTAL_KIND,crystal_recipe[CRYSTAL_KIND],&preset)) {
        TraceLog(LOG_ERROR,"Invalid Crystal material preset");
        CloseWindow(); return 2;
    }
    Color tint=preset.color;
    float auto_spin=preset.spin;
    char launchSession[96];
    process_session(launchSession, sizeof(launchSession));
    rlSetClipPlanes(RL_CULL_DISTANCE_NEAR, RL_CULL_DISTANCE_FAR);
    const char *glVendor="UNKNOWN", *glRenderer="UNKNOWN", *glVersion="UNKNOWN";
#if defined(__ANDROID__)
    glVendor=(const char *)glGetString(GL_VENDOR);
    glRenderer=(const char *)glGetString(GL_RENDERER);
    glVersion=(const char *)glGetString(GL_VERSION);
    if (!glVendor) glVendor="UNKNOWN";
    if (!glRenderer) glRenderer="UNKNOWN";
    if (!glVersion) glVersion="UNKNOWN";
#endif

    char safeVendor[256], safeRenderer[256], safeVersion[256];
    json_safe(glVendor, safeVendor, sizeof(safeVendor));
    json_safe(glRenderer, safeRenderer, sizeof(safeRenderer));
    json_safe(glVersion, safeVersion, sizeof(safeVersion));

#if CRYSTAL_EMULATOR_TEST
    TraceLog(LOG_INFO, "Crystal: emulator diagnostics enabled");
#endif

    CrystalGrowth growth;
    GrowthLaw law=preset.law;
    if(!growth_initialize(&growth,&law,1)) { CloseWindow(); return 2; }
    CrystalViewer view={.mode=2,.paused=CRYSTAL_EMULATOR_TEST,
                        .spinning=!CRYSTAL_EMULATOR_TEST,.show_past=true,
                        .quartz=law.material==GROWTH_QUARTZ};
    viewer_seed(&view,(float)law.seed_radius,GetScreenWidth(),GetScreenHeight());
#if defined(__ANDROID__)
    restore_growth(&growth,&view);
    law.handedness=growth.law.handedness;
#endif
    CrystalSurface net;
    if(!growth_surface(&growth,&net)) { CloseWindow(); return 2; }
    Mesh mesh = build_raylib_mesh(&net);
    Model model = LoadModelFromMesh(mesh);
    CrystalEdge edges[MAX_NET_EDGES];
    int edge_count = collect_boundary_edges(&net, edges);
    if (edge_count < 0 || !validate_surface(&net)) {
        TraceLog(LOG_ERROR, "Crystal: invalid geometry; rendering withheld");
        UnloadModel(model); CloseWindow(); return 2;
    }
    TraceLog(LOG_INFO, "Crystal: kind=%d nodes=%d facets=%d edges=%d",
             CRYSTAL_KIND, net.net.node_count, net.net.facet_count, edge_count);

    /* Reuse Mostow's directional normal shading, but retain Crystal's
       separate flat normals and raylib's model-normal matrix on rotation. */
    Shader facet_shader=LoadShaderFromMemory(crystal_facet_vertex_shader,crystal_facet_fragment_shader);
    int color_uniform=-1;
    bool valid_shader=IsShaderValid(facet_shader);
    if (valid_shader) color_uniform=GetShaderLocation(facet_shader,"u_material_color");
    if (!valid_shader || color_uniform<0 ||
        facet_shader.locs[SHADER_LOC_MATRIX_MVP]<0 ||
        facet_shader.locs[SHADER_LOC_MATRIX_NORMAL]<0 ||
        GetShaderLocationAttrib(facet_shader,"vertexNormal")<0) {
        TraceLog(LOG_ERROR,"Crystal facet lighting shader unavailable");
        UnloadShader(facet_shader); UnloadModel(model); CloseWindow(); return 2;
    }
    model.materials[0].shader=facet_shader;
    const float material_color[4]={tint.r/255.0f,tint.g/255.0f,tint.b/255.0f,tint.a/255.0f};
    SetShaderValue(facet_shader,color_uniform,material_color,SHADER_UNIFORM_VEC4);

    GrowthMetrics growth_metrics={0};
    growth_validate(&growth,&growth_metrics);
    CrystalPast past={0};
    viewer_remember(&past,&net,growth.steps);
    double simulation_accumulator=0;
    bool growth_error=false;
    unsigned long frame=0;
    int lastTouch=-1, lastMode=-1;
    float lastDistance=-1.0f;
#if defined(__ANDROID__)
    persistent_growth=&growth; persistent_view=&view;
    discard_elapsed=true;
    struct android_app *android_app=GetAndroidApp();
    previous_android_command=android_app->onAppCmd;
    previous_android_input=android_app->onInputEvent;
    suspended=false;
    pending_count=0;
    android_app->onAppCmd=crystal_android_command;
    android_app->onInputEvent=crystal_android_input;
#else
    int previous_count=0;
    Vector2 previous_pointer={0};
    int previous_id=-1;
#endif

    while (!WindowShouldClose()) {
        int sw=GetScreenWidth(),sh=GetScreenHeight();
        int touchCount=GetTouchPointCount();
        int observedPointer0=touchCount>0?GetTouchPointId(0):-1;
        int observedPointer1=touchCount>1?GetTouchPointId(1):-1;
        bool focused=IsWindowFocused();
#if defined(__ANDROID__)
        focused=focused && !suspended;
        if(!focused) cancel_inputs();
#else
        bool mouse=!touchCount && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        int count=mouse?1:touchCount;
        ViewInput input={.phase=VIEW_MOVE,.count=count,.id=mouse?0:observedPointer0,
                         .other=observedPointer1,.position=mouse?GetMousePosition():GetTouchPosition(0)};
        if(count>1) input.second=GetTouchPosition(1);
        if(!focused) input.phase=VIEW_CANCEL;
        else if(count && !previous_count) input.phase=VIEW_DOWN;
        else if(!count && previous_count) {
            input.phase=VIEW_UP; input.position=previous_pointer; input.id=previous_id;
        }
        ViewInput pending[]={input};
        int pending_count=(count || previous_count || !focused)?1:0;
        previous_count=count; previous_pointer=input.position; previous_id=input.id;
#endif
        bool changed=false;
        double elapsed=GetFrameTime();
#if defined(__ANDROID__)
        if(discard_elapsed) elapsed=0;
        discard_elapsed=!focused;
#endif
        for(int i=0;i<pending_count;i++) {
            ViewAction action=viewer_input(&view,pending[i],sw,sh);
            if(action==NO_ACTION) continue;
            changed=true;
            if(action==PAUSE_GROWTH || action==NEW_SEED || action==MIRROR_HAND) elapsed=0;
            if(action==MIRROR_HAND) {
                if(!growth_mirror_quartz(&growth)) { growth_error=true; continue; }
                law.handedness=growth.law.handedness;
                past.valid=false;
            }
            if(action==NEW_SEED) {
                growth_error=!growth_initialize(&growth,&law,1);
                if(growth_error) continue;
                simulation_accumulator=0;
                viewer_seed(&view,(float)law.seed_radius,sw,sh);
                past.valid=false;
                if(growth_surface(&growth,&net)) viewer_remember(&past,&net,growth.steps);
                else growth_error=true;
            }
#if defined(__ANDROID__)
            if((action==PAUSE_GROWTH || action==NEW_SEED || action==MIRROR_HAND || action==HOLD_SCALE)
                && !checkpoint_growth(android_app))
                __android_log_write(ANDROID_LOG_ERROR,"CrystalState","failed to save control change");
#endif
        }
        pending_count=0;
        growth.paused=view.paused || !focused;
        if(!growth.paused && !growth_error) {
            simulation_accumulator+=fmin(elapsed,.08);
            for(int budget=0;budget<4 && simulation_accumulator>=.02;budget++) {
                if(!growth_step(&growth,.02)) { growth_error=true; break; }
                simulation_accumulator-=.02;
            }
        }
        CrystalSurface updated;
        if(!growth_surface(&growth,&updated) || !update_raylib_mesh(&model.meshes[0],&updated)) growth_error=true;
        else {
            net=updated;
            edge_count=view.show_all?collect_net_edges(&net,edges):collect_boundary_edges(&net,edges);
            if(edge_count<0) growth_error=true;
            viewer_remember(&past,&net,growth.steps);
        }
        if(!growth_validate(&growth,&growth_metrics)) growth_error=true;
        viewer_bounds(&view,(float)growth_metrics.maximum_radius,sw,sh);
        CrystalZoom zoom=view.zoom;
        int renderMode=view.mode;
        bool xrayEdges=view.xray;
        CrystalClip clip=viewer_clip(zoom.distance,growth_metrics.maximum_radius);
        rlSetClipPlanes(clip.near_plane,clip.far_plane);
        model.transform=viewer_pose(&view,focused,auto_spin,(float)elapsed);
        Camera3D camera=viewer_camera(&view);
        bool comparing=view.show_past && past.valid && past.outline_step<growth.steps && !growth_error;
        BeginDrawing();
        ClearBackground((Color){ 18, 20, 25, 255 });

        if(!growth_error) crystal_frame(camera,model,&net,edges,edge_count,renderMode,
                                       xrayEdges,comparing?&past:NULL);

        DrawRectangle(0, 0, sw, 82, Fade(BLACK, 0.55f));
        DrawText(CRYSTAL_TITLE, 20, 18, 28, RAYWHITE);
        DrawText(TextFormat("%.12s  %s", CRYSTAL_SOURCE_COMMIT,
                 renderMode == 0 ? "SOLID" : renderMode == 1 ? "EDGES" : "SOLID+EDGES"), 20, 50, 16, LIGHTGRAY);
        DrawText(TextFormat("distance %.2f [%.1f,%.1f] clip %.2f/%.2f",
                 zoom.distance, zoom.minimum, zoom.maximum,
                 clip.near_plane, clip.far_plane), 20, 88, 16, LIGHTGRAY);
        DrawText(TextFormat("touch %d ids %d/%d span %.1f zoom %.3f %s",
                 touchCount, observedPointer0, observedPointer1, zoom.span, zoom.applied,
                 view.spinning ? "SPIN" : "STILL"), 20, 110, 16, LIGHTGRAY);
        DrawText(TextFormat("geometry %s: %d nodes %d facets %d triangles %d edges",
                 growth_error?"REJECTED":"OK",net.net.node_count, net.net.facet_count, mesh.triangleCount, edge_count), 20, 132, 14, growth_error?RED:LIGHTGRAY);
        DrawText(TextFormat("%s / %s", glVendor, glRenderer), 20, 152, 12, LIGHTGRAY);
        DrawText(TextFormat("growth %s  step %llu  t %.2f  volume %.3f",
                 growth_error?"REJECTED":growth.paused?"PAUSED":"RUNNING",(unsigned long long)growth.steps,growth.time,growth_metrics.volume),20,174,16,growth_error?RED:LIME);

        const char *viewLabel=renderMode==0?"SOLID":renderMode==1?"NET":"BOTH";
        const char *labels[VIEW_ACTION_COUNT]={"","+","-",view.paused?"RESUME":"PAUSE","SEED",
            xrayEdges?"X-RAY":"OCCLUDED","FIT",view.spinning?"STOP SPIN":"SPIN",
            view.show_past?"PAST ON":"PAST OFF",view.show_all?"ALL EDGES":"FACETS",viewLabel,
            view.automatic_fit?"HOLD SCALE":"AUTO FIT",law.handedness>0?"MIRROR  (+)":"MIRROR  (-)"};
        for(int i=CLOSER;i<VIEW_ACTION_COUNT;i++) {
            if(i==MIRROR_HAND && !view.quartz) continue;
            Rectangle r=viewer_button((ViewAction)i,sw,sh);
            int size=i<=FARTHER?24:15;
            DrawRectangleRec(r,(int)view.armed==i?DARKBLUE:DARKGRAY);
            int x=(int)(r.x+(r.width-MeasureText(labels[i],size))/2);
            DrawText(labels[i],x,(int)(r.y+(r.height-size)/2),size,RAYWHITE);
        }
        if(!view.quartz) DrawText("Drag / pinch",sw/2+20,sh-214,16,LIGHTGRAY);
        if(comparing) DrawText(TextFormat("Orange outline at step %llu",
            (unsigned long long)past.outline_step),20,sh-260,17,ORANGE);
        EndDrawing();
        frame++;
        if (changed || touchCount != lastTouch || renderMode != lastMode ||
            fabsf(zoom.distance-lastDistance)>0.001f || frame%60==0) {
            char snapshot[4096];
            snprintf(snapshot, sizeof(snapshot),
                "{\"schema\":\"crystal-state-v1\",\"source_commit\":\"%s\",\"package\":\"%s\","
                "\"session\":\"%s\",\"replay_id\":\"frame-%lu\",\"screen_width\":\"%d\",\"screen_height\":\"%d\",\"gl_vendor\":\"%s\","
                "\"gl_renderer\":\"%s\",\"gl_version\":\"%s\",\"render_path\":\"gles2-explicit-lines\","
                "\"geometry_result\":\"%s\",\"growth_steps\":\"%llu\",\"growth_time\":\"%.17g\","
                "\"growth_volume\":\"%.17g\",\"growth_paused\":\"%d\","
                "\"automatic_fit\":\"%d\",\"handedness\":\"%d\","
                "\"camera_distance\":\"%.5f\",\"camera_min\":\"%.3f\","
                "\"camera_max\":\"%.3f\",\"clip_near\":\"%.3f\",\"clip_far\":\"%.3f\","
                "\"touch_count\":\"%d\",\"pointer_ids\":\"%d,%d\",\"pinch_span\":\"%.5f\","
                "\"applied_zoom\":\"%.5f\",\"requested_distance\":\"%.5f\",\"yaw\":\"%.5f\","
                "\"pitch\":\"%.5f\",\"frozen\":\"%d\",\"render_mode\":\"%d\",\"xray\":\"%d\","
                "\"spinning\":\"%d\",\"all_edges\":\"%d\",\"past_visible\":\"%d\","
                "\"past_step\":\"%llu\",\"frame\":\"%lu\"}",
                CRYSTAL_SOURCE_COMMIT, CRYSTAL_PACKAGE_ID, launchSession, frame, sw, sh,
                safeVendor, safeRenderer, safeVersion, growth_error?"FAIL":"PASS",
                (unsigned long long)growth.steps,growth.time,growth_metrics.volume,growth.paused,
                view.automatic_fit,growth.law.handedness,
                zoom.distance, zoom.minimum, zoom.maximum,
                clip.near_plane, clip.far_plane, touchCount,
                observedPointer0, observedPointer1, zoom.span, zoom.applied, zoom.requested, view.yaw, view.pitch,
                view.paused, renderMode, xrayEdges, view.spinning, view.show_all, comparing,
                (unsigned long long)past.outline_step,frame);
#if defined(__ANDROID__)
            __android_log_write(ANDROID_LOG_INFO, "CrystalState", snapshot);
#else
            TraceLog(LOG_INFO, "CrystalState: %s", snapshot);
#endif
            lastTouch=touchCount; lastMode=renderMode; lastDistance=zoom.distance;
        }
    }

#if defined(__ANDROID__)
    checkpoint_growth(android_app);
    android_app->onAppCmd=previous_android_command;
    android_app->onInputEvent=previous_android_input;
    persistent_growth=NULL; persistent_view=NULL;
#endif
    UnloadModel(model);
    UnloadShader(facet_shader);
    CloseWindow();
    return 0;
}
#endif
