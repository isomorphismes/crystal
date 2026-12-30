/* Offscreen component check. Use the pinned raylib drawing code with a
 * minimal framebuffer and allocator instead of an Android activity.
 * Each pass uses the same camera and the application's frame function. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <EGL/egl.h>
#include "config.h"
#include "raylib.h"
#include "raymath.h"
#define MAX_MATERIAL_MAPS 12
#define MAX_MESH_VERTEX_BUFFERS (SUPPORT_GPU_SKINNING ? 9:7)
#define RLGL_IMPLEMENTATION
#include "rlgl.h"
#undef RLGL_IMPLEMENTATION
#include "crystal_frame.h"
#include "crystal_growth_surface.h"
#include "crystal_surface_shader.h"
#include "crystal_preset.h"
#define W 576
#define H 1152
struct {struct{struct {int width,height;}currentFbo;Matrix screenScale;}Window;} CORE;
void TraceLog(int level,const char *fmt,...) {
 if(level<4)return;
 va_list ap; va_start(ap,fmt); vfprintf(stderr,fmt,ap); va_end(ap); fputc('\n',stderr);
}
void *MemAlloc(unsigned int n){return calloc(1,n);}
#include "raycalls.h"
static unsigned char pixels[5][H*W*4];
static void check(void) {
 GLenum gl_err=glGetError();if(gl_err)fprintf(stderr,"GL FAIL %d\n",gl_err); assert(gl_err==GL_NO_ERROR);
}
/* Predict two interior samples per visible face from a cube of half-width h.
 * This uses the material law and the two specified lamps, never mesh normals
 * or the candidate's generated edge list. */
static int facet_errors(Model model,Camera3D camera,const CrystalSurface *net,
                        const float rgba[4],float h,float yaw) {
    model.transform=MatrixRotateY(yaw);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    crystal_frame(camera,model,net,NULL,0,0,false,NULL);
    check();
    Matrix view=MatrixLookAt(camera.position,camera.target,camera.up);
    Matrix proj=MatrixPerspective(camera.fovy*DEG2RAD,(double)W/H,rlGetCullDistanceNear(),rlGetCullDistanceFar());
    Vector3 key=Vector3Normalize((Vector3){-.4f,.6f,.9f});
    Vector3 fill=Vector3Normalize((Vector3){.6f,.25f,-.7f});
    int errors=0;
    for(int axis=0;axis<3;axis++) {
        float xyz[3]={0};
        xyz[axis]=1;
        Vector3 normal=Vector3Transform((Vector3){xyz[0],xyz[1],xyz[2]},model.transform);
        assert(Vector3DotProduct(normal,camera.position)>h);
        float light=.33f+.52f*fmaxf(0,Vector3DotProduct(normal,key))
                        +.18f*fmaxf(0,Vector3DotProduct(normal,fill));
        for(int side=-1;side<=1;side+=2) {
            xyz[(axis+1)%3]=.85f*side;
            Quaternion p={xyz[0]*h,xyz[1]*h,xyz[2]*h,1};
            p=QuaternionTransform(QuaternionTransform(QuaternionTransform(p,model.transform),view),proj);
            int x=(int)((p.x/p.w+1)*W/2), y=(int)((p.y/p.w+1)*H/2);
            assert(x>=0 && x<W && y>=0 && y<H);
            unsigned char pixel[4];
            glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);check();
            for(int c=0;c<3;c++) errors+=fabsf(pixel[c]-255*rgba[c]*light)>3;
        }
    }
    return errors;
}
static void sharp_facets(Model model,Camera3D camera,const CrystalSurface *net,
                         const float rgba[4],float h) {
    Mesh *mesh=&model.meshes[0];
    assert(update_raylib_mesh(mesh,net));
    for(int turn=-1;turn<=1;turn++) assert(facet_errors(model,camera,net,rgba,h,turn*.15f)==0);
    /* Mutate the actual normal buffer. At a ridge, the two adjoining faces
     * now share the normalized sum of their normals, as on a smooth mesh. */
    float smooth[GROWTH_FACES*9];
    assert(mesh->vertexCount==GROWTH_FACES*3);
    for(int i=0;i<mesh->vertexCount*3;i+=3) {
        Vector3 n={0};
        if(fabsf(mesh->vertices[i])>h-.0001f) n.x=copysignf(1,mesh->vertices[i]);
        if(fabsf(mesh->vertices[i+1])>h-.0001f) n.y=copysignf(1,mesh->vertices[i+1]);
        if(fabsf(mesh->vertices[i+2])>h-.0001f) n.z=copysignf(1,mesh->vertices[i+2]);
        n=Vector3Normalize(n);
        smooth[i]=n.x;smooth[i+1]=n.y;smooth[i+2]=n.z;
    }
    UpdateMeshBuffer(*mesh,2,smooth,sizeof(smooth),0);
    int errors=facet_errors(model,camera,net,rgba,h,0);
    assert(errors>0);
    assert(update_raylib_mesh(mesh,net) && facet_errors(model,camera,net,rgba,h,0)==0);
    printf("Halite half-width %.3f: 18 face samples; averaged-normal channel errors %d\n",h,errors);
}
static void tap_control(CrystalViewer *v,ViewAction action) {
    Rectangle r=viewer_button(action,W,H);
    Vector2 p={r.x+r.width/2,r.y+r.height/2};
    assert(viewer_input(v,(ViewInput){.phase=VIEW_DOWN,.count=1,.id=7,.position=p},W,H)==NO_ACTION);
    assert(viewer_input(v,(ViewInput){.phase=VIEW_UP,.id=7,.position=p},W,H)==action);
}
static bool occupied(const unsigned char *image,int x,int y) {
    const unsigned char *p=image+4*(y*W+x);
    return p[0]!=18 || p[1]!=20 || p[2]!=25;
}
static int silhouette_area(const unsigned char *image) {
    int area=0;
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) if(occupied(image,x,y)) {
        assert(x>2 && x<W-3 && y>2 && y<H-3);
        area++;
    }
    assert(area>1000);
    return area;
}
/* Clip a camera ray against the six prism faces and two sets of six
 * rhombohedral faces. At the two fully faceted times used here there is no
 * spherical cap. This calculation knows neither the mesh nor its normals. */
