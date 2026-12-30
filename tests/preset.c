#include "../app/src/main/cpp/crystal_preset.h"
#include <assert.h>
int main(void) {
    CrystalPreset preset;
    for(int i=0;i<4;i++) {
        assert(crystal_preset((GrowthMaterial)i,crystal_recipe[i],&preset));
        assert((int)preset.law.material==i && preset.law.hopper==(i==GROWTH_BISMUTH));
        assert(preset.spin>0 && preset.color.a==255);
        assert(!crystal_preset((GrowthMaterial)i,crystal_recipe[(i+1)%4],&preset));
    }
    assert(!crystal_preset(GROWTH_QUARTZ,"return 'quartz',0,false,1,2,3,0",&preset));
    assert(!crystal_preset(GROWTH_QUARTZ,"return 'quartz',1,true,1,2,3,0",&preset));
    assert(!crystal_preset(GROWTH_QUARTZ,"return 'quartz',1,false,1,2,3,0/0",&preset));
    assert(crystal_preset(GROWTH_QUARTZ,"return 'quartz',-1,false,1,2,3,0",&preset));
    assert(preset.law.handedness==-1);
    CrystalGrowth left,right;
    assert(growth_initialize(&left,&preset.law,1));
    assert(crystal_preset(GROWTH_QUARTZ,crystal_recipe[1],&preset));
    assert(growth_initialize(&right,&preset.law,1));
    GrowthVector ray={1,1,.5};
    assert(fabs(growth_front_radius(&left,ray,5)-growth_front_radius(&right,ray,5))>.01);
    puts("Four Lua material choices, package identity, invalid options and Quartz handedness passed");
}
