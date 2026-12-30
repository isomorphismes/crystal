#include "../app/src/main/cpp/crystal_growth.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Read only triangle incidence and realized coordinates. A pile of retained
 * point credits, or an isolated plateau, cannot satisfy this test. */
typedef struct { int level; double inner[6],outer[6]; } Tread;
static CrystalGrowth live,restored,permuted,plain,mutant;
static const double pi=3.14159265358979323846;

static int layer(const CrystalGrowth *state,int face,int sign) {
    int level=-1;
    for(int j=0;j<3;j++) {
        GrowthVector point=state->position[state->face[face].node[j]];
        double height=(sign*point.y-state->law.seed_radius)/.08;
        if(height<0 || fabs(height-round(height))>1e-7) return -1;
        if(j && level!=(int)round(height)) return -1;
        level=(int)round(height);
    }
    return level;
}

static bool annulus(const CrystalGrowth *state,int sign,int level,Tread *result) {
    int faces[GROWTH_FACES],count=0;
    unsigned char directed[GROWTH_NODES][GROWTH_NODES]={{0}};
    for(int f=0;f<GROWTH_FACES;f++) if(layer(state,f,sign)==level) {
        faces[count++]=f;
        const int *v=state->face[f].node;
        for(int j=0;j<3;j++) directed[v[j]][v[(j+1)%3]]=1;
    }
    if(count<12) return false;
    /* Flood through shared edges, never through a single shared point. */
    int reached=1;
    for(int i=0;i<reached;i++) for(int k=reached;k<count;k++) {
        const int *a=state->face[faces[i]].node,*b=state->face[faces[k]].node;
        int common=0;
        for(int j=0;j<3;j++) for(int l=0;l<3;l++) common+=a[j]==b[l];
        if(common==2) {
            int temp=faces[k]; faces[k]=faces[reached]; faces[reached++]=temp;
        }
    }
    if(reached!=count) return false;
    int next[GROWTH_NODES]={0},incoming[GROWTH_NODES]={0};
    for(int a=0;a<GROWTH_NODES;a++) for(int b=0;b<GROWTH_NODES;b++) {
        if(directed[a][b] && !directed[b][a]) {
            if(next[a] || incoming[b]) return false;
            next[a]=b+1; incoming[b]=1;
        }
    }
    /* The two boundary cycles must each visit all six azimuths in order
     * and wind in opposite directions. Equal angular sectors make strict
     * radial ordering at vertices sufficient on the straight edges too. */
    double radius[2][6]={{0}};
    int loops=0,total_turn=0;
    for(int start=0;start<GROWTH_NODES;start++) if(next[start]) {
        if(loops==2) return false;
        int n=start,turn=0;
        do {
            if(!next[n]) return false;
            int other=next[n]-1; next[n]=0;
            GrowthVector p=state->position[n],q=state->position[other];
            double angle=atan2(p.z,p.x)*3/pi-.5;
            int sector=((int)round(angle)+6)%6;
            if(fabs(angle-round(angle))>1e-7 || radius[loops][sector]) return false;
            radius[loops][sector]=hypot(p.x,p.z);
            double delta=atan2(p.x*q.z-p.z*q.x,p.x*q.x+p.z*q.z);
            if(fabs(fabs(delta)-pi/3)>1e-7) return false;
            turn+=delta>0?1:-1;
            n=other;
        } while(n!=start);
        if(turn!=6 && turn!=-6) return false;
        total_turn+=turn;
        loops++;
    }
    if(loops!=2 || total_turn) return false;
    result->level=level;
    int inside=radius[0][0]<radius[1][0]?0:1;
    for(int i=0;i<6;i++) {
        result->inner[i]=radius[inside][i];
        result->outer[i]=radius[1-inside][i];
        if(!(result->inner[i]>0 && result->inner[i]<result->outer[i])) return false;
    }
    return true;
}

