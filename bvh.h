#ifndef BVH_H
#define BVH_H

#include "bounds.h"
#include "hittable.h"

#include <utility>
#include <vector>

// Store primitives in leaf order. Traversal never allocates or takes a lock.
template<class Primitive>
class bvh final : public hittable {
  public:
    explicit bvh(std::vector<Primitive> objects) : objects(std::move(objects)) {
        if (!this->objects.empty())
            build(0, this->objects.size(), 0);
    }

    bool hit(const ray& r, interval t, hit_record& rec) const override {
        return !nodes.empty() && visit<false>(0, r, slab_ray(r), t, rec);
    }

    bool occluded(const ray& r, interval t) const {
        hit_record ignored;
        return !nodes.empty() && visit<true>(0, r, slab_ray(r), t, ignored);
    }

  private:
    struct node {
        bounds box;
        std::size_t first, count;  // Internal nodes use count == 0 and first points right.
        int axis;
    };

    std::vector<Primitive> objects;
    std::vector<node> nodes;

    std::size_t build(std::size_t begin, std::size_t end, int depth) {
        const auto index = nodes.size();
        bounds box, centers;
        for (auto i = begin; i < end; ++i) {
            const auto b = objects[i].bounding_box();
            box.include(b.low);
            box.include(b.high);
            centers.include(objects[i].centroid());
        }

        const auto size = centers.high - centers.low;
        int axis = size[0] > size[1] ? 0 : 1;
        if (size[2] > size[axis])
            axis = 2;
        nodes.push_back({box, begin, end-begin, axis});
        if (end-begin <= 4 || size[axis] == 0)
            return index;

        const double split = centers.low[axis] + 0.5 * size[axis];
        auto middle = std::partition(objects.begin()+begin, objects.begin()+end,
            [=](const Primitive& p) { return p.centroid()[axis] < split; });
        auto mid = std::size_t(middle - objects.begin());
        // Bound recursion even with highly skewed or coincident centroids.
        if (mid == begin || mid == end || depth >= 32) {
            mid = begin + (end-begin)/2;
            std::nth_element(objects.begin()+begin, objects.begin()+mid, objects.begin()+end,
                [=](const Primitive& a, const Primitive& b) {
                    return a.centroid()[axis] < b.centroid()[axis];
                });
        }
        build(begin, mid, depth+1);  // The left child immediately follows its parent.
        const auto right = build(mid, end, depth+1);
        nodes[index].first = right;
        nodes[index].count = 0;
        return index;
    }

    template<bool any>
    bool visit(std::size_t i, const ray& r, const slab_ray& slab, interval& t, hit_record& rec) const {
        const auto& n = nodes[i];
        if (!n.box.hit(r, slab, t))
            return false;
        if (!n.count) {
            // Test the nearer side first so the far child can use a shorter interval.
            auto first = i+1, second = n.first;
            if (r.direction()[n.axis] < 0)
                std::swap(first, second);
            const bool found = visit<any>(first, r, slab, t, rec);
            if (any && found)
                return true;
            return visit<any>(second, r, slab, t, rec) || found;
        }
        bool found = false;
        for (auto j = n.first; j < n.first + n.count; ++j) {
            if (objects[j].hit(r, t, rec)) {
                if (any)
                    return true;
                t.max = rec.t;
                found = true;
            }
        }
        return found;
    }
};

#endif
