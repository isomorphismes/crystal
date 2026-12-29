#include "crystal_growth_surface.h"
#include "crystal_render.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

/* Two coordinates must each lie near one common signed cube face at
   both endpoints. The third coordinate may vary along the cube edge. */
static int follows_cube_edge(Vector3 a, Vector3 b, double h, double tolerance) {
    double x[3] = {a.x, a.y, a.z}, y[3] = {b.x, b.y, b.z};
    int common = 0;
    for (int axis = 0; axis < 3; ++axis) {
        if (x[axis] * y[axis] > 0 &&
            fabs(fabs(x[axis]) - h) < tolerance &&
            fabs(fabs(y[axis]) - h) < tolerance) common++;
    }
    return common >= 2;
}

int main(void) {
    puts("law\tstep\tsegments\ton_edge_1e-5\ton_edge_5pct\toff_edge_5pct");
    int failed = 0;
    for (int variant = 0; variant < 2; ++variant) {
        GrowthLaw law = growth_default_law(GROWTH_HALITE);
        if (variant == 0) law.redistribution = 0; /* tests/growth_render.c */
        CrystalGrowth state;
        assert(growth_initialize(&state, &law, 1));
        for (int step = 1; step <= (variant ? 10000 : 200); ++step) {
            assert(growth_step(&state, .02));
            if (step != 200 && step != 10000) continue;
            CrystalSurface surface;
            assert(growth_surface(&state, &surface));
            CrystalEdge edges[MAX_NET_EDGES];
            int count = collect_boundary_edges(&surface, edges);
            assert(count > 0);
            const double h = .12 + .24 * state.time;
            int strict = 0, loose = 0;
            for (int e = 0; e < count; ++e) {
                Vector3 a = surface.embedding.nodes[edges[e].a].position;
                Vector3 b = surface.embedding.nodes[edges[e].b].position;
                strict += follows_cube_edge(a, b, h, 1e-5);
                loose += follows_cube_edge(a, b, h, .05 * h);
            }
            printf("%s\t%d\t%d\t%d\t%d\t%d\n",
                   variant ? "default" : "control", step, count, strict, loose, count - loose);
            if (!variant) assert(count == 48 && strict == 48);
            if (variant && loose < count) failed = 1;
        }
    }
    return failed;
}
