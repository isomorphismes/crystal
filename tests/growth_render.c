#include "../app/src/main/cpp/crystal_growth_surface.h"
#include "../app/src/main/cpp/crystal_render.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static CrystalGrowth state;
static void check_ridges(const CrystalSurface *surface,const CrystalEdge *edges,int count,double h) {
    /* Partition each signed ridge into intervals. Reject even a single
     * transverse chord, repeated portion or uncovered endpoint. */
    struct interval { double lo,hi; } sections[12][MAX_NET_EDGES];
    int used[12]={0};
    const double tolerance=2e-5*h;
    for(int e=0;e<count;e++) {
        Vector3 p=surface->embedding.nodes[edges[e].a].position;
        Vector3 q=surface->embedding.nodes[edges[e].b].position;
        double a[]={p.x,p.y,p.z},b[]={q.x,q.y,q.z};
        int ridge=-1,axis=-1;
        for(int d=0;d<3;d++) {
            int j=(d+1)%3,k=(d+2)%3;
            double u=copysign(h,a[j]),v=copysign(h,a[k]);
            if(fabs(a[j]-u)<tolerance && fabs(b[j]-u)<tolerance &&
               fabs(a[k]-v)<tolerance && fabs(b[k]-v)<tolerance) {
                assert(ridge<0);
                ridge=4*d+2*(u>0)+(v>0);
                axis=d;
            }
        }
        assert(ridge>=0);
        struct interval next={fmin(a[axis],b[axis]),fmax(a[axis],b[axis])};
        assert(next.hi>next.lo);
        int i=used[ridge]++;
        while(i && sections[ridge][i-1].lo>next.lo) {
            sections[ridge][i]=sections[ridge][i-1];
            i--;
        }
        sections[ridge][i]=next;
    }
    for(int r=0;r<12;r++) {
        double end=-h;
        for(int i=0;i<used[r];i++) {
            assert(fabs(sections[r][i].lo-end)<tolerance);
            end=sections[r][i].hi;
        }
        assert(fabs(end-h)<tolerance);
    }
}

int main(void) {
    for(int kind=0;kind<4;kind++) {
        GrowthLaw law=growth_default_law((GrowthMaterial)kind); law.redistribution=0;
        assert(growth_initialize(&state,&law,1));
        for(int step=0;step<200;step++) assert(growth_step(&state,.02));
        CrystalSurface surface; assert(growth_surface(&state,&surface));
        CrystalTriangle triangles[MAX_TRIANGLES]; CrystalEdge edges[MAX_NET_EDGES]; int count=0;
        assert(triangulate_surface(&surface,triangles,&count) && count==192);
        assert(collect_net_edges(&surface,edges)==288);
        int boundaries=collect_boundary_edges(&surface,edges); assert(boundaries>=12 && boundaries<=288);
        if(kind==0) {
            /* A subdivided cube has four samples along each of its twelve
             * physical edges. The 240 interior subdivisions must not be drawn. */
            assert(boundaries==48);
            for(int e=0;e<boundaries;e++) {
                Vector3 a=surface.embedding.nodes[edges[e].a].position,b=surface.embedding.nodes[edges[e].b].position;
                int shared_boundary=(fabsf(fabsf(a.x)-1.08f)<1e-5f && fabsf(fabsf(b.x)-1.08f)<1e-5f)
                                  +(fabsf(fabsf(a.y)-1.08f)<1e-5f && fabsf(fabsf(b.y)-1.08f)<1e-5f)
                                  +(fabsf(fabsf(a.z)-1.08f)<1e-5f && fabsf(fabsf(b.z)-1.08f)<1e-5f);
                assert(shared_boundary==2);
            }
        }
        printf("material %d: %d sampled triangles, %d boundary segments\n",kind,count,boundaries);
        CrystalSurface invalid=surface; invalid.net.facets[50].count=999; assert(!validate_surface(&invalid));
    }
    GrowthLaw law=growth_default_law(GROWTH_HALITE);
    assert(law.redistribution>0 && growth_initialize(&state,&law,1));
    for(int step=1;step<=10000;step++) {
        assert(growth_step(&state,.02));
        if(step!=64 && step!=199 && step!=200 && step!=201 && step!=10000) continue;
        CrystalSurface surface; CrystalEdge edges[MAX_NET_EDGES];
        assert(growth_surface(&state,&surface));
        int count=collect_boundary_edges(&surface,edges);
        assert(count>=12 && count<=288);
        check_ridges(&surface,edges,count,.12+.24*step*.02);
        printf("default halite step %d: %d segments cover all 12 ridges exactly once\n",step,count);
    }
    return 0;
}
