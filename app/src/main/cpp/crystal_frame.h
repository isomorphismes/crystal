#ifndef CRYSTAL_FRAME_H
#define CRYSTAL_FRAME_H
#include "crystal_viewer.h"
#if defined(__ANDROID__) || defined(GRAPHICS_API_OPENGL_ES2)
#include <GLES2/gl2.h>
#endif

/* Share the depth pass, line submission and comparison with the EGL test. */
static inline void crystal_frame(Camera3D camera,Model model,const CrystalSurface *net,
                                 const CrystalEdge *edges,int edge_count,int renderMode,
                                 bool xrayEdges,const CrystalPast *past) {
    BeginMode3D(camera);
    /* Occluded edges need the surface in the depth buffer even when its
     * pigment is hidden. Otherwise NET mode accidentally becomes x-ray. */
    if (renderMode != 1 || !xrayEdges) {
        bool depth_only=renderMode==1;
        rlDrawRenderBatchActive();
        if(depth_only) rlColorMask(false,false,false,false);
        rlDisableBackfaceCulling();
        /* The shader owns pigment and normal lighting; avoid double tinting. */
#if defined(__ANDROID__) || defined(GRAPHICS_API_OPENGL_ES2)
        /* A width-two edge straddles its incident planes. Bias only
           the fill so oblique faces cannot erase their own ridges. */
        bool bias=renderMode!=0 && !xrayEdges;
        if(bias) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.f,2.f); }
#endif
        DrawModel(model, Vector3Zero(), 1.0f, WHITE);
        rlDrawRenderBatchActive();
#if defined(__ANDROID__) || defined(GRAPHICS_API_OPENGL_ES2)
        if(bias) glDisable(GL_POLYGON_OFFSET_FILL);
#endif
        rlEnableBackfaceCulling();
        if(depth_only) rlColorMask(true,true,true,true);
    }
    if (renderMode != 0) {
        viewer_lines(net,edges,edge_count,model.transform,(Color){245,248,252,255},xrayEdges);
    }
    if(past) viewer_outline(&past->outline,model.transform,camera);
    EndMode3D();
}
#endif
