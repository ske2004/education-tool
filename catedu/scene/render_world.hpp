#pragma once

#include "catedu/genobj/render.hpp"
#include "catedu/rendering/3d/pbr.hpp"
#include "catedu/rendering/resource_spec.hpp"
#include "room.hpp"
#include "world.hpp"

GenResources get_genres(ResourceSpec &resources);

// Where an object sits in its place.
Matrix4 place_object_matrix(const Object &object);
// Emits the model instances an object is drawn with, relative to `matrix`.
// Walls look different in a room.
void emit_place_object(GenSink sink, const GenResources &resources,
                       const Object &object, Matrix4 matrix,
                       const Room &room = {});
// Emits the floor every place stands on.
void emit_place_ground(GenSink sink, const GenResources &resources,
                       const Place &place);
// Characters around the `closeup` object aren't drawn, because they'd stand in
// the way of a camera that looks at it from up close. `parts` replace its idle
// part.
void render_place(Place &place, Renderer &renderer, ResourceSpec &resources,
                  float time_of_day, const Object *closeup = nullptr,
                  const GeneratedObject *parts = nullptr);
