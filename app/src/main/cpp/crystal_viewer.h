#ifndef CRYSTAL_VIEWER_H
#define CRYSTAL_VIEWER_H
#include "diagnostic_state.h"
#include "crystal_growth.h"
#include "crystal_model.h"
#include "crystal_render.h"
#include "raymath.h"
#include "rlgl.h"

/* The application and replay tests consume the same logical-screen events. */
typedef enum { VIEW_DOWN, VIEW_MOVE, VIEW_UP, VIEW_CANCEL } ViewPhase;
typedef struct {
    ViewPhase phase;
    int count, id, other;
    Vector2 position, second;
} ViewInput;
typedef enum { NO_ACTION, CLOSER, FARTHER, PAUSE_GROWTH, NEW_SEED, DEPTH,
               FIT, SPIN, PAST, ALL_EDGES, MODE, VIEW_ACTION_COUNT } ViewAction;
typedef struct {
    CrystalZoom zoom;
    float pitch, yaw, fit;
    bool paused, spinning, automatic_fit, xray, show_past, show_all;
    int mode, active_id;
    ViewAction armed;
    Vector2 previous, origin;
    bool dragging;
} CrystalViewer;

static inline Rectangle viewer_button(ViewAction action,int width,int height) {
    float cell=(width-24)/5.0f;
    int index=(int)action-1;
    return (Rectangle){14+cell*(index%5),height-164.0f+72*(index/5),cell-4,56};
}
static inline ViewAction viewer_hit(Vector2 point,int width,int height) {
    for(int i=CLOSER;i<VIEW_ACTION_COUNT;i++) {
        Rectangle r=viewer_button((ViewAction)i,width,height);
        if(point.x>=r.x && point.x<r.x+r.width && point.y>=r.y && point.y<r.y+r.height)
            return (ViewAction)i;
    }
    return NO_ACTION;
}
static inline void viewer_bounds(CrystalViewer *v,float radius,int width,int height) {
    float vertical=43.0f*DEG2RAD/2;
    float horizontal=atanf(tanf(vertical)*fmaxf(1,width)/fmaxf(1,height));
    v->fit=1.15f*radius/sinf(fminf(vertical,horizontal));
    CrystalZoom *z=&v->zoom;
    z->minimum=fmaxf(radius*1.05f+.01f, v->fit*.25f);
    z->maximum=fmaxf(18,v->fit*8);
    if(v->automatic_fit && v->fit>z->distance) crystal_zoom_apply(z,v->fit);
    else if(z->distance<z->minimum || z->distance>z->maximum) crystal_zoom_apply(z,z->distance);
}
static inline void viewer_seed(CrystalViewer *v,float radius,int width,int height) {
    crystal_zoom_reset(&v->zoom);
    v->automatic_fit=true;
    v->active_id=-1;
    v->armed=NO_ACTION;
    v->dragging=false;
    v->pitch=-.18f;
    v->yaw=.55f;
    viewer_bounds(v,radius,width,height);
    /* Start far enough out to see growth before tracking the expanding front. */
    crystal_zoom_apply(&v->zoom,fmaxf(2.6f,v->fit));
}
static inline Camera3D viewer_camera(const CrystalViewer *v) {
    Camera3D camera={0};
    Vector3 direction=Vector3Normalize((Vector3){4.3f,3.2f,5.4f});
    camera.position=Vector3Scale(direction,v->zoom.distance);
    camera.up.y=1;
    camera.fovy=43;
    camera.projection=CAMERA_PERSPECTIVE;
    return camera;
}
static inline Matrix viewer_pose(CrystalViewer *v,bool focused,float spin_rate,float seconds) {
    if(focused && v->spinning) v->yaw+=spin_rate*fminf(.08f,seconds);
    return MatrixMultiply(MatrixRotateX(v->pitch),MatrixRotateY(v->yaw));
}
static inline ViewAction viewer_input(CrystalViewer *v,ViewInput input,int width,int height) {
    CrystalZoom *z=&v->zoom;
    if(input.phase==VIEW_CANCEL || input.count>1) {
        v->active_id=-1;
        v->armed=NO_ACTION;
        v->dragging=false;
        if(input.phase!=VIEW_CANCEL && input.count==2 && input.id!=input.other) {
            float span=Vector2Distance(input.position,input.second);
            crystal_zoom_touches(z,2,input.id,input.other,span);
            if(z->pinching && z->applied!=1) v->automatic_fit=false;
        } else crystal_zoom_touches(z,0,-1,-1,0);
        return NO_ACTION;
    }
    crystal_zoom_touches(z,input.count,-1,-1,0);
    if(input.phase==VIEW_DOWN && input.count==1 && input.id>=0) {
        v->active_id=input.id;
        v->origin=v->previous=input.position;
        v->armed=viewer_hit(input.position,width,height);
        v->dragging=v->armed==NO_ACTION;
        return NO_ACTION;
    }
    /* A finger surviving a pinch never starts a button press. Only a fresh
       single-finger DOWN followed by UP inside the same control can trigger it. */
    if(v->active_id<0 || v->active_id!=input.id) {
        v->active_id=-1;
        v->armed=NO_ACTION;
        return NO_ACTION;
    }
    if(input.phase==VIEW_MOVE && v->dragging) {
        Vector2 delta=Vector2Subtract(input.position,v->previous);
        v->yaw+=delta.x*.01f;
        v->pitch=Clamp(v->pitch+delta.y*.01f,-1.45f,1.45f);
        v->previous=input.position;
    }
    if(Vector2Distance(input.position,v->origin)>16 ||
       viewer_hit(input.position,width,height)!=v->armed) v->armed=NO_ACTION;
    if(input.phase!=VIEW_UP) return NO_ACTION;
    ViewAction action=v->armed;
    v->active_id=-1;
    v->armed=NO_ACTION;
    v->dragging=false;
    switch(action) {
        case CLOSER: case FARTHER:
            v->automatic_fit=false;
            crystal_zoom_apply(z,z->distance*(action==CLOSER?.8f:1.25f)); break;
        case FIT: v->automatic_fit=true; crystal_zoom_apply(z,v->fit); break;
        case SPIN: v->spinning=!v->spinning; break;
        case PAUSE_GROWTH: v->paused=!v->paused; break;
        case PAST: v->show_past=!v->show_past; break;
        case DEPTH: v->xray=!v->xray; break;
        case ALL_EDGES: v->show_all=!v->show_all; break;
        case MODE: v->mode=(v->mode+1)%3; break;
        default: break;
    }
    return action;
}