static bool quartz_hit(Vector3 eye,Vector3 ray,int hand,double t) {
    double enter=0,leave=INFINITY;
    for(int side=0;side<6;side++) for(int pole=-1;pole<=1;pole++) {
        double angle=side*M_PI/3+(pole?pole*.12*hand:M_PI/6);
        double offset=pole?sqrt(2)*(.12+((side%2)?.43:.36)*t):.12+.30*t;
        double origin=eye.x*cos(angle)+eye.y*pole+eye.z*sin(angle);
        double slope=ray.x*cos(angle)+ray.y*pole+ray.z*sin(angle);
        if(slope>0) leave=fmin(leave,(offset-origin)/slope);
        else if(slope<0) enter=fmax(enter,(offset-origin)/slope);
        else if(origin>offset) return false;
        if(leave<enter) return false;
    }
    return true;
}
static int quartz_hand(const unsigned char *image,Camera3D camera,Matrix pose,double t) {
    Matrix inv=MatrixInvert(pose);
    Vector3 eye=Vector3Transform(camera.position,inv);
    Vector3 forward=Vector3Normalize(Vector3Negate(eye));
    Vector3 right=Vector3Normalize(Vector3CrossProduct(forward,Vector3Transform(camera.up,inv)));
    Vector3 up=Vector3CrossProduct(right,forward);
    double pixel=2*tan(camera.fovy*M_PI/360)/H;
    int plus=0,minus=0;
    /* Only pixels distinguishing the two hypotheses are informative. Leave
     * a two-pixel margin around the raster boundary for the edge overlay. */
    for(int y=3;y<H-3;y+=2) for(int x=3;x<W-3;x+=2) {
        Vector3 ray=Vector3Add(forward,Vector3Add(Vector3Scale(right,(x+.5-W/2)*pixel),
                                                 Vector3Scale(up,(y+.5-H/2)*pixel)));
        bool positive=quartz_hit(eye,ray,1,t);
        if(positive==quartz_hit(eye,ray,-1,t)) continue;
        bool center=occupied(image,x,y),inside_margin=true;
        for(int j=-2;j<=2;j++) for(int i=-2;i<=2;i++)
            if(center!=occupied(image,x+i,y+j)) inside_margin=false;
        if(!inside_margin) continue;
        if(positive==center) plus++; else minus++;
    }
    printf("Quartz t=%.2f silhouette matches: + %d, - %d\n",t,plus,minus);
    if(plus+minus<50) return 0;
    if(plus>20*minus) return 1;
    if(minus>20*plus) return -1;
    return 0;
}
static bool visibly_larger(const unsigned char *before,const unsigned char *after) {
    return silhouette_area(after)>1.3*silhouette_area(before);
}
static void resumed_frames(Model model,CrystalGrowth growth,float spin,bool mirror) {
    GrowthMaterial material=growth.law.material;
    CrystalViewer v={.mode=2,.spinning=true,.quartz=material==GROWTH_QUARTZ};
    GrowthMetrics metrics;
    assert(growth.steps==150 && growth_validate(&growth,&metrics));
    viewer_seed(&v,metrics.maximum_radius,W,H);
    tap_control(&v,PAUSE_GROWTH);
    growth.paused=v.paused;
    tap_control(&v,HOLD_SCALE);
    tap_control(&v,CLOSER);
    /* Keep the two Quartz hands in the same pose. Lift the Bismuth cap into
     * view and keep the complete step-200 silhouette inside the viewport. */
    const Vector2 drag[]={{0,0},{23,-27},{30,42},{0,15}};
    Vector2 origin={200,500},end=Vector2Add(origin,drag[material]);
    viewer_input(&v,(ViewInput){.phase=VIEW_DOWN,.count=1,.id=7,.position=origin},W,H);
    viewer_input(&v,(ViewInput){.phase=VIEW_MOVE,.count=1,.id=7,.position=end},W,H);
    viewer_input(&v,(ViewInput){.phase=VIEW_UP,.id=7,.position=end},W,H);
    if(mirror) {
        tap_control(&v,MIRROR_HAND);
        assert(growth_mirror_quartz(&growth));
    }
    const CrystalViewer fixed=v;
    for(int stage=0;stage<2;stage++) {
        if(stage) {
            FILE *file=tmpfile();
            assert(file && growth_save(file,&growth) && viewer_save(file,&v));
            rewind(file);
            assert(growth_load(file,&growth) && growth.paused);
            v=(CrystalViewer){.quartz=fixed.quartz,.paused=growth.paused};
            viewer_seed(&v,metrics.maximum_radius,W,H);
            assert(viewer_restore(file,&v));
            fclose(file);
            assert(growth_step(&growth,.25) && growth.steps==150);
            tap_control(&v,PAUSE_GROWTH);
            growth.paused=v.paused;
            for(int i=0;i<50;i++) {
                assert(growth_step(&growth,.02) && growth_validate(&growth,&metrics));
                viewer_bounds(&v,metrics.maximum_radius,W,H);
                assert(v.zoom.distance==fixed.zoom.distance && !v.automatic_fit && !v.spinning);
            }
            tap_control(&v,PAUSE_GROWTH);
            growth.paused=v.paused;
        }
        assert(growth.paused && growth.steps==(uint64_t)(150+50*stage));
        CrystalSurface surface;
        assert(growth_surface(&growth,&surface) && update_raylib_mesh(&model.meshes[0],&surface));
        CrystalEdge edges[MAX_NET_EDGES];
        int count=collect_boundary_edges(&surface,edges);
        assert(count>0);
        model.transform=viewer_pose(&v,true,spin,.02);
        assert(v.pitch==fixed.pitch && v.yaw==fixed.yaw && v.zoom.distance==fixed.zoom.distance);
        Camera3D camera=viewer_camera(&v);
        CrystalClip clip=viewer_clip(v.zoom.distance,metrics.maximum_radius);
        rlSetClipPlanes(clip.near_plane,clip.far_plane);
        glClearColor(18.f/255,20.f/255,25.f/255,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        crystal_frame(camera,model,&surface,edges,count,v.mode,v.xray,NULL);
        unsigned char *image=pixels[2*mirror+stage];
        glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,image);
        check();
        printf("material %d step %llu distance %.8g volume %.9g foreground %d\n",material,
            (unsigned long long)growth.steps,v.zoom.distance,metrics.volume,silhouette_area(image));
        if(v.quartz) {
            int expected=mirror?-1:1;
            assert(growth.law.handedness==expected);
            assert(quartz_hand(image,camera,model.transform,growth.time)==expected);
            if(mirror) assert(quartz_hand(pixels[stage],camera,model.transform,growth.time)!=expected);
        }
    }
    unsigned char *early=pixels[2*mirror];
    assert(visibly_larger(early,pixels[2*mirror+1]) && !visibly_larger(early,early));
}

