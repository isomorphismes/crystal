/* Check the triangles used for drawing, independently of the engine's plane
 * list, chosen normals and facet labels. All cases use normal redistribution. */
#include "../app/src/main/cpp/crystal_growth_surface.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static const double pi = 3.14159265358979323846;
static const double elapsed = 5.0;
/* The adapter rounds positions to float. Allow for that rounding in plane
 * residuals, intersections and sums over the triangles of one facet. */
static const double tolerance = 2e-5;

typedef struct {
    CrystalGrowth state;
    CrystalTriangle triangle[MAX_TRIANGLES];
} Sample;

static void evolve(Sample *sample, GrowthLaw law) {
    assert(growth_initialize(&sample->state, &law, 1));
    for (int step = 0; step < 250; ++step) assert(growth_step(&sample->state, .02));
    assert(fabs(sample->state.time - elapsed) < 1e-10);
    CrystalSurface surface;
    int count = 0;
    assert(growth_surface(&sample->state, &surface));
    assert(triangulate_surface(&surface, sample->triangle, &count));
    assert(count == GROWTH_FACES);
}

static GrowthVector point(Vector3 v) { return (GrowthVector){v.x, v.y, v.z}; }
static GrowthVector difference(GrowthVector a, GrowthVector b) {
    return (GrowthVector){a.x-b.x, a.y-b.y, a.z-b.z};
}
static double dot(GrowthVector a, GrowthVector b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}
static GrowthVector cross(GrowthVector a, GrowthVector b) {
    return (GrowthVector){a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}

/* Resolve the direction in the three vertex vectors. Nonnegative coefficients
 * put the hit inside the triangle. At a shared edge either face gives the hit. */
static double hit(const Sample *sample, GrowthVector d) {
    for (int i = 0; i < GROWTH_FACES; ++i) {
        CrystalTriangle t = sample->triangle[i];
        GrowthVector a = point(t.a), b = point(t.b), c = point(t.c);
        double x = dot(d, cross(b,c)), y = dot(d, cross(c,a)), z = dot(d, cross(a,b));
        if (x >= -1e-12 && y >= -1e-12 && z >= -1e-12)
            return sqrt(dot(d,d)) * dot(a, cross(b,c)) / (x+y+z);
    }
    assert(0 && "ray missed the closed surface");
    return NAN;
}

/* Fold the azimuth into the nearest prism or rhombohedral sector. Unlike the
 * producer this needs neither an orbit table nor a search through planes. */
static double quartz_radius(GrowthVector d, int hand) {
    double angle = atan2(d.z, d.x), radial = hypot(d.x, d.z);
    double prism = radial * cos(remainder(angle-pi/6, pi/3));
    double inverse = prism / (.12 + .30*elapsed);
    for (int pole = -1; pole <= 1; pole += 2) {
        double phase = angle - pole * hand * .12;
        double first = radial * cos(remainder(phase, 2*pi/3));
        double second = radial * cos(remainder(phase-pi/3, 2*pi/3));
        inverse = fmax(inverse, (first + pole*d.y) / (sqrt(2)*(.12 + .36*elapsed)));
        inverse = fmax(inverse, (second + pole*d.y) / (sqrt(2)*(.12 + .43*elapsed)));
    }
    return sqrt(dot(d,d)) / inverse;
}

static void quartz(void) {
    static Sample right, left;
    GrowthLaw law = growth_default_law(GROWTH_QUARTZ);
    law.handedness = 1;
    evolve(&right, law);
    law.handedness = -1;
    evolve(&left, law);
    double worst_fit = 0, worst_mirror = 0, signal = 0;
    for (int i = 0; i < 100; ++i) {
        GrowthVector d = i ? (GrowthVector){sin(i*.3), .7, cos(i*.3)} : (GrowthVector){1,4,-1};
        for (int sign = -1; sign <= 1; sign += 2) {
            GrowthVector ray = {d.x, sign*d.y, d.z}, reflected = {d.x, sign*d.y, -d.z};
            double expected = quartz_radius(ray, 1);
            assert(fabs(expected - quartz_radius(reflected, -1)) < 1e-10);
            assert(fabs(expected - growth_front_radius(&right.state, ray, elapsed)) < 1e-10);
            assert(fabs(expected - growth_front_radius(&left.state, reflected, elapsed)) < 1e-10);
            double a = hit(&right, ray), b = hit(&left, reflected), opposite = hit(&left, ray);
            assert(isfinite(a) && isfinite(b) && isfinite(opposite));
            worst_fit = fmax(worst_fit, fmax(fabs(a-expected), fabs(b-expected))/expected);
            worst_mirror = fmax(worst_mirror, fabs(a-b)/expected);
            signal = fmax(signal, fabs(a-opposite)/expected);
        }
    }
    printf("quartz\tmax_relative_fit_error=%.9g\tmax_mirror_error=%.9g\thandedness_signal=%.9g\n",
           worst_fit, worst_mirror, signal);
    assert(worst_mirror < tolerance);
    assert(worst_fit < tolerance);
    assert(signal > .01);
}

/* A plane normal is a signed integer triple. Test all three vertices on its
 * support, then measure actual area, not just a count of matching normals. */
static double area_on(const Sample *sample, GrowthVector normal, double distance) {
    double offset = distance * sqrt(dot(normal, normal));
    double area = 0;
    for (int i = 0; i < GROWTH_FACES; ++i) {
        CrystalTriangle t = sample->triangle[i];
        GrowthVector a = point(t.a), b = point(t.b), c = point(t.c);
        if (fabs(dot(a,normal)-offset) > tolerance || fabs(dot(b,normal)-offset) > tolerance ||
            fabs(dot(c,normal)-offset) > tolerance) continue;
        GrowthVector product = cross(difference(b,a), difference(c,a));
        assert(dot(product, normal) > 0);
        area += .5 * sqrt(dot(product,product));
    }
    return area;
}

static double check_area(const Sample *sample, GrowthVector n, double distance, double expected) {
    double actual = area_on(sample, n, distance);
    if (!(fabs(actual-expected) <= tolerance * (1 + expected))) {
        fprintf(stderr, "normal (%g,%g,%g) at %g has area %.9g, expected %.9g\n",
                n.x, n.y, n.z, distance, actual, expected);
        assert(0 && "wrong facet area");
    }
    return actual;
}

/* At t=5 the default pyrite is the intersection of a cube of half-width a
 * and the cyclic constraints 2|x|+|y| <= c. The {111} planes are outside it.
 * On 2x+y=c, z ranges between +/-min(4x-c,(c-x)/2). Integrate both linear
 * pieces, with the area factor sqrt(5), from (c-a)/2 through c/3 to a.
 * Slowing one family to .10 makes that family alone bound the whole body. */
static void cubic(GrowthMaterial kind, int slow) {
    static Sample sample;
    GrowthLaw law = growth_default_law(kind);
    if (slow >= 0) law.speed[slow] = .10;
    evolve(&sample, law);
    double a = .12 + elapsed * law.speed[0], b = .12 + elapsed * law.speed[1];
    double h = .12 + elapsed * law.speed[2], c = sqrt(5)*b;
    double cube = 0, pyritohedron = 0, octahedron = 0;
    if (kind == GROWTH_HALITE || slow == 0) cube = 4*a*a;
    else if (slow == 1) pyritohedron = sqrt(5)*c*c/8;
    else if (slow == 2) octahedron = 1.5*sqrt(3)*h*h;
    else {
        assert(2*a < c && c < 3*a && c < sqrt(3)*h);
        cube = 2*(c-2*a)*(c-a);
        double low = (c-a)/2, middle = c/3;
        pyritohedron = sqrt(5)*((middle-low)*(4*low-c+middle) + (a-middle)*(middle+(c-a)/2));
    }
    double area100 = 0, area210 = 0, area111 = 0;
    for (int x = -1; x <= 1; x += 2) {
        area100 += check_area(&sample, (GrowthVector){x,0,0}, a, cube);
        area100 += check_area(&sample, (GrowthVector){0,x,0}, a, cube);
        area100 += check_area(&sample, (GrowthVector){0,0,x}, a, cube);
        if (kind == GROWTH_HALITE) continue;
        for (int y = -1; y <= 1; y += 2) {
            area210 += check_area(&sample, (GrowthVector){2*x,y,0}, b, pyritohedron);
            area210 += check_area(&sample, (GrowthVector){0,2*x,y}, b, pyritohedron);
            area210 += check_area(&sample, (GrowthVector){y,0,2*x}, b, pyritohedron);
            for (int z = -1; z <= 1; z += 2)
                area111 += check_area(&sample, (GrowthVector){x,y,z}, h, octahedron);
        }
    }
    double total = 0;
    for (int i = 0; i < GROWTH_FACES; ++i) {
        CrystalTriangle t = sample.triangle[i];
        GrowthVector u = difference(point(t.b),point(t.a)), v = difference(point(t.c),point(t.a));
        GrowthVector product = cross(u,v);
        total += .5 * sqrt(dot(product,product));
    }
    assert(fabs(total-(area100+area210+area111)) < tolerance);
    printf("%s\tslow=%d\tarea100=%.9g\tarea210=%.9g\tarea111=%.9g\n",
           kind == GROWTH_HALITE ? "halite" : "pyrite", slow, area100, area210, area111);
}

int main(void) {
    quartz();
    for (int slow = -1; slow < 3; ++slow) cubic(GROWTH_PYRITE, slow);
    cubic(GROWTH_HALITE, -1);
    return 0;
}