/* DrawLine3D queues vertices. Width and depth are consumed at flush. */
static inline void viewer_lines(const CrystalSurface *net,const CrystalEdge *edges,int count,
                                Matrix pose,Color color,bool xray) {
    rlDrawRenderBatchActive();
    if(xray) rlDisableDepthTest();
    rlSetLineWidth(2.0f);
    draw_net_edges(net,edges,count,pose,color);
    rlDrawRenderBatchActive();
    rlSetLineWidth(1.0f);
    if(xray) rlEnableDepthTest();
}

/* Two real historical surfaces keep the outline at least one interval old
   after warm-up. Expand the interval for large crystals to retain contrast. */
typedef struct {
    CrystalSurface outline, recent;
    uint64_t outline_step, recent_step;
    bool valid;
} CrystalPast;
static inline void viewer_remember(CrystalPast *past,const CrystalSurface *net,uint64_t step) {
    if(!past->valid || step<past->recent_step) {
        past->outline=past->recent=*net;
        past->outline_step=past->recent_step=step;
        past->valid=true;
    } else if(step-past->recent_step>=50 && step-past->recent_step>=past->recent_step/4) {
        past->outline=past->recent;
        past->outline_step=past->recent_step;
        past->recent=*net;
        past->recent_step=step;
    }
}
/* On a validated, oriented triangulation, front-facing triangles cancel
   common edges. The remaining contours include re-entrant rims in x-ray. */
static inline int viewer_contour(const CrystalSurface *net,Matrix pose,Camera3D camera,
                                 CrystalEdge edges[MAX_NET_EDGES]) {
    Vector3 eye=Vector3Transform(camera.position,MatrixInvert(pose));
    int count=0;
    for(int i=0;i<net->net.facet_count;i++) {
        const CrystalFacet *f=&net->net.facets[i];
        Vector3 a=net->embedding.nodes[f->node[0]].position;
        Vector3 b=net->embedding.nodes[f->node[1]].position;
        Vector3 c=net->embedding.nodes[f->node[2]].position;
        Vector3 normal=Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a));
        if(Vector3DotProduct(normal,Vector3Subtract(eye,a))<=0) continue;
        for(int j=0;j<f->count;j++) {
            int u=f->node[j],w=f->node[(j+1)%f->count],k=0;
            while(k<count && (edges[k].a!=w || edges[k].b!=u)) k++;
            if(k<count) edges[k]=edges[--count];
            else edges[count++]=(CrystalEdge){u,w};
        }
    }
    return count;
}
#endif
