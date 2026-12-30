#include <assert.h>
#include <math.h>
#include "../app/src/main/cpp/diagnostic_state.h"
int main(void) {
    CrystalZoom z;
    crystal_zoom_reset(&z);
    z.minimum=.2f;
    z.maximum=21;
    crystal_zoom_touches(&z,1,7,-1,0);
    crystal_zoom_touches(&z,2,7,9,100);
    assert(z.distance==2.6f);
    crystal_zoom_touches(&z,2,9,7,200);
    assert(z.distance==1.3f);
    crystal_zoom_touches(&z,1,9,-1,0);
    crystal_zoom_touches(&z,2,9,12,300);
    assert(z.distance==1.3f);
    crystal_zoom_touches(&z,2,9,12,.5f);
    crystal_zoom_touches(&z,2,9,12,100);
    assert(z.distance==1.3f);
    crystal_zoom_touches(&z,2,9,12,50);
    assert(z.distance==2.6f);
    crystal_zoom_touches(&z,2,7,7,100);
    assert(!z.pinching);
    crystal_zoom_touches(&z,2,7,9,NAN);
    assert(!z.pinching);
    crystal_zoom_apply(&z,1000);
    assert(z.distance==21 && z.maximum_hit);
    crystal_zoom_apply(&z,.01f);
    assert(z.distance==.2f && z.minimum_hit);
    crystal_zoom_apply(&z,NAN);
    assert(z.distance==.2f);
    return 0;
}
