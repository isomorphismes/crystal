#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../app/src/main/cpp/crystal_growth_surface.h"
#include "../app/src/main/cpp/crystal_viewer.h"

/* Observe the application's actual line batching, without claiming a GL frame. */
static int queued,submitted;
static bool depth=true,expected_depth;
static float width=1;
static Vector3 first_endpoint;
void rlDisableDepthTest(void) { assert(!queued); depth=false; }
void rlEnableDepthTest(void) { assert(!queued); depth=true; }
void rlSetLineWidth(float new_width) { assert(!queued); width=new_width; }
void DrawLine3D(Vector3 a,Vector3 b,Color color) {
    assert(color.r==ORANGE.r && Vector3Distance(a,b)>0);
    if(!queued) first_endpoint=a;
    queued++;
}
void rlDrawRenderBatchActive(void) {
    if(queued) {
        assert(width==2 && depth==expected_depth);
        submitted+=queued;
        queued=0;
    }
}
static void line_submission(void) {
    CrystalSurface cube=build_halite_surface();
    CrystalEdge edges[MAX_NET_EDGES];
    int count=collect_net_edges(&cube,edges);
    assert(count==12);
    for(int xray=0;xray<=1;xray++) {
        expected_depth=!xray;
        submitted=0;
        Matrix pose=MatrixTranslate(2,3,4);
        viewer_lines(&cube,edges,count,pose,ORANGE,xray);
        Vector3 a=cube.embedding.nodes[edges[0].a].position;
        assert(Vector3Distance(first_endpoint,Vector3Add(a,(Vector3){2,3,4}))<1e-5f);
        assert(depth && width==1 && !queued && submitted==12);
    }
}
static ViewAction point(CrystalViewer *v,ViewPhase phase,int id,float x,float y) {
    return viewer_input(v,(ViewInput){.phase=phase,.count=phase==VIEW_UP?0:1,
                        .id=id,.position={x,y}},576,1152);
}
static void tap(CrystalViewer *v,ViewAction action) {
    Rectangle r=viewer_button(action,576,1152);
    float x=r.x+r.width/2,y=r.y+r.height/2;
    assert(point(v,VIEW_DOWN,1,x,y)==NO_ACTION);
    assert(point(v,VIEW_UP,1,x,y)==action);
}
static void input_sequences(void) {
    CrystalViewer v={.spinning=true,.mode=2};
    viewer_seed(&v,1.87f,576,1152);
    assert(point(&v,VIEW_DOWN,7,300,500)==NO_ACTION);
    float initial=v.zoom.distance;
    ViewInput pinch={.phase=VIEW_MOVE,.count=2,.id=7,.other=9,
                     .position={300,500},.second={400,500}};
    assert(viewer_input(&v,pinch,576,1152)==NO_ACTION);
    pinch.position=(Vector2){230,500};
    pinch.second=(Vector2){350,1014};
    assert(viewer_input(&v,pinch,576,1152)==NO_ACTION);
    assert(v.zoom.distance<initial && !v.automatic_fit);
    assert(viewer_hit(pinch.second,576,1152)==NEW_SEED);
    assert(point(&v,VIEW_MOVE,9,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_UP,9,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_DOWN,8,350,1014)==NO_ACTION);
    assert(viewer_input(&v,pinch,576,1152)==NO_ACTION);
    assert(point(&v,VIEW_UP,8,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_DOWN,9,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_CANCEL,9,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_UP,9,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_DOWN,9,350,1014)==NO_ACTION);
    assert(point(&v,VIEW_MOVE,9,300,880)==NO_ACTION);
    assert(point(&v,VIEW_UP,9,350,1014)==NO_ACTION);
    tap(&v,NEW_SEED);
    tap(&v,PAUSE_GROWTH);
    float yaw=v.yaw;
    viewer_pose(&v,false,.1f,.02f);
    assert(v.yaw==yaw);
    viewer_pose(&v,true,.1f,.02f);
    assert(v.paused && v.yaw>yaw);
    tap(&v,SPIN);
    tap(&v,PAUSE_GROWTH);
    yaw=v.yaw;
    viewer_pose(&v,true,.1f,.02f);
    assert(!v.paused && v.yaw==yaw);
    tap(&v,MODE); assert(v.mode==0);
    tap(&v,MODE); assert(v.mode==1);
    tap(&v,ALL_EDGES); assert(v.show_all);
    tap(&v,PAST); assert(v.show_past);
    tap(&v,DEPTH); assert(v.xray);
    float pitch=v.pitch;
    assert(point(&v,VIEW_DOWN,4,200,200)==NO_ACTION);
    assert(point(&v,VIEW_MOVE,4,220,260)==NO_ACTION);
    assert(point(&v,VIEW_UP,4,220,260)==NO_ACTION);
    assert(fabsf(v.yaw-yaw-.2f)<1e-5f && fabsf(v.pitch-pitch-.6f)<1e-5f);
}
static float projected_extent(const CrystalViewer *v,const CrystalSurface *net,int width,int height) {
    Camera3D camera=viewer_camera(v);
    assert(camera.projection==CAMERA_PERSPECTIVE && camera.fovy==43);
    Matrix view=MatrixLookAt(camera.position,camera.target,camera.up);
    double radius=0;
    for(int i=0;i<net->net.node_count;i++)
        radius=fmax(radius,Vector3Length(net->embedding.nodes[i].position));
    CrystalClip range=viewer_clip(v->zoom.distance,radius);
    assert(range.near_plane>0 && range.near_plane<v->zoom.distance-radius);
    assert(range.far_plane>v->zoom.distance+radius && range.far_plane/range.near_plane<140);
    Matrix projection=MatrixPerspective(43*DEG2RAD,(double)width/height,range.near_plane,range.far_plane);
    float extent=0;
    for(int i=0;i<net->net.node_count;i++) {
        Vector3 p=net->embedding.nodes[i].position;
        Quaternion point={p.x,p.y,p.z,1};
        Quaternion clip=QuaternionTransform(QuaternionTransform(point,view),projection);
        assert(clip.w>0 && fabsf(clip.z)<clip.w);
        extent=fmaxf(extent,fmaxf(fabsf(clip.x),fabsf(clip.y))/clip.w);
    }
    return extent;
}
static void projection_and_history(void) {
    CrystalGrowth state;
    GrowthLaw law=growth_default_law(GROWTH_HALITE);
    assert(growth_initialize(&state,&law,1));
    CrystalSurface net,earlier;
    CrystalPast past={0};
    for(int i=0;i<=200;i++) {
        if(i) assert(growth_step(&state,.02));
        if(i%50==0) {
            assert(growth_surface(&state,&net));
            if(i==150) earlier=net;
            viewer_remember(&past,&net,state.steps);
        }
    }
    assert(past.outline_step==150 && past.recent_step==200);
    for(int i=0;i<net.net.node_count;i++) {
        Vector3 prior=past.outline.embedding.nodes[i].position;
        assert(Vector3Distance(prior,earlier.embedding.nodes[i].position)==0);
        assert(Vector3Length(prior)<Vector3Length(net.embedding.nodes[i].position));
    }
    GrowthMetrics stats;
    assert(growth_validate(&state,&stats));
    CrystalViewer v={0};
    for(int portrait=0;portrait<=1;portrait++) {
        int width=portrait?576:1152,height=portrait?1152:576;
        viewer_seed(&v,(float)stats.maximum_radius,width,height);
        float current=projected_extent(&v,&net,width,height);
        assert(current>.35f && current<.90f);
        assert(projected_extent(&v,&past.outline,width,height)<current);
        tap(&v,FARTHER);
        assert(projected_extent(&v,&net,width,height)<current*.90f);
        tap(&v,FIT);
        assert(fabsf(projected_extent(&v,&net,width,height)-current)<.0001f);
    }
    Camera3D camera=viewer_camera(&v);
    CrystalEdge contour[MAX_NET_EDGES];
    CrystalSurface cube=build_halite_surface();
    assert(viewer_contour(&cube,MatrixIdentity(),camera,contour)==6);
    camera.position=(Vector3){0,0,10};
    assert(viewer_contour(&cube,MatrixIdentity(),camera,contour)==4);
    assert(viewer_contour(&cube,MatrixRotateY(.3f),camera,contour)==6);
    viewer_bounds(&v,40,576,1152);
    assert(v.zoom.distance>200);
    viewer_seed(&v,.12f,576,1152);
    assert(v.zoom.distance==2.6f);
    for(int i=0;i<12;i++) tap(&v,FARTHER);
    assert(v.zoom.distance==18);
    for(int i=0;i<24;i++) tap(&v,CLOSER);
    assert(v.zoom.minimum_hit && fabsf(v.zoom.distance-.178532f)<1e-5f);
    tap(&v,FIT);
    assert(fabsf(v.zoom.distance-.714127f)<1e-5f);
}
static void resume_comparison(GrowthMaterial kind) {
    GrowthLaw law=growth_default_law(kind);
    CrystalGrowth growth,restarted;
    assert(growth_initialize(&growth,&law,22));
    for(int i=0;i<150;i++) assert(growth_step(&growth,.02));
    GrowthMetrics before,after;
    assert(growth_validate(&growth,&before));
    CrystalViewer v={.quartz=kind==GROWTH_QUARTZ,.spinning=true,.mode=2};
    viewer_seed(&v,before.maximum_radius,576,1152);
    tap(&v,HOLD_SCALE);
    assert(!v.automatic_fit && !v.spinning);
    tap(&v,PAUSE_GROWTH);
    growth.paused=v.paused;
    CrystalGrowth original=growth;
    if(v.quartz) {
        tap(&v,MIRROR_HAND);
        assert(growth_mirror_quartz(&growth));
        assert(growth.law.handedness==-1 && growth.time==original.time && growth.steps==original.steps);
        for(int i=0;i<GROWTH_NODES;i++) {
            GrowthVector a=original.position[i],b=growth.position[i];
            assert(fabs(a.x-b.x)+fabs(a.y-b.y)+fabs(a.z+b.z)<1e-10);
        }
        CrystalGrowth twice=growth;
        assert(growth_mirror_quartz(&twice));
        for(int i=0;i<GROWTH_NODES;i++) assert(fabs(twice.position[i].z-original.position[i].z)<1e-10);
    } else assert(!growth_mirror_quartz(&growth) && !memcmp(&original,&growth,sizeof(growth)));

    /* A surviving finger must not change handedness or unlock the camera. */
    for(int i=HOLD_SCALE;i<=MIRROR_HAND;i++) {
        Rectangle r=viewer_button((ViewAction)i,576,1152);
        float x=r.x+30,y=r.y+20;
        assert(point(&v,VIEW_DOWN,1,x,y)==NO_ACTION);
        ViewInput pair={.phase=VIEW_MOVE,.count=2,.id=1,.other=7,.position={x,y},.second={x+40,y}};
        assert(viewer_input(&v,pair,576,1152)==NO_ACTION);
        assert(point(&v,VIEW_MOVE,7,x+40,y)==NO_ACTION);
        assert(point(&v,VIEW_UP,7,x+40,y)==NO_ACTION);
    }
    CrystalSurface surface;
    assert(growth_surface(&growth,&surface));
    float initial=projected_extent(&v,&surface,576,1152);
    FILE *file=tmpfile();
    assert(file && growth_save(file,&growth) && viewer_save(file,&v));
    rewind(file);
    CrystalViewer restored={.quartz=v.quartz};
    assert(growth_load(file,&restarted));
    viewer_seed(&restored,before.maximum_radius,576,1152);
    assert(viewer_restore(file,&restored)); fclose(file);
    assert(restarted.paused && !restored.automatic_fit && !restored.spinning);
    assert(restored.zoom.distance==v.zoom.distance && restored.pitch==v.pitch && restored.yaw==v.yaw);
    assert(restored.active_id<0 && restored.armed==NO_ACTION && !restored.zoom.pinching);
    assert(growth_step(&restarted,.25) && !memcmp(&growth,&restarted,sizeof(growth)));
    restored.paused=restarted.paused;
    tap(&restored,PAUSE_GROWTH);
    growth.paused=restarted.paused=restored.paused;
    for(int i=0;i<50;i++) {
        assert(growth_step(&restarted,.02) && growth_step(&growth,.02));
        assert(growth_validate(&restarted,&after));
        viewer_bounds(&restored,after.maximum_radius,576,1152);
        assert(restored.zoom.distance==v.zoom.distance);
    }
    assert(!memcmp(&growth,&restarted,sizeof(growth)) && after.volume>before.volume*1.5);
    assert(growth_surface(&restarted,&surface));
    float end=projected_extent(&restored,&surface,576,1152);
    assert(end>initial*1.1f && end<1);
    printf("material %d fixed distance %.5g, extent %.5g -> %.5g, volume %.5g -> %.5g\n",
           kind,v.zoom.distance,initial,end,before.volume,after.volume);
    tap(&restored,HOLD_SCALE);
    assert(restored.automatic_fit && restored.zoom.distance==restored.fit);
    file=tmpfile();
    assert(file);
    fputs("CRYSTAL_VIEW_1 nan 0 0 0 0 0 0 0 0\n",file); rewind(file);
    assert(!viewer_restore(file,&restored) && restored.zoom.distance==restored.fit);
    fclose(file);
}
static void outline_clipping(void) {
    /* At y=0 this projected triangle covers x in (-1,1). Endpoints of
       the projected line at x=-2,+2 have camera depths 1 and 3. */
    Vector3 projected[]={{-2,-1,1},{2,-1,1},{0,1,1},{-2,0,1},{2,0,3},{0,0,1}};
    CrystalFacet triangle={3,{0,1,2}};
    Vector2 interval;
    assert(viewer_cover(&triangle,projected,(CrystalEdge){3,4},&interval));
    assert(fabsf(interval.x-.1f)<1e-6f && fabsf(interval.y-.5f)<1e-6f);
    assert(!viewer_cover(&triangle,projected,(CrystalEdge){0,1},&interval));
    assert(viewer_cover(&triangle,projected,(CrystalEdge){5,2},&interval));
    assert(interval.x==0 && interval.y==1);
    CrystalSurface cube=build_halite_surface();
    Camera3D camera={.position={4,3,5},.up={0,1,0}};
    submitted=0;
    expected_depth=false;
    viewer_outline(&cube,MatrixIdentity(),camera);
    assert(submitted==6 && depth && !queued && width==1);
    for(double radius=.12;radius<1000;radius*=2) {
        CrystalViewer v={0};
        viewer_seed(&v,(float)radius,1152,576);
        CrystalClip c=viewer_clip(v.zoom.minimum,radius);
        assert(c.near_plane>0 && c.near_plane<v.zoom.minimum-radius);
        assert(c.far_plane>v.zoom.minimum+radius && c.far_plane/c.near_plane<140);
    }
}
int main(void) {
    line_submission();
    input_sequences();
    projection_and_history();
    for(int k=0;k<4;k++) resume_comparison((GrowthMaterial)k);
    outline_clipping();
    puts("PASS: gesture ownership, spin, growth pause, fit, projection and past contours");
    return 0;
}
