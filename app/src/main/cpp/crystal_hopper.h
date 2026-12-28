/* Bismuth basal-face quadrature. Included in crystal_growth.c after radial_limit.
 * 2 poles + 16 latitudes of 6 rays sample one closed spherical seed.
 * Both kinetics modes use the same incidence and moving sample directions. */
#ifndef CRYSTAL_HOPPER_H
#define CRYSTAL_HOPPER_H
enum { HOPPER_SECTORS=6, HOPPER_CELLS=3, HOPPER_ROWS=2*HOPPER_CELLS+2 };
#if GROWTH_NODES != 98 || GROWTH_FACES != 192
#error "Recompute basal quadrature for the new sampling budget"
#endif

static void hopper_seed(CrystalGrowth *state) {
    int count=0;
    for(int sector=0;sector<HOPPER_SECTORS;sector++) {
        int a=1+sector, b=1+(sector+1)%HOPPER_SECTORS;
        state->face[count++]=(GrowthFace){{0,b,a}};
        for(int row=1;row<2*HOPPER_ROWS;row++) {
            state->face[count++]=(GrowthFace){{a,b,a+HOPPER_SECTORS}};
            state->face[count++]=(GrowthFace){{a+HOPPER_SECTORS,b,b+HOPPER_SECTORS}};
            a+=HOPPER_SECTORS; b+=HOPPER_SECTORS;
        }
        state->face[count++]=(GrowthFace){{a,b,GROWTH_NODES-1}};
    }
}

/* In the moving basal plane y=sign*h, find its edge along a unit in-plane
 * ray. Each competing half-space and the baseline sphere bounds r/h.
 * An absent facet has width zero. This minimum ignores plane storage order. */
static double hopper_width(const CrystalGrowth *state,GrowthVector ray,double sign) {
    double seed=state->law.seed_radius;
    double height=seed+state->law.speed[0]*state->time;
    double sphere=(seed+state->law.baseline*state->time)/height;
    double width=sqrt(fmax(0,sphere*sphere-1));
    for(int i=0;i<state->plane_count;i++) {
        const GrowthPlane *plane=&state->planes[i];
        double projection=dot(ray,plane->normal);
        double remaining=(seed+plane->speed*state->time)/height-sign*plane->normal.y;
        if(remaining<0) return 0;
        if(projection>1e-12) width=fmin(width,remaining/projection);
    }
    return width;
}

/* Area average of center + (edge-center)*(r/R)^2 on each annular
 * finite volume. Two radial samples per cell resolve a tread and a riser.
 * A cell acquires a ledge only after accumulating an entire layer.
 * Heights depend on elapsed flux, not a prescribed sequence of levels. */
static double hopper_flux(double fraction) {
    const double center=.58, edge=1.45;
    if(fraction<=1e-10) return center;
    if(fraction>=1) return edge;
    double cell=floor(fraction*HOPPER_CELLS);
    double inner=cell/HOPPER_CELLS, outer=(cell+1)/HOPPER_CELLS;
    return center+(edge-center)*(inner*inner+outer*outer)*.5;
}

static void hopper_deposit(CrystalGrowth *state,const CrystalGrowth *previous,
                           int node,GrowthVector direction,double fraction) {
    int active;
    double radius=radial_limit(state,direction,state->time,&active,NULL);
    GrowthVector normal=active<0?direction:world(&state->law,state->planes[active].normal);
    double speed=active<0?state->law.baseline:state->planes[active].speed;
    state->direction[node]=direction;
    state->surface_normal[node]=normal;
    state->terrace_credit[node]=0;
    state->ledge_age[node]=0;
    if(state->law.hopper && previous && active>=0 && state->planes[active].family==0) {
        double seed=state->law.seed_radius, spacing=.08;
        double cosine=dot(direction,normal);
        /* A new basal facet nucleates at the seed support height. */
        double old=fmax(seed,dot(previous->position[node],normal));
        double credit=previous->terrace_credit[node];
        speed*=hopper_flux(fraction);
        /* Credit and advance live in the material normal coordinate, so
         * lateral resampling does not create a spurious deposit. */
        double available=fmin(radius*cosine,old+credit+speed*(state->time-previous->time));
        double level=seed+spacing*floor((available-seed)/spacing+1e-10);
        double height=fmin(available,fmax(old,level));
        unsigned age=height>old+1e-10?1:previous->ledge_age[node]+1;
        if(age>=48) height=available;
        if(available>height+1e-12) {
            state->terrace_credit[node]=available-height;
            state->ledge_age[node]=age;
        }
        radius=height/cosine;
    }
    state->normal_speed[node]=speed;
    state->position[node]=scale(direction,radius);
}

static void hopper_sample(CrystalGrowth *state,const CrystalGrowth *previous) {
    /* With redistribution disabled the seed rays remain fixed. With it
     * enabled the radial cells track the actual width of each polar face.
     * Bounds prevent coalescence when a family disappears or dominates. */
    double follow=fmin(1,state->law.redistribution/.002);
    for(int side=0;side<2;side++) {
        double sign=side?-1:1;
        GrowthVector axis=world(&state->law,(GrowthVector){0,sign,0});
        hopper_deposit(state,previous,side?GROWTH_NODES-1:0,axis,0);
        for(int sector=0;sector<HOPPER_SECTORS;sector++) {
            double angle=(sector+.5)*2*GROWTH_PI/HOPPER_SECTORS;
            GrowthVector ray={cos(angle),0,sin(angle)};
            double width=hopper_width(state,ray,sign);
            double scale_width=.45+follow*(fmin(2,fmax(.45,width))-.45);
            for(int row=0;row<HOPPER_ROWS;row++) {
                int latitude=side?2*HOPPER_ROWS-1-row:row;
                int node=1+latitude*HOPPER_SECTORS+sector;
                double slope=scale_width*(row+.5)/(2*HOPPER_CELLS);
                if(row==HOPPER_ROWS-2) slope=scale_width*(1-1e-6);
                if(row==HOPPER_ROWS-1) slope=scale_width+sqrt(1+scale_width*scale_width);
                GrowthVector local=unit((GrowthVector){ray.x*slope,sign,ray.z*slope});
                hopper_deposit(state,previous,node,world(&state->law,local),
                               width>1e-12?slope/width:1);
            }
        }
    }
}
#endif
