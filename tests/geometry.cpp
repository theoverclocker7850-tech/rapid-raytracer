#include "../bvh.h"
#include "../hittable_list.h"
#include "../material.h"
#include "../triangle.h"

#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

void triangle_tests() {
    const auto paint = make_shared<lambertian>(color(0.5,0.5,0.5));
    const triangle face({0,0,0}, {1,0,0}, {0,1,0}, paint);
    const ray front({0.25,0.25,4}, {0,0,-2});
    const ray back({0.25,0.25,-1}, {0,0,1});
    hit_record rec;
    check(face.hit(front, {0,3}, rec) && rec.t == 2 && rec.p.z() == 0, "front intersection");
    check(rec.front_face && rec.normal.z() == 1 && rec.mat == paint.get(), "front material");
    check(face.hit(back, {0,3}, rec) && !rec.front_face && rec.normal.z() == -1, "back normal");
    check(!face.hit(front, {2,4}, rec) && !face.hit(front, {0,2}, rec), "open interval");
    check(!face.hit({{0.25,0.25,0},{1,0,0}}, {0,10}, rec), "parallel ray");
    check(!face.hit({{0.75,0.75,1},{0,0,-1}}, {0,10}, rec), "outside triangle");
    check(!face.hit({{0.25,0.25,1},{0,0,1}}, {0,10}, rec), "behind ray");
    const triangle degenerate({0,0,0}, {1,0,0}, {2,0,0}, paint);
    check(!degenerate.hit(front, {0,3}, rec), "degenerate triangle");
}

void hierarchy_tests() {
    std::vector<triangle> faces;
    hittable_list linear;
    for (int layer = 0; layer < 6; ++layer) {
        double z = layer;
        const auto m = make_shared<lambertian>(color(layer/6.0,0,0));
        faces.emplace_back(point3(0,0,z),point3(1,0,z),point3(0,1,z),m);
        faces.emplace_back(point3(1,1,z),point3(0,1,z),point3(1,0,z),m);
    }
    for (const auto& face : faces)
        linear.add(make_shared<triangle>(face));
    const bvh<triangle> tree(std::move(faces));

    // Axis-parallel rays include the box boundaries, corners and shared diagonal.
    for (int direction : {-1,1}) {
        for (int i = -1; i <= 9; ++i) {
            for (int j = -1; j <= 9; ++j) {
                ray r({i/8.0,j/8.0,direction==1 ? -2.0 : 7.0}, {0,0,double(direction)});
                hit_record expected{}, got{};
                bool hit = linear.hit(r,{0,10},expected);
                check(tree.hit(r,{0,10},got) == hit, "hierarchy visibility");
                check(hit == (i>=0 && i<=8 && j>=0 && j<=8), "shared edge or boundary");
                if (hit)
                    check(got.t==2 && got.t==expected.t && got.mat==expected.mat, "closest face");
                check(!tree.occluded(r,{0,1.9}) && tree.occluded(r,{0,2.1})==hit, "shadow length");
            }
        }
    }
}
}

int main() {
    triangle_tests();
    hierarchy_tests();
}
