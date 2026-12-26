#include "wall.hpp"
#include "construct.hpp"

// A layer of a wall, which can stick out of its tile a bit. Layers of walls
// next to each other overlap there, but look the same. Indoors they stay thinner
// than a blackboard, which can stand in the middle of the wall's surface.
static void push_layer(GeneratedObject &object, float bottom, float top,
                       float width, Color color)
{
    object.push_colored_box(
        box3_translate(
            construct_box(Baseline::Bottom, {width, top - bottom, width}),
            {0.5f, bottom, 0.5f}),
        color);
}

GeneratedObject genmesh_generate_wall(WallLook look)
{
    GeneratedObject obj = {};
    const Color cut = Color::hex(0x5A4A40FF);

    switch (look)
    {
    case WallLook::outdoor:
        push_layer(obj, 0, 1.86f, 1, Color::hex(0xC9BFAFFF));
        push_layer(obj, 0, 0.3f, 1.06f, Color::hex(0x9A948CFF));
        push_layer(obj, 1.86f, 2, 1.1f, Color::hex(0x9A948CFF));
        break;
    case WallLook::indoor:
        push_layer(obj, 0, 1.96f, 1, Color::hex(0xF3E6CBFF));
        push_layer(obj, 0, 0.66f, 1.012f, Color::hex(0xA8744CFF));
        push_layer(obj, 0.66f, 0.73f, 1.024f, Color::hex(0x7E5233FF));
        push_layer(obj, 0, 0.12f, 1.024f, Color::hex(0x7E5233FF));
        push_layer(obj, 1.96f, 2, 1.024f, cut);
        break;
    case WallLook::indoor_low:
        push_layer(obj, 0, 0.26f, 1, Color::hex(0xA8744CFF));
        push_layer(obj, 0.26f, 0.3f, 1.03f, cut);
        break;
    }
    obj.cover(Color::hex(0xC9BFAFFF), Surface::masonry);
    obj.cover(Color::hex(0x9A948CFF), Surface::rock);
    obj.cover(Color::hex(0xF3E6CBFF), Surface::plaster);
    obj.cover(Color::hex(0xA8744CFF), Surface::wood);
    obj.cover(Color::hex(0x7E5233FF), Surface::wood);
    return obj;
}
