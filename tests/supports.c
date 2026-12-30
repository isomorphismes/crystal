#include "../app/src/main/cpp/crystal_growth.h"
#include <math.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static int ascending(const void *p,const void *q) {
    double a=*(const double *)p,b=*(const double *)q;
    return (a>b)-(a<b);
}

static void check(const CrystalGrowth *s, GrowthVector ray, double t) {
    double a[GROWTH_PLANES+1]={s->law.seed_radius+t*s->law.baseline};
    int count=1;
    double norm=hypot(hypot(ray.x,ray.y),ray.z);
    for(int i=0;i<s->plane_count;i++) {
        GrowthVector n=s->planes[i].normal;
        double c=(ray.x*n.x+ray.y*n.y+ray.z*n.z)/norm;
        if(c>1e-12) a[count++]=(s->law.seed_radius+t*s->planes[i].speed)/c;
    }
    assert(count>=2);
    qsort(a,(size_t)count,sizeof(double),ascending);
    double result[2];
    assert(growth_front_pair(s,ray,t,result));
    assert(fabs(a[0]-result[0])<1e-12);
    assert(fabs(a[1]-result[1])<1e-12);
}

int main(void) {
    for(int kind=0;kind<4;kind++) {
        GrowthLaw law=growth_default_law((GrowthMaterial)kind);
        CrystalGrowth live,other;
        assert(growth_initialize(&live,&law,1));
        other=live;
        for(int i=0;i<other.plane_count;i++) other.planes[i]=live.planes[live.plane_count-1-i];
        for(int step=1;step<=200;step++) {
            if(step<=5) {
                GrowthVector rays[]={{-1,0,0},{0,1,0},{-1,1e-7,0},{1,1,1},{1,0,1}};
                for(size_t j=0;j<sizeof(rays)/sizeof(*rays);j++) {
                    check(&live,rays[j],step*.02);
                    check(&other,rays[j],step*.02);
                }
            }
            assert(growth_step(&live,.02) && growth_step(&other,.02));
            assert(!memcmp(live.position,other.position,sizeof(live.position)));
            assert(!memcmp(live.surface_normal,other.surface_normal,sizeof(live.surface_normal)));
            assert(!memcmp(live.terrace_credit,other.terrace_credit,sizeof(live.terrace_credit)));
            assert(!memcmp(live.face,other.face,sizeof(live.face)));
        }
    }
    puts("PASS: first two supports including equal distances and reversed plane order");
}