static int nested(const CrystalGrowth *state,int sign,Tread bands[3]) {
    int count=0;
    for(int f=0;f<GROWTH_FACES;f++) {
        int level=layer(state,f,sign);
        if(level<0) continue;
        int prior=0;
        while(prior<f && layer(state,prior,sign)!=level) prior++;
        if(prior<f) continue;
        Tread band;
        if(!annulus(state,sign,level,&band)) continue;
        if(count==3) return -1;
        int k=count++;
        while(k && bands[k-1].level>level) {bands[k]=bands[k-1]; k--;}
        bands[k]=band;
    }
    for(int i=1;i<count;i++) for(int j=0;j<6;j++)
        if(bands[i-1].outer[j]>=bands[i].inner[j]) return -1;
    return count;
}

static void check_caps(const CrystalGrowth *state,int levels[3]) {
    Tread top[3],bottom[3];
    assert(nested(state,1,top)==3 && nested(state,-1,bottom)==3);
    for(int i=0;i<3;i++) {
        assert(top[i].level==bottom[i].level);
        levels[i]=top[i].level;
        for(int j=0;j<6;j++) {
            assert(fabs(top[i].outer[j]-top[i].outer[(j+2)%6])<1e-8);
            assert(fabs(top[i].outer[j]-bottom[i].outer[(j+3)%6])<1e-8);
        }
    }
    assert(top[2].outer[1]>1.2*top[2].outer[0]);
}

int main(void) {
    GrowthLaw law=growth_default_law(GROWTH_BISMUTH);
    assert(growth_initialize(&live,&law,1)); permuted=live;
    law.hopper=false; assert(growth_initialize(&plain,&law,1));
    assert(!memcmp(live.position,plain.position,sizeof(live.position)));
    Tread bands[3];
    assert(nested(&live,1,bands)==0);
    for(int i=0;i<permuted.plane_count/2;i++) {
        int other=permuted.plane_count-1-i;
        GrowthPlane plane=permuted.planes[i];
        permuted.planes[i]=permuted.planes[other]; permuted.planes[other]=plane;
    }
    int last[3]={0},before[3]={0};
    for(int step=1;step<=400;step++) {
        assert(growth_step(&live,.02) && growth_step(&plain,.02));
        assert(growth_step(&permuted,.02));
        assert(!memcmp(live.face,plain.face,sizeof(live.face)));
        assert(!memcmp(live.direction,plain.direction,sizeof(live.direction)));
        assert(!memcmp(live.position,permuted.position,sizeof(live.position)));
        assert(!memcmp(live.terrace_credit,permuted.terrace_credit,sizeof(live.terrace_credit)));
        if(step==196) {
            FILE *file=tmpfile(); assert(file && growth_save(file,&live));
            rewind(file); assert(growth_load(file,&restored)); fclose(file);
        } else if(step>196) assert(growth_step(&restored,.02));
        if(step>=196) assert(!memcmp(&live,&restored,sizeof(live)));
        if((step>=195 && step<=200) || (step>=395 && step<=400)) {
            int levels[3];
            check_caps(&live,levels);
            if(step%200>=196) assert(!memcmp(levels,last,sizeof(levels)));
            memcpy(last,levels,sizeof(levels));
            assert(nested(&plain,1,bands)==0 && nested(&plain,-1,bands)==0);
        }
        if(step==200 || step==400) {
            /* Copy all state and claimed credits. Leave only one changed
             * sample on an otherwise unmodified non-hopper embedding. */
            mutant=live;
            for(int i=1;i<GROWTH_NODES;i++) mutant.position[i]=plain.position[i];
            assert(nested(&mutant,1,bands)<2 && nested(&mutant,-1,bands)==0);
            for(int i=0;i<3;i++) {assert(last[i]>before[i]); before[i]=last[i];}
            printf("step %d: three nested annuli on each face at layers %d %d %d\n",
                   step,last[0],last[1],last[2]);
        }
    }
    puts("hopper geometry, kinetic controls, checkpoint and plane permutation: PASS");
    return 0;
}
