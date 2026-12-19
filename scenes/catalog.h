#ifndef SCENES_CATALOG_H
#define SCENES_CATALOG_H

#include "chips.h"
#include "rack.h"
#include "weekend.h"

#include <memory>
#include <string>

// Only the selected scene allocates its geometry and builds a hierarchy.
inline std::unique_ptr<integrator> make_scene(const std::string& name, camera& cam) {
    using scene_ptr = std::unique_ptr<integrator>;
    if (name == "default")
        return scene_ptr(new weekend::scene(cam));
    if (name == "chips")
        return scene_ptr(new studio::scene(chips::setup(cam)));
    if (name == "rack")
        return scene_ptr(new studio::scene(rack::setup(cam)));
    return nullptr;
}

#endif