int main(void) {
 EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
 EGLint n=0, major=0, minor=0;
 assert(eglInitialize(d,&major,&minor));assert(eglBindAPI(EGL_OPENGL_ES_API));
 EGLint spec[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};
 EGLConfig config;
 assert(eglChooseConfig(d,spec,&config,1,&n) && n==1);
 EGLint sa[]={EGL_WIDTH,W,EGL_HEIGHT,H,EGL_NONE};
 EGLSurface s=eglCreatePbufferSurface(d,config,sa);
 EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
 EGLContext ctx=eglCreateContext(d,config,EGL_NO_CONTEXT,ca);
 assert(eglMakeCurrent(d,s,s,ctx));
 printf("EGL %d.%d %s %s\n",major,minor,glGetString(GL_RENDERER),glGetString(GL_VERSION));
 CORE.Window.screenScale=MatrixIdentity();CORE.Window.currentFbo.width=W;CORE.Window.currentFbo.height=H;
 rlLoadExtensions((void*)eglGetProcAddress);rlglInit(W,H);rlViewport(0,0,W,H);
 check();
 Shader shader=LoadShaderFromMemory(crystal_facet_vertex_shader,crystal_facet_fragment_shader);
 assert(IsShaderValid(shader));int col=GetShaderLocation(shader,"u_material_color");
 assert(col>=0 && shader.locs[SHADER_LOC_MATRIX_MVP]>=0 && shader.locs[SHADER_LOC_MATRIX_NORMAL]>=0 && GetShaderLocationAttrib(shader,"vertexNormal")>=0);
 for(int k=0;k<4;k++){
  CrystalPreset preset;assert(crystal_preset(k,crystal_recipe[k],&preset));
  Color tint=preset.color;
  const float material_color[4]={tint.r/255.0f,tint.g/255.0f,tint.b/255.0f,tint.a/255.0f};
  SetShaderValue(shader,col,material_color,SHADER_UNIFORM_VEC4);check();
  GrowthLaw law=preset.law;CrystalGrowth growth;
  assert(growth_initialize(&growth,&law,1));
  CrystalSurface net;assert(growth_surface(&growth,&net));
  Mesh mesh=build_raylib_mesh(&net);Model model=LoadModelFromMesh(mesh);
  model.materials[0].shader=shader;check();
  CrystalPast past={0};
  viewer_remember(&past,&net,0);
  for(int i=1;i<=200;i++){
   assert(growth_step(&growth,.02));
   if(i%50==0){assert(growth_surface(&growth,&net));viewer_remember(&past,&net,growth.steps);}
   if(i==150) {
    resumed_frames(model,growth,preset.spin,false);
    if(k==GROWTH_QUARTZ) resumed_frames(model,growth,preset.spin,true);
   }
  }
  assert(update_raylib_mesh(&model.meshes[0],&net));check();
  CrystalEdge edges[MAX_NET_EDGES]; int edge_count=collect_boundary_edges(&net,edges);assert(edge_count>0);
  GrowthMetrics m;assert(growth_validate(&growth,&m)); CrystalViewer view={0};
  viewer_seed(&view,m.maximum_radius,W,H);model.transform=viewer_pose(&view,true,0,.02);
  Camera3D camera=viewer_camera(&view);
  CrystalClip clip=viewer_clip(view.zoom.distance,m.maximum_radius);rlSetClipPlanes(clip.near_plane,clip.far_plane);
  if(k==GROWTH_HALITE) {
    sharp_facets(model,camera,&past.outline,material_color,.84f);
    sharp_facets(model,camera,&net,material_color,1.08f);
  }
  for(int pass=0;pass<5;pass++){
   int renderMode=pass<2?1:pass==2?0:2;
   bool xrayEdges=pass==1, comparing=pass==4;
   glClearColor(18.f/255,20.f/255,25.f/255,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
   crystal_frame(camera,model,&net,edges,edge_count,renderMode,xrayEdges,comparing?&past:NULL);
   glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,pixels[pass]);check();
  }
  /* Draw the earlier solid alone. Neither its boundary nor the pixel mask
     comes from the application's contour algorithm. */
  static unsigned char old[H][W][4];
  assert(update_raylib_mesh(&model.meshes[0],&past.outline));check();
  glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  BeginMode3D(camera);
  rlDisableBackfaceCulling();
  DrawModel(model, Vector3Zero(), 1.0f, WHITE);
  rlDrawRenderBatchActive();
  rlEnableBackfaceCulling();
  EndMode3D();
  glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,old);check();
  int boundary=0,supported=0,orange=0,near_boundary=0;
  for(int y=4;y<H-4;y++)for(int x=4;x<W-4;x++){
    bool on=old[y][x][0]!=0;
    bool border=on && (!old[y-1][x][0] || !old[y+1][x][0] || !old[y][x-1][0] || !old[y][x+1][0]);
    int i=(y*W+x)*4;
    bool line=pixels[4][i]>245 && pixels[4][i+2]<30;
    if(!line&&!border)continue;
    bool nearby=false,inside=false,outside=false;
    for(int a=-2;a<=2;a++)for(int b=-2;b<=2;b++){
      int j=((y+a)*W+x+b)*4;
      nearby|=pixels[4][j]>245 && pixels[4][j+2]<30;
      inside|=old[y+a][x+b][0]>0; outside|=!old[y+a][x+b][0];
    }
    boundary+=border;supported+=border&&nearby;
    orange+=line;near_boundary+=line&&inside&&outside;
  }
  printf("material %d prior boundary covered %d/%d, orange pixels justified %d/%d\n",k,supported,boundary,near_boundary,orange);
  assert(boundary>0 && supported==boundary && orange>0 && near_boundary==orange);
  int occluded=0,xray=0,only_x=0,only_o=0,solid=0,both=0,past_pixels=0;
  for(int i=0;i<W*H*4;i+=4){
    bool a=pixels[0][i]>128,b=pixels[1][i]>128;
    occluded+=a;xray+=b;only_x+=b&&!a;only_o+=a&&!b;solid+=pixels[2][i]!=18;both+=pixels[3][i]==245 && pixels[3][i+1]==248;
    past_pixels+=pixels[4][i]>245 && pixels[4][i+2]<30;
  }
  printf("material=%d lines=%d occ=%d xray=%d xray_only=%d occ_only=%d solid=%d overlay=%d past=%d\n",k,edge_count,occluded,xray,only_x,only_o,solid,both,past_pixels);
  /* Only a convex surface permits this incident-face visibility test.
     A hidden point can also project onto an unrelated visible edge. */
  if(k!=GROWTH_BISMUTH){
    Matrix matview=MatrixLookAt(camera.position,camera.target,camera.up);
    Matrix proj=MatrixPerspective(camera.fovy*DEG2RAD,.5,rlGetCullDistanceNear(),rlGetCullDistanceFar());
    Vector3 eye=Vector3Transform(camera.position,MatrixInvert(model.transform));
    int front=0,back=0,found=0,occluded=0,xray=0,all=0;
    for(int e=0;e<edge_count;e++){
      int a=edges[e].a,b=edges[e].b;
      Vector3 A=net.embedding.nodes[a].position,B=net.embedding.nodes[b].position;
      bool visible=false;
      for(int f=0;f<net.net.facet_count;f++){
        const int *ids=net.net.facets[f].node;
        for(int i=0;i<3;i++){
          int ia=ids[i],ib=ids[(i+1)%3],ic=ids[(i+2)%3];
          if(!((ia==a && ib==b)||(ia==b && ib==a)))continue;
          Vector3 ab=Vector3Subtract(net.embedding.nodes[ib].position,net.embedding.nodes[ia].position);
          Vector3 ac=Vector3Subtract(net.embedding.nodes[ic].position,net.embedding.nodes[ia].position);
          if(Vector3DotProduct(Vector3CrossProduct(ab,ac),Vector3Subtract(eye,A))>0)visible=true;
        }
      }
      for(int i=1;i<20;i++){
        Vector3 P=Vector3Lerp(A,B,i/20.f);
        Quaternion g=QuaternionTransform((Quaternion){P.x,P.y,P.z,1},model.transform);
        g=QuaternionTransform(QuaternionTransform(g,matview),proj);
        int xx=(g.x/g.w+1)*W/2,yy=(g.y/g.w+1)*H/2;
        assert(xx>0 && xx<W-1 && yy>0 && yy<H-1);
        int r[2]={0};
        for(int z=0;z<2;z++)for(int ii=-1;ii<=1;ii++)for(int j=-1;j<=1;j++)r[z]+=pixels[z][4*((yy+j)*W+xx+ii)]>230;
        if(visible){front++; found+=r[0]>0;}else{back++;occluded+=r[0]==0;}
        all++;xray+=r[1]>0;
      }
    }
    printf("visibility material %d: visible %d/%d back hidden %d/%d xray %d/%d\n",k,found,front,occluded,back,xray,all);
    assert(found==front && front>0 && xray==all);
  }
  /* Use the analytic cube, independently of the candidate edge list. */
  if(k==GROWTH_HALITE){
    Matrix matview=MatrixLookAt(camera.position,camera.target,camera.up);
    Matrix proj=MatrixPerspective(camera.fovy*DEG2RAD,.5,rlGetCullDistanceNear(),rlGetCullDistanceFar());
    Vector3 eye=Vector3Transform(camera.position,MatrixInvert(model.transform));
    float xyz[]={eye.x,eye.y,eye.z}; int hidden=0,visible=0;
    for(int axis=0;axis<3;axis++)for(int p=-1;p<=1;p+=2)for(int q=-1;q<=1;q+=2){
      int a=(axis+1)%3,b=(axis+2)%3;
      float point[3]={0}; point[a]=p*1.08f;point[b]=q*1.08f;
      bool should_show=xyz[a]*p>1.08f||xyz[b]*q>1.08f;
      Quaternion h=QuaternionTransform((Quaternion){point[0],point[1],point[2],1},model.transform);
      h=QuaternionTransform(QuaternionTransform(h,matview),proj);
      int x=(h.x/h.w+1)*W/2,y=(h.y/h.w+1)*H/2;
      assert(x>3&&x<W-4&&y>3&&y<H-4);
      int near[2]={0};
      for(int z=0;z<2;z++)for(int i=-3;i<=3;i++)for(int j=-3;j<=3;j++)near[z]+=pixels[z][4*((y+j)*W+x+i)]>128;
      int available=0,uncovered=0,compare=0;
      for(int step=1;step<100;step++){
        point[axis]=1.08f*(step-50)/50;
        Quaternion g=QuaternionTransform((Quaternion){point[0],point[1],point[2],1},model.transform);
        g=QuaternionTransform(QuaternionTransform(g,matview),proj);
        int xx=(g.x/g.w+1)*W/2,yy=(g.y/g.w+1)*H/2;
        assert(xx>0 && xx<W-1 && yy>0 && yy<H-1);
        int r[3]={0}; int zpass[]={0,1,3};
        for(int z=0;z<3;z++)for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)r[z]+=pixels[zpass[z]][4*((yy+j)*W+xx+i)]>230;
        available+=r[0]>0;uncovered+=r[1]>0;compare+=r[2]>0;
      }
      if(should_show) assert(available==99 && compare==99);
      assert(uncovered==99);
      if(should_show && near[0] && near[1])visible++;
      if(!should_show && !near[0] && near[1])hidden++;
    }
    printf("midpoints confirmed: visible=%d hidden=%d\n",visible,hidden);
    assert(visible==9 && hidden==3);
  }
  fflush(stdout);
  assert(occluded>0&&xray>occluded&&only_o==0&&solid>0&&both>0&&past_pixels>0);
  assert(past.outline_step==150);
 }
 return 0;
}
