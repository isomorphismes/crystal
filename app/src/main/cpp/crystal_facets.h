/* Private to crystal_growth.c. Construct a sampling of the moving front.
 * A plane cuts a convex polygon out of the other half spaces. Use these
 * polygons only once the baseline sphere contains ALL of their corners.
 * During nucleation the spherical parts still need the radial sampler. */
#ifndef CRYSTAL_FACETS_H
#define CRYSTAL_FACETS_H

typedef struct {
    GrowthVector point[GROWTH_NODES];
    GrowthFace face[GROWTH_FACES];
    int nodes, faces;
} FacetSampling;

static double plane_offset(const CrystalGrowth *s, int index) {
    return s->law.seed_radius + s->time*s->planes[index].speed;
}

static bool add_facet_triangle(FacetSampling *mesh, int a, int b, int c) {
    if (mesh->faces >= GROWTH_FACES || a == b || b == c || c == a) return false;
    mesh->face[mesh->faces++] = (GrowthFace){{a,b,c}};
    return true;
}

/* Intersect a square in the supporting plane with each remaining half space.
 * Its starting half-width exceeds the radius of the bounding sphere, so a
 * surviving artificial edge always causes deferral to the radial sampler. */
static bool clip_support(const CrystalGrowth *s, const int order[], int index,
                         double cap, FacetSampling *mesh) {
    GrowthVector normal = s->planes[index].normal;
    double offset = plane_offset(s,index);
    GrowthVector origin = scale(normal,offset);
    GrowthVector reference = fabs(normal.x)<.8 ? (GrowthVector){1,0,0} : (GrowthVector){0,1,0};
    GrowthVector x = scale(unit(cross(reference,normal)),2*cap);
    GrowthVector y = cross(normal,x);
    enum { capacity = GROWTH_PLANES+5 };
    GrowthVector a[capacity], b[capacity];
    a[0]=sub(sub(origin,x),y);
    a[1]=sub(add(origin,x),y);
    a[2]=add(add(origin,x),y);
    a[3]=add(sub(origin,x),y);
    int count=4;
    for (int k=0;k<s->plane_count;k++) {
        int j=order[k];
        if (j==index) continue;
        GrowthVector n=s->planes[j].normal;
        double h=plane_offset(s,j);
        int written=0;
        for (int i=0;i<count;i++) {
            GrowthVector from=a[i], to=a[(i+1)%count];
            double u=dot(n,from)-h, v=dot(n,to)-h;
            if (written>capacity-2) return false;
            if (u<=0) b[written++]=from;
            if ((u<0 && v>0) || (u>0 && v<0))
                b[written++]=add(from,scale(sub(to,from),u/(u-v)));
        }
        if (written<3) return true;
        count=written;
        memcpy(a,b,(size_t)count*sizeof(*a));
    }

    int ids[capacity], corners=0;
    GrowthVector sum={0};
    for (int i=0;i<count;i++) {
        if (length(a[i])>cap*(1+1e-10)) return false;
        int id=0;
        while (id<mesh->nodes && length(sub(a[i],mesh->point[id]))>cap*1e-9) id++;
        if (id==mesh->nodes) {
            if (id>=GROWTH_NODES) return false;
            mesh->point[mesh->nodes++]=a[i];
        }
        if (corners && (id==ids[corners-1] || id==ids[0])) continue;
        ids[corners++]=id;
        sum=add(sum,mesh->point[id]);
    }
    if (corners<3) return true;
    if (corners==3) return add_facet_triangle(mesh,ids[0],ids[1],ids[2]);
    if (mesh->nodes>=GROWTH_NODES) return false;
    int center=mesh->nodes++;
    mesh->point[center]=scale(sum,1.0/corners);
    for (int i=0;i<corners;i++)
        if (!add_facet_triangle(mesh,center,ids[i],ids[(i+1)%corners])) return false;
    return true;
}

/* Allocate spare samples to long edges. Split both adjacent triangles at
 * the same point. This cannot create a diagonal across a material ridge. */
static bool split_longest_edge(FacetSampling *mesh) {
    int a=-1,b=-1;
    double largest=0;
    for (int i=0;i<mesh->faces;i++) {
        const int *ids=mesh->face[i].node;
        for (int k=0;k<3;k++) {
            int p=ids[k], q=ids[(k+1)%3];
            if (p>q) continue;
            GrowthVector d=sub(mesh->point[p],mesh->point[q]);
            double squared=dot(d,d);
            if (squared>largest*(1+1e-10)) { largest=squared; a=p; b=q; }
        }
    }
    if (a<0 || mesh->nodes>=GROWTH_NODES) return false;
    int midpoint=mesh->nodes++, before=mesh->faces;
    mesh->point[midpoint]=scale(add(mesh->point[a],mesh->point[b]),.5);
    for (int i=0;i<before;i++) {
        const int *ids=mesh->face[i].node;
        for (int k=0;k<3;k++) {
            int p=ids[k], q=ids[(k+1)%3], r=ids[(k+2)%3];
            if ((p==a && q==b) || (p==b && q==a)) {
                mesh->face[i]=(GrowthFace){{p,midpoint,r}};
                if (!add_facet_triangle(mesh,midpoint,q,r)) return false;
                break;
            }
        }
    }
    return mesh->faces==before+2;
}

static bool conform_to_facets(CrystalGrowth *s) {
    double cap=s->law.seed_radius+s->time*s->law.baseline;
    FacetSampling mesh={0};
    int order[GROWTH_PLANES];
    for (int i=0;i<s->plane_count;i++) {
        int j=i;
        while (j && plane_before(s->planes[i],s->planes[order[j-1]])) {
            order[j]=order[j-1];
            j--;
        }
        order[j]=i;
    }
    for (int i=0;i<s->plane_count;i++)
        if (!clip_support(s,order,order[i],cap,&mesh)) return false;
    if (mesh.nodes<4 || mesh.faces!=2*mesh.nodes-4) return false;
    while (mesh.nodes<GROWTH_NODES)
        if (!split_longest_edge(&mesh)) return false;
    if (mesh.faces!=GROWTH_FACES) return false;
    /* A vanishing facet at a change of habit can be valid in double but
     * too small for the float adapter. Keep the previous sampling then. */
    for (int i=0;i<mesh.faces;i++) {
        const int *ids=mesh.face[i].node;
        GrowthVector a=mesh.point[ids[0]], b=mesh.point[ids[1]], c=mesh.point[ids[2]];
        if (length(cross(sub(b,a),sub(c,a)))<2e-5) return false;
    }
    for (int i=0;i<mesh.nodes;i++)
        s->direction[i]=unit(world(&s->law,mesh.point[i]));
    memcpy(s->face,mesh.face,sizeof(mesh.face));
    return true;
}
#endif
