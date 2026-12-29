/* Include the actual translation unit so the probe can inspect static radial_limit. */
#include "crystal_growth.c"
#include <assert.h>

static int compare_distance(const void *a, const void *b) {
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(void) {
    const GrowthLaw law = growth_default_law(GROWTH_BISMUTH);
    CrystalGrowth state;
    assert(growth_initialize(&state, &law, 1));
    const GrowthVector negative_x = {-1, 0, 0};
    const double time = .04;
    int failed = 0;
    puts("order\tnearest\tsecond\tsorted_second\tedge_weight");
    for (int order = 0; order < 2; ++order) {
        /* The default material frame is the identity. The dot product with
           negative_x is simply the negated first component of a normal. */
        double distances[GROWTH_PLANES + 1] = {law.seed_radius + time * law.baseline};
        int count = 1;
        for (int i = 0; i < state.plane_count; ++i) {
            GrowthPlane p = state.planes[i];
            if (-p.normal.x > 1e-12)
                distances[count++] = (law.seed_radius + time * p.speed) / (-p.normal.x);
        }
        qsort(distances, count, sizeof(double), compare_distance);
        assert(count > 2 && fabs(distances[0] - distances[1]) <= 1e-12);
        double second;
        double first = radial_limit(&state, negative_x, time, NULL, &second);
        double edge = exp(-25 * fmax(0, second - first) / fmax(first, .001));
        printf("%s\t%.12g\t%.12g\t%.12g\t%.12g\n",
               order ? "reversed" : "original", first, second, distances[1], edge);
        if (fabs(first - distances[0]) > 1e-12 || fabs(second - distances[1]) > 1e-12) failed = 1;
        for (int i = 0; i < state.plane_count / 2; ++i) {
            int j = state.plane_count - 1 - i;
            GrowthPlane temp = state.planes[i];
            state.planes[i] = state.planes[j];
            state.planes[j] = temp;
        }
    }
    assert(growth_step(&state, .02) && growth_step(&state, .02));
    printf("node12_radius\t%.12g\n", length(state.position[12]));
    return failed;
}
