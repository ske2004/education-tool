"""Builds the prop models in assets/models with Blender's Python package.

Only needed when changing a model, since the built files are committed. bpy
needs the Python version it was built for (3.13 for bpy 5.1-5.3):

    python3.13 -m venv ~/.venvs/bpy && ~/.venvs/bpy/bin/pip install bpy
    ~/.venvs/bpy/bin/python scripts/models/build.py             # every model
    ~/.venvs/bpy/bin/python scripts/models/build.py bench       # just one

Models are written in the engine's coordinates: Y is up, one unit is one tile
and the ground is at y = 0. All of them share the colors in palette.png, except
for the globe's ball, which has a map drawn from continents.json. A new prop also has to be listed in catedu/resources/resources.cpp and
catedu/genobj/prop.cpp.
"""

import json
import math
import struct
import sys
from pathlib import Path

import bpy  # Has to come first: it provides bmesh and mathutils.
import bmesh
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets" / "models"
sys.path.insert(0, str(ROOT / "agents"))
from viewport import save_png  # noqa: E402

# Append new colors at the end: built models refer to them by position.
PALETTE = {
    "wood": 0x96562CFF,
    "metal": 0x4A5058FF,
    "metal_dark": 0x2F343AFF,
    "lamp": 0xFFF0B8FF,
    "wood_dark": 0x6B3F22FF,
    "stone": 0x8C8F94FF,
    "stone_light": 0xB4B7BBFF,
    "water": 0x4FA8F0FF,
    "terracotta": 0xB9623AFF,
    "soil": 0x4A3222FF,
    "leaf": 0x2F8F3AFF,
    "leaf_light": 0x4DB04AFF,
    "petal": 0xF04C9AFF,
    "petal_center": 0xFFD23FFF,
    "book_red": 0xB23A3AFF,
    "book_blue": 0x2F5FA8FF,
    "book_green": 0x3B8052FF,
    "book_yellow": 0xE0A93BFF,
    "white": 0xECEFF1FF,
    "board": 0x2C5A47FF,
    "ocean": 0x2F78C4FF,
    "tint": 0xFFFFFFFF,  # Parts that the engine gives a color
    "ink": 0x26262EFF,
    "lips": 0xB5564EFF,
    "wool": 0xF6F1E6FF,
    "fleece_skin": 0x4B4550FF,
    "cream": 0xF3E7CDFF,
    "brass": 0xD9A83CFF,
    "fabric": 0x2F7F86FF,
    "fabric_light": 0x58A6A8FF,
    "fabric_red": 0xA63D40FF,
    "copper": 0x5FA58AFF,
    "purple": 0x9A4FC0FF,
    "carrot": 0xF0882EFF,
    "cabbage": 0x9CCB6BFF,
    "straw": 0xDDBB5CFF,
    "scales": 0x5F7F3AFF,
    "magic": 0x6748C8FF,
    "potion": 0x52E0A4FF,
    "paving": 0xA39C92FF,
    "paving_dark": 0x8C857CFF,
    "red_cabbage": 0x8A3F7DFF,
    "linden": 0x4A9A3CFF,
    "linden_light": 0x6DB548FF,
    "birch_leaf": 0x86B84AFF,
    "birch_leaf_light": 0xA6CC5CFF,
    "birch_bark": 0xE4DFD3FF,
    "spruce": 0x2A6B4AFF,
    "spruce_light": 0x3B8258FF,
    "blade": 0x4F9A36FF,
    "blade_light": 0x7DBB48FF,
    "blade_dry": 0xA89F58FF,
}
CELLS = 8  # The palette is a grid of CELLS x CELLS colors...
CELL_PX = 8  # ...each a square this wide, so filtering doesn't mix them.

# Turns the engine's Y-up axes into Blender's Z-up ones. The exporter undoes it.
TO_BLENDER = Matrix(((1, 0, 0), (0, 0, -1), (0, 1, 0))).to_4x4()


# What colors are made of, with the numbers from catedu/rendering/surface.hpp
SURFACES = {
    3: ("water", "ocean"),
    8: ("wood", "wood_dark"),
    9: (
        "leaf", "leaf_light", "cabbage", "straw", "linden", "linden_light",
        "birch_leaf", "birch_leaf_light", "spruce", "spruce_light",
    ),
    10: ("metal", "metal_dark", "brass", "copper"),
    12: ("stone", "stone_light", "terracotta", "soil", "paving", "paving_dark"),
    13: ("blade", "blade_light", "blade_dry"),
}


def write_palette_surfaces(path):
    size = CELLS * CELL_PX
    names = list(PALETTE)
    found = {name: number for number, group in SURFACES.items() for name in group}
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            cell = y // CELL_PX * CELLS + x // CELL_PX
            name = names[cell] if cell < len(names) else None
            pixels += bytes((found.get(name, 0), 0, 0, 255))
    save_png(path, size, size, bytes(pixels))


def write_palette(path):
    size = CELLS * CELL_PX
    colors = list(PALETTE.values())
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            cell = y // CELL_PX * CELLS + x // CELL_PX
            color = colors[cell] if cell < len(colors) else 0xFF00FFFF
            pixels += color.to_bytes(4, "big")
    save_png(path, size, size, bytes(pixels))


class Builder:
    """Collects colored parts into a single mesh."""

    def __init__(self):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.texture = "palette.png"

    def _add(self, part, color, matrix):
        """Adds a part. `color` is a name or a function from a face to one."""
        part.transform(matrix)
        part.normal_update()
        verts = {vert: self.bm.verts.new(vert.co) for vert in part.verts}
        for face in part.faces:
            cell = list(PALETTE).index(color(face) if callable(color) else color)
            u = (cell % CELLS + 0.5) / CELLS
            v = 1 - (cell // CELLS + 0.5) / CELLS  # Blender's v points up.
            new_face = self.bm.faces.new([verts[vert] for vert in face.verts])
            for loop in new_face.loops:
                loop[self.uv].uv = (u, v)
        part.free()

    def box(self, center, size, color, bevel=0.012, tilt=0):
        """A box tilted around X by `tilt` degrees. A `bevel` of 0 keeps it sharp."""
        part = bmesh.new()
        bmesh.ops.create_cube(part, size=1)
        bmesh.ops.scale(part, vec=size, verts=part.verts)
        if bevel:
            bmesh.ops.bevel(
                part, geom=part.edges[:], offset=bevel, segments=1, affect="EDGES"
            )
        rotation = Matrix.Rotation(math.radians(tilt), 4, "X")
        self._add(part, color, Matrix.Translation(center) @ rotation)

    def soft_box(self, center, size, color, radius, top=(1, 1)):
        """A box with round edges. `top` scales its upper end along X and Z."""
        part = bmesh.new()
        bmesh.ops.create_cube(part, size=1)
        bmesh.ops.scale(part, vec=size, verts=part.verts)
        bmesh.ops.bevel(
            part, geom=part.edges[:], offset=radius, segments=3, profile=0.5,
            affect="EDGES",
        )  # fmt: skip
        for vert in part.verts:
            height = vert.co.y / size[1] + 0.5
            vert.co.x *= 1 + (top[0] - 1) * height
            vert.co.z *= 1 + (top[1] - 1) * height
        self._add(part, color, Matrix.Translation(center))

    def tube(self, start, end, radius, color, end_radius=None, sides=12):
        """A capped cylinder or cone between two points."""
        start, end = Vector(start), Vector(end)
        part = bmesh.new()
        bmesh.ops.create_cone(
            part,
            cap_ends=True,
            segments=sides,
            radius1=radius,
            radius2=radius if end_radius is None else end_radius,
            depth=(end - start).length,
        )
        rotation = (end - start).to_track_quat("Z", "Y").to_matrix().to_4x4()
        self._add(part, color, Matrix.Translation((start + end) / 2) @ rotation)

    def ball(self, center, size, color, detail=1):
        """A low-poly ball. `size` is its radius along each axis."""
        part = bmesh.new()
        bmesh.ops.create_icosphere(part, subdivisions=detail, radius=1)
        bmesh.ops.scale(part, vec=size, verts=part.verts)
        self._add(part, color, Matrix.Translation(center))

    def clump(self, center, size, color, seed, bumps=0.16):
        """A ball of leaves with an uneven outline."""
        part = bmesh.new()
        bmesh.ops.create_icosphere(part, subdivisions=3, radius=1)
        for vert in part.verts:
            x, y, z = vert.co
            wave = (
                math.sin(x * 4.1 + seed * 1.7) + math.sin(y * 4.7 + seed * 2.9)
                + math.sin(z * 4.3 + seed * 0.7) + math.sin((x + y + z) * 7 + seed)
            ) / 4  # fmt: skip
            vert.co *= 1 + bumps * wave
        bmesh.ops.scale(part, vec=size, verts=part.verts)
        self._add(part, color, Matrix.Translation(center))

    def lathe(self, profile, color, sides=16):
        """Spins an outline of (radius, y) points around the Y axis.

        The outline has to start and end on the axis, going bottom to top.
        """
        part = bmesh.new()
        rings = []
        for radius, y in profile:
            count = sides if radius else 1
            rings.append(
                [
                    part.verts.new(
                        (
                            radius * math.cos(math.tau * i / count),
                            y,
                            radius * math.sin(math.tau * i / count),
                        )
                    )
                    for i in range(count)
                ]
            )
        for low, high in zip(rings, rings[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                corners = [
                    low[i % len(low)],
                    high[i % len(high)],
                    high[j % len(high)],
                    low[j % len(low)],
                ]
                part.faces.new(list(dict.fromkeys(corners)))
        self._add(part, color, Matrix())

    def _extrude(self, outline, depths, color, place):
        """Pulls a convex outline between two depths. `place` gives the corners."""
        part = bmesh.new()
        ends = [[part.verts.new(place(p, d)) for p in outline] for d in depths]
        part.faces.new(ends[0])
        part.faces.new(ends[1])
        for i in range(len(outline)):
            j = (i + 1) % len(outline)
            part.faces.new([ends[0][i], ends[0][j], ends[1][j], ends[1][i]])
        bmesh.ops.recalc_face_normals(part, faces=part.faces[:])
        self._add(part, color, Matrix())

    def prism(self, outline, reach, color):
        """An outline of (z, y) points, pulled to both sides along X."""
        self._extrude(outline, (-reach, reach), color, lambda p, d: (d, p[1], p[0]))

    def prism_front(self, outline, depths, color):
        """An outline of (x, y) points, pulled along Z."""
        self._extrude(outline, depths, color, lambda p, d: (p[0], p[1], d))

    def prism_flat(self, outline, heights, color):
        """An outline of (x, z) points that lies flat, pulled along Y."""
        self._extrude(outline, heights, color, lambda p, d: (p[0], d, p[1]))

    def frustum(self, low, high, bottom, top, color):
        """A square block that's `low` wide to each side at the bottom, and `high`
        at the top."""
        part = bmesh.new()
        ends = [
            [part.verts.new((x * reach, y, z * reach)) for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            for reach, y in ((low, bottom), (high, top))
        ]
        part.faces.new(ends[0])
        part.faces.new(ends[1])
        for i in range(4):
            j = (i + 1) % 4
            part.faces.new([ends[0][i], ends[0][j], ends[1][j], ends[1][i]])
        bmesh.ops.recalc_face_normals(part, faces=part.faces[:])
        self._add(part, color, Matrix())

    def map_ball(self, radius, texture, sides=48, rings=24):
        """A ball around the origin, wrapped in a map of the world."""
        self.texture = texture

        def corner(column, row):
            u, v = column / sides, row / rings
            place = globe_direction(u * 360 - 180, v * 180 - 90) * radius
            return place, (u, v)

        verts = {}
        for row in range(rings):
            for column in range(sides):
                corners = [
                    corner(column, row),
                    corner(column, row + 1),
                    corner(column + 1, row + 1),
                    corner(column + 1, row),
                ]
                # At the poles two of the corners are the same place.
                if row == 0:
                    del corners[3]
                elif row == rings - 1:
                    del corners[2]
                face = []
                for place, _ in corners:
                    key = tuple(round(value, 5) + 0.0 for value in place)
                    if key not in verts:
                        verts[key] = self.bm.verts.new(place)
                    face.append(verts[key])
                for loop, (_, uv) in zip(self.bm.faces.new(face).loops, corners):
                    loop[self.uv].uv = uv

    def export(self, name):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.bm.transform(TO_BLENDER)
        bmesh.ops.triangulate(self.bm, faces=self.bm.faces[:])
        mesh = bpy.data.meshes.new(name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        # Round cylinders, but keep bevels and corners crisp.
        mesh.shade_smooth()
        mesh.set_sharp_from_angle(angle=math.radians(35))

        material = bpy.data.materials.new("palette")
        material.use_nodes = True
        nodes = material.node_tree.nodes
        texture = nodes.new("ShaderNodeTexImage")
        texture.image = bpy.data.images.load(str(OUT / self.texture))
        shader = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
        shader.inputs["Roughness"].default_value = 0.5
        material.node_tree.links.new(
            texture.outputs["Color"], shader.inputs["Base Color"]
        )
        mesh.materials.append(material)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, mesh))

        path = OUT / f"{name}.gltf"
        bpy.ops.export_scene.gltf(
            filepath=str(path),
            export_format="GLTF_SEPARATE",
            export_keep_originals=True,  # Refer to the texture, don't copy it.
            export_animations=False,
            export_yup=True,
        )
        return path


def check(path):
    """Raises an error if the engine's loader (model.cpp) can't read the model."""
    gltf = json.loads(path.read_text())

    def require(ok, message):
        if not ok:
            raise ValueError(f"{path.name}: {message}")

    for key in ("nodes", "meshes", "materials", "images", "buffers"):
        require(len(gltf.get(key, [])) == 1, f"needs exactly one of {key}")
    node = gltf["nodes"][0]
    require(
        not {"matrix", "translation", "rotation", "scale"} & node.keys(),
        "the loader ignores node transforms",
    )
    texture = f"{path.stem}.png" if path.stem in MAPPED else "palette.png"
    require(gltf["images"][0].get("uri") == texture, f"must use {texture}")
    require(len(gltf["meshes"][0]["primitives"]) == 1, "needs one primitive")
    primitive = gltf["meshes"][0]["primitives"][0]
    require(primitive.get("mode", 4) == 4, "must be made of triangles")
    attributes = primitive["attributes"]
    require(
        attributes.keys() == {"POSITION", "NORMAL", "TEXCOORD_0"},
        f"unexpected attributes {sorted(attributes)}",
    )

    data = (path.parent / gltf["buffers"][0]["uri"]).read_bytes()

    def read(index, component_type, code, width):
        accessor = gltf["accessors"][index]
        view = gltf["bufferViews"][accessor["bufferView"]]
        require(accessor["componentType"] == component_type, "wrong number type")
        require(accessor.get("byteOffset", 0) == 0, "accessor offsets are ignored")
        require("byteStride" not in view, "interleaved buffers aren't supported")
        flat = struct.unpack_from(
            f"<{accessor['count'] * width}{code}", data, view.get("byteOffset", 0)
        )
        return [flat[i : i + width] for i in range(0, len(flat), width)]

    positions = [Vector(p) for p in read(attributes["POSITION"], 5126, "f", 3)]
    normals = [Vector(n) for n in read(attributes["NORMAL"], 5126, "f", 3)]
    indices = [i for (i,) in read(primitive["indices"], 5123, "H", 1)]
    for i in range(0, len(indices), 3):
        a, b, c = indices[i : i + 3]
        face = (positions[b] - positions[a]).cross(positions[c] - positions[a])
        require(face.length > 1e-9, "has an empty triangle")
        require(
            face.dot(normals[a] + normals[b] + normals[c]) > 0,
            "has an inside-out triangle",
        )

    low = [round(min(p[i] for p in positions), 3) for i in range(3)]
    high = [round(max(p[i] for p in positions), 3) for i in range(3)]
    require(
        abs(low[1]) < 0.001
        or path.stem.endswith(("_glow", "_ball", "_drawing", "_idle"))
        or path.stem in BODY_PARTS
        or path.stem in CHALK_SIGNS
        or path.stem in PUZZLE_PARTS
        or path.stem in BUILDING_PARTS
        or path.stem in ("painting", "stained_glass")
        or path.stem in ("tram", "brno_dragon", "floating_candles", "broomstick", "sky_star"),
        f"doesn't rest on the ground: y starts at {low[1]}",
    )
    print(f"{path.stem}: {len(indices) // 3} triangles, from {low} to {high}")


# Objects can't be rotated, and the camera looks along +Z outdoors but along -Z in
# interiors. Props that would look wrong from behind repeat their front on both
# sides, turned by 180 degrees.
SIDES = (1, -1)


def bench(b):
    for z in (-0.095, 0.02, 0.135):
        b.box((0, 0.28, z), (0.8, 0.035, 0.1), "wood")
    for y, z in ((0.4, -0.163), (0.52, -0.182)):
        b.box((0, y, z), (0.8, 0.09, 0.03), "wood", tilt=-9)
    for x in (-0.28, 0.28):
        b.box((x, 0.247, 0.01), (0.05, 0.035, 0.34), "metal", bevel=0)  # Seat support
        b.box((x, 0.12, 0.13), (0.05, 0.24, 0.05), "metal", bevel=0)  # Front leg
        b.box((x, 0.12, -0.13), (0.05, 0.24, 0.05), "metal", bevel=0)  # Back leg
        b.box((x, 0.41, -0.19), (0.05, 0.34, 0.025), "metal", bevel=0, tilt=-9)
        b.box((x, 0.015, 0), (0.07, 0.03, 0.36), "metal_dark", bevel=0)  # Foot


def street_light(b):
    b.tube((0, 0, 0), (0, 0.06, 0), 0.11, "metal_dark")
    b.tube((0, 0.06, 0), (0, 0.2, 0), 0.085, "metal_dark", end_radius=0.05)
    b.tube((0, 0.2, 0), (0, 1.46, 0), 0.04, "metal", end_radius=0.028)
    b.tube((0, 1.46, 0), (0, 1.5, 0), 0.04, "metal_dark", end_radius=0.012)
    b.tube((0, 1.42, 0), (0.4, 1.42, 0), 0.02, "metal", sides=8)
    b.tube((0.02, 1.24, 0), (0.2, 1.41, 0), 0.014, "metal", sides=8)
    # The lamp hangs from the end of the arm.
    b.tube((0.4, 1.4, 0), (0.4, 1.46, 0), 0.035, "metal_dark")
    b.tube((0.4, 1.31, 0), (0.4, 1.4, 0), 0.12, "metal_dark", end_radius=0.045)


def street_light_glow(b):
    b.tube((0.4, 1.23, 0), (0.4, 1.31, 0), 0.075, "lamp", end_radius=0.085)


def trash_can(b):
    b.tube((0, 0, 0), (0, 0.44, 0), 0.15, "metal", end_radius=0.185)
    for y, radius in ((0.1, 0.168), (0.32, 0.186)):
        b.tube((0, y, 0), (0, y + 0.03, 0), radius, "metal_dark")
    b.tube((0, 0.44, 0), (0, 0.48, 0), 0.205, "metal_dark")
    b.tube((0, 0.48, 0), (0, 0.54, 0), 0.19, "metal_dark", end_radius=0.07)
    b.tube((0, 0.54, 0), (0, 0.57, 0), 0.03, "metal", sides=8)


def flower_pot(b):
    b.lathe(
        [(0, 0), (0.15, 0), (0.21, 0.3), (0.24, 0.3), (0.24, 0.38), (0.2, 0.38)]
        + [(0.2, 0.34), (0, 0.34)],
        "terracotta",
        sides=12,
    )
    b.tube((0, 0.33, 0), (0, 0.355, 0), 0.202, "soil")
    for x, y, z, size in (
        (0, 0.47, 0, 0.17),
        (0.1, 0.43, 0.06, 0.11),
        (-0.1, 0.43, -0.05, 0.11),
    ):
        b.ball((x, y, z), (size, size * 0.85, size), "leaf")
    for x, y, z in ((0, 0.8, 0.02), (0.14, 0.68, -0.07), (-0.14, 0.7, -0.04)):
        b.tube((x * 0.4, 0.45, z * 0.4), (x, y, z), 0.014, "leaf_light", sides=6)
        for i in range(5):
            angle = math.tau * i / 5
            offset = (0.055 * math.cos(angle), 0, 0.055 * math.sin(angle))
            b.ball(Vector((x, y, z)) + Vector(offset), (0.045, 0.025, 0.045), "petal")
        b.ball((x, y + 0.015, z), (0.032, 0.032, 0.032), "petal_center")


def fountain(b):
    b.lathe(
        [(0, 0), (0.8, 0), (0.8, 0.06), (0.75, 0.06), (0.75, 0.22), (0.8, 0.22)]
        + [(0.8, 0.28), (0.66, 0.28), (0.66, 0.1), (0, 0.1)],
        "stone",
    )
    b.tube((0, 0.1, 0), (0, 0.22, 0), 0.67, "water", sides=16)
    b.lathe(
        [(0, 0.1), (0.2, 0.1), (0.2, 0.28), (0.1, 0.36), (0.08, 0.66), (0.18, 0.72)]
        + [(0.36, 0.82), (0.36, 0.87), (0.31, 0.87), (0.27, 0.8), (0, 0.8)],
        "stone_light",
    )
    b.tube((0, 0.8, 0), (0, 0.845, 0), 0.3, "water", sides=16)
    b.tube((0, 0.84, 0), (0, 1.12, 0), 0.07, "water", end_radius=0.03, sides=8)
    b.ball((0, 1.13, 0), (0.08, 0.07, 0.08), "water")


def bookshelf(b):
    # Has books on both sides, see SIDES.
    b.box((0, 0.65, 0), (0.86, 1.26, 0.03), "wood_dark", bevel=0)
    for x in (-0.43, 0.43):
        b.box((x, 0.65, 0), (0.05, 1.3, 0.3), "wood")
    for y in (0.06, 0.36, 0.66, 0.96):
        b.box((0, y, 0), (0.82, 0.035, 0.27), "wood", bevel=0)
    b.box((0, 1.29, 0), (0.94, 0.04, 0.33), "wood")

    colors = ("book_red", "book_blue", "book_green", "book_yellow")
    for shelf, y in enumerate((0.0775, 0.3775, 0.6775, 0.9775)):
        x = -0.39
        for i in range(8):
            pick = shelf * 5 + i * 3
            width = 0.06 + 0.015 * (pick % 4)
            height = 0.18 + 0.02 * (pick % 3)
            if i != 4 + shelf % 3:  # Leave a gap on each shelf.
                for side in SIDES:
                    b.box(
                        ((x + width / 2) * side, y + height / 2, -0.07 * side),
                        (width - 0.006, height, 0.1),
                        colors[(shelf + i + i // 4) % 4],
                        bevel=0,
                    )
            x += width


def lantern(b):
    b.tube((0, 0, 0), (0, 0.05, 0), 0.13, "metal_dark", sides=8)
    b.tube((0, 0.05, 0), (0, 0.6, 0), 0.035, "metal", sides=8)
    b.box((0, 0.615, 0), (0.22, 0.03, 0.22), "metal_dark", bevel=0)
    for x in (-0.085, 0.085):
        for z in (-0.085, 0.085):
            b.box((x, 0.73, z), (0.025, 0.2, 0.025), "metal_dark", bevel=0)
    b.box((0, 0.845, 0), (0.24, 0.03, 0.24), "metal_dark", bevel=0)
    b.tube((0, 0.86, 0), (0, 0.95, 0), 0.13, "metal_dark", end_radius=0.03, sides=8)
    b.ball((0, 0.965, 0), (0.03, 0.03, 0.03), "metal_dark")


def lantern_glow(b):
    b.box((0, 0.73, 0), (0.15, 0.2, 0.15), "lamp", bevel=0)


def desk(b):
    b.box((0, 0.5, 0), (0.9, 0.04, 0.5), "wood")
    b.box((0, 0.4, 0.02), (0.74, 0.02, 0.36), "metal", bevel=0)  # Shelf
    for x in (-0.38, 0.38):
        b.box((x, 0.4, 0), (0.03, 0.16, 0.42), "metal", bevel=0)
        for z in (-0.19, 0.19):
            b.box((x, 0.17, z), (0.04, 0.34, 0.04), "metal", bevel=0)
            b.box((x, 0.01, z), (0.055, 0.02, 0.055), "metal_dark", bevel=0)
    # An open notebook, a pencil and a closed book
    b.box((-0.12, 0.5235, -0.05), (0.3, 0.007, 0.21), "book_blue", bevel=0)
    for x in (-0.19, -0.05):
        b.box((x, 0.531, -0.05), (0.132, 0.01, 0.19), "white", bevel=0)
    b.tube((0.08, 0.53, -0.14), (0.13, 0.53, 0.04), 0.009, "book_yellow", sides=6)
    b.box((0.29, 0.54, 0.05), (0.17, 0.04, 0.23), "book_red", bevel=0)


def blackboard(b):
    # Has a tray on both sides, see SIDES.
    b.box((0, 0.86, 0), (0.88, 0.66, 0.03), "board", bevel=0)
    for y in (0.51, 1.21):
        b.box((0, y, 0), (0.96, 0.05, 0.05), "wood")
    for x in (-0.455, 0.455):
        b.box((x, 0.67, 0), (0.05, 1.34, 0.05), "wood")
        b.box((x, 0.025, 0), (0.06, 0.05, 0.42), "wood_dark")
    b.box((0, 0.24, 0), (0.86, 0.04, 0.03), "wood", bevel=0)
    for side in SIDES:
        z = -0.05 * side
        b.box((0, 0.535, z), (0.8, 0.02, 0.06), "wood_dark", bevel=0)  # Tray
        b.box((-0.2 * side, 0.552, z), (0.07, 0.015, 0.015), "white", bevel=0)
        b.box((0.2 * side, 0.56, z), (0.1, 0.03, 0.04), "book_blue", bevel=0)


def blackboard_drawing(b):
    # What's on the board while nobody uses it, on both sides
    def chalk(*points):
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            for side in SIDES:
                start, end = (x0 * side, y0, -0.016 * side), (x1 * side, y1, -0.016 * side)
                b.tube(start, end, 0.006, "white", sides=4)

    # "1 + 2 = 3" above a right triangle and a rising graph
    chalk((-0.35, 1.07), (-0.32, 1.1), (-0.32, 0.98))
    chalk((-0.23, 1.04), (-0.15, 1.04))
    chalk((-0.19, 1.08), (-0.19, 1.0))
    chalk((-0.07, 1.1), (0, 1.1), (0, 1.04), (-0.07, 0.98), (0.01, 0.98))
    chalk((0.09, 1.06), (0.17, 1.06))
    chalk((0.09, 1.02), (0.17, 1.02))
    chalk((0.25, 1.1), (0.33, 1.1), (0.33, 0.98), (0.25, 0.98))
    chalk((0.27, 1.04), (0.33, 1.04))
    chalk((-0.32, 0.64), (-0.08, 0.64), (-0.32, 0.88), (-0.32, 0.64))
    chalk((0.06, 0.88), (0.06, 0.64), (0.34, 0.64))
    chalk((0.06, 0.66), (0.15, 0.7), (0.22, 0.74), (0.3, 0.86))


# The colors that Montessori classrooms use for the continents.
CONTINENT_COLORS = {
    "Africa": 0x4CA64CFF,
    "Antarctica": 0xF2F5F7FF,
    "Asia": 0xF2C53DFF,
    "Australia": 0x9C6237FF,
    "Europe": 0xD8453EFF,
    "North America": 0xF08A2CFF,
    "South America": 0xE977A8FF,
}
URALS = 60  # The longitude where Russia goes from Europe to Asia


def write_world_map(path, width=1024, height=512, detail=3):
    """Draws the continents as a map with longitude across and latitude down.

    continents.json has the outlines of countries from Natural Earth's 1:110m
    map, which is in the public domain, grouped by continent. Each pixel is the
    average of `detail` x `detail` points, for smooth coasts.
    """
    outlines = json.loads((Path(__file__).parent / "continents.json").read_text())
    columns, rows = width * detail, height * detail
    ocean = PALETTE["ocean"].to_bytes(4, "big")
    points = [[ocean] * columns for _ in range(rows)]

    for name, rings in outlines.items():
        colors = [
            CONTINENT_COLORS[
                ("Europe" if x / columns * 360 - 180 < URALS else "Asia")
                if name == "Russia"
                else name
            ].to_bytes(4, "big")
            for x in range(columns)
        ]
        for ring in rings:
            crossings = {}
            for (x0, y0), (x1, y1) in zip(ring, ring[1:] + ring[:1]):
                (x0, x1) = ((x + 180) / 360 * columns for x in (x0, x1))
                (y0, y1) = ((90 - y) / 180 * rows for y in (y0, y1))
                if y0 > y1:
                    x0, y0, x1, y1 = x1, y1, x0, y0
                for row in range(math.ceil(y0 - 0.5), math.ceil(y1 - 0.5)):
                    x = x0 + (x1 - x0) * (row + 0.5 - y0) / (y1 - y0)
                    crossings.setdefault(row, []).append(math.ceil(x - 0.5))
            for row, ends in crossings.items():
                ends.sort()
                for start, end in zip(ends[::2], ends[1::2]):
                    if 0 <= row < rows:
                        points[row][start:end] = colors[start:end]

    pixels = bytearray()
    for y in range(0, rows, detail):
        for x in range(0, columns, detail):
            group = [c for row in points[y : y + detail] for c in row[x : x + detail]]
            if group.count(group[0]) == len(group):
                pixels += group[0]
            else:
                pixels += bytes(sum(channel) // len(group) for channel in zip(*group))
    save_png(path, width, height, bytes(pixels))


def globe_direction(longitude, latitude):
    """Where a place is on the globe, with its axis pointing up.

    Until the globe is turned, interiors show Africa, Europe and Asia, and
    outdoors shows the Americas. catedu/genobj/globe.cpp has the same angle.

    The engine is left-handed: east is towards +X when looking along +Z.
    """
    angle, height = math.radians(longitude + 140), math.radians(latitude)
    return Vector(
        (
            math.sin(angle) * math.cos(height),
            math.sin(height),
            -math.cos(angle) * math.cos(height),
        )
    )


def globe(b):
    # The stand. The ball is a model of its own, so that it can turn. The engine
    # puts it at the same center and tilt, see catedu/genobj/globe.cpp.
    center = Vector((0, 0.72, 0))
    tilt = Matrix.Rotation(math.radians(-23.4), 3, "Z")  # Like the Earth's axis

    def arc(degrees):
        angle = math.radians(degrees)
        return center + tilt @ Vector((math.sin(angle), math.cos(angle), 0)) * 0.31

    # Goes around the side that passes over the top of the stand.
    for degrees in range(0, 180, 5):
        b.tube(arc(degrees), arc(degrees + 5), 0.013, "book_yellow", sides=6)
    for degrees in (0, 180):  # The pins at the poles
        inner = center + (arc(degrees) - center) * 0.8
        b.tube(inner, arc(degrees), 0.012, "book_yellow", sides=6)
    b.lathe(
        [(0, 0), (0.2, 0), (0.2, 0.04), (0.06, 0.08), (0.035, 0.2), (0.05, 0.28)]
        + [(0.03, 0.34), (0.03, 0.42), (0, 0.42)],
        "wood",
        sides=12,
    )


def globe_ball(b):
    write_world_map(OUT / "globe_ball.png")
    b.map_ball(0.27, "globe_ball.png")


def microscope(b):
    # A small lab table
    b.box((0, 0.48, 0), (0.7, 0.04, 0.46), "white")
    for x in (-0.31, 0.31):
        for z in (-0.19, 0.19):
            b.box((x, 0.23, z), (0.04, 0.46, 0.04), "metal", bevel=0)
    b.box((0, 0.16, 0), (0.6, 0.025, 0.36), "metal", bevel=0)

    # The microscope, seen from the side
    b.box((0.02, 0.52, 0), (0.28, 0.04, 0.2), "metal_dark")
    b.box((0.12, 0.67, 0), (0.05, 0.28, 0.07), "white")
    b.box((0.06, 0.825, 0), (0.17, 0.05, 0.07), "white")
    b.box((0, 0.645, 0), (0.2, 0.02, 0.16), "metal_dark", bevel=0)  # Stage
    b.box((-0.01, 0.658, 0), (0.05, 0.006, 0.13), "water", bevel=0)  # Slide
    b.tube((-0.01, 0.54, 0), (-0.01, 0.6, 0), 0.035, "lamp", end_radius=0.025)
    b.tube((-0.01, 0.68, 0), (-0.01, 0.76, 0), 0.016, "metal", end_radius=0.028)
    b.tube((-0.01, 0.76, 0), (-0.01, 0.86, 0), 0.045, "metal_dark")
    b.tube((-0.01, 0.85, 0), (-0.09, 0.98, 0), 0.034, "white")
    b.tube((-0.085, 0.97, 0), (-0.115, 1.02, 0), 0.042, "metal_dark")
    for z in (-0.05, 0.05):  # Focus knobs
        b.tube((0.12, 0.6, z * 0.6), (0.12, 0.6, z * 1.4), 0.032, "metal")


# The balance's beam, relative to where it turns. There's a hook at each step
# from the middle. Has to match catedu/genobj/balance.cpp.
BEAM_Y = 1.05
BEAM_STEP = 0.088


def balance(b):
    b.box((0, 0.03, 0), (0.7, 0.06, 0.36), "wood_dark")
    b.box((0, 0.54, 0.0), (0.05, 1.02, 0.05), "wood")
    # A shelf for the weight that isn't hanging yet
    b.box((0, 0.55, 0), (0.7, 0.03, 0.2), "wood")
    for side in SIDES:
        b.tube((0, BEAM_Y, 0.02 * side), (0, BEAM_Y, 0.05 * side), 0.028, "metal")


def balance_beam(b, y=0):
    b.box((0, y, 0), (0.98, 0.07, 0.03), "book_yellow", bevel=0.006)
    for step in range(-5, 6):
        if step:
            x = step * BEAM_STEP
            b.tube((x, y - 0.03, 0), (x, y - 0.05, 0), 0.007, "metal", sides=6)


def balance_weight(b, x=0, y=0, color="tint"):
    # Hangs from the origin
    b.tube((x, y, 0), (x, y - 0.05, 0), 0.005, "metal", sides=6)
    b.tube((x, y - 0.045, 0), (x, y - 0.065, 0), 0.018, "metal", sides=10)
    b.tube((x, y - 0.065, 0), (x, y - 0.155, 0), 0.036, color, end_radius=0.045, sides=16)


def balance_idle(b):
    # What puzzles replace: a level beam with a weight on each side
    balance_beam(b, BEAM_Y)
    for side in SIDES:
        balance_weight(b, 3 * BEAM_STEP * side, BEAM_Y - 0.05, "book_red")


def molecules(b):
    # A board to put atoms on, with the same size as the blackboard
    b.box((0, 0.86, 0), (0.88, 0.66, 0.03), "metal_dark", bevel=0)
    for y in (0.51, 1.21):
        b.box((0, y, 0), (0.96, 0.05, 0.05), "white")
    for x in (-0.455, 0.455):
        b.box((x, 0.67, 0), (0.05, 1.34, 0.05), "white")
        b.box((x, 0.025, 0), (0.06, 0.05, 0.42), "metal")
    b.box((0, 0.24, 0), (0.86, 0.04, 0.03), "white", bevel=0)


def molecules_idle(b):
    # What puzzles replace: a big water molecule on both sides
    for side in SIDES:
        z = -0.03 * side
        for x in (-0.22, 0.22):
            b.tube((0, 0.93, z), (x, 0.76, z), 0.02, "stone_light", sides=8)
            b.ball((x, 0.76, z), (0.08, 0.08, 0.08), "white", detail=3)
        b.ball((0, 0.93, z), (0.12, 0.12, 0.12), "book_red", detail=3)


def atom(b):
    b.ball((0, 0, 0), (1, 1, 1), "tint", detail=3)


def bond(b):
    b.tube((-0.5, 0, 0), (0.5, 0, 0), 0.07, "tint", sides=8)


def pea_board_empty(b):
    # A slate that stands in the soil of the pea plants
    b.box((0, 0.885, 0), (0.88, 0.69, 0.03), "metal_dark", bevel=0)
    for y in (0.53, 1.24):
        b.box((0, y, 0), (0.96, 0.04, 0.05), "wood")
    for x in (-0.455, 0.455):
        b.box((x, 0.76, 0), (0.05, 1.0, 0.05), "wood")


def pea_board(b):
    # With a square for the children of two plants, see peas.cpp
    pea_board_empty(b)
    for y, color in ((0.95, "white"), (0.75, "metal")):
        b.box((0.11, y, -0.016), (0.54, 0.008, 0.006), color, bevel=0)
    for x, color in ((-0.165, "white"), (0.1, "metal")):
        b.box((x, 0.75, -0.016), (0.008, 0.4, 0.006), color, bevel=0)


def pea_flower(b):
    # Faces -Z, and is about 1 in radius
    for side in SIDES:
        b.ball((side * 0.42, 0.25, 0), (0.62, 0.66, 0.2), "tint", detail=3)
    # A bit darker than the petals behind it
    b.ball((0, -0.25, -0.2), (0.38, 0.5, 0.3), "stone_light", detail=3)


def pea_flower_leaf(b):
    # Apart from the flower, whose color would change it too
    for side in SIDES:
        b.ball((side * 0.22, -0.72, 0), (0.32, 0.2, 0.2), "leaf_light", detail=2)
    b.tube((0, -0.7, 0), (0, -1.05, 0), 0.08, "leaf_light", sides=6)


# The plants that grow in a seed_bed. They stand on its soil, and get their size from
# the engine.
def seed_mound(b):
    b.ball((0, 0.005, 0), (0.07, 0.03, 0.07), "soil", detail=2)


def seedling(b):
    b.tube((0, 0, 0), (0, 0.1, 0), 0.009, "leaf_light", sides=6)
    for side in SIDES:
        b.ball((side * 0.045, 0.11, 0), (0.05, 0.014, 0.03), "leaf_light", detail=2)


def carrot_plant(b):
    b.tube((0, 0, 0), (0, 0.06, 0), 0.055, "carrot", end_radius=0.04, sides=8)
    for k in range(5):
        turn = math.tau * k / 5
        b.tube(
            (0, 0.05, 0), (0.1 * math.cos(turn), 0.28, 0.1 * math.sin(turn)),
            0.012, "leaf_light" if k % 2 else "leaf", end_radius=0.03, sides=5,
        )  # fmt: skip


def tomato_spots():
    for k in range(5):
        turn = k * 2.4
        yield -math.cos(turn) * 0.12, 0.17 + k * 0.13, -math.sin(turn) * 0.17


def tomato_plant(b):
    b.tube((0, 0, 0), (0, 0.95, 0), 0.018, "wood_dark", sides=6)
    for k in range(6):
        turn = k * 2.4
        b.ball(
            (math.cos(turn) * 0.08, 0.17 + k * 0.13, math.sin(turn) * 0.1),
            (0.13, 0.08, 0.13), "leaf" if k % 2 else "leaf_light",
        )  # fmt: skip


def tomato_flowers(b):
    for x, y, z in tomato_spots():
        for k in range(5):
            turn = math.tau * k / 5
            b.ball((x + 0.03 * math.cos(turn), y + 0.03 * math.sin(turn), z), (0.024, 0.024, 0.014), "petal_center")


def tomato_fruits(b):
    for x, y, z in tomato_spots():
        b.ball((x, y, z), (0.06, 0.055, 0.06), "tint", detail=2)


def sunflower_stem(b):
    b.tube((0, 0, 0), (0, 1.1, 0), 0.025, "leaf", sides=6)
    for k, y in enumerate((0.25, 0.5, 0.75)):
        b.ball((0.1 if k % 2 else -0.1, y, 0), (0.12, 0.03, 0.08), "leaf_light")


def sunflower_head(b):
    for side in SIDES:
        for k in range(12):
            turn = math.tau * k / 12
            b.ball(
                (0.14 * math.cos(turn), 0.14 * math.sin(turn), side * 0.04),
                (0.05, 0.05, 0.02), "petal_center",
            )  # fmt: skip
        b.tube((0, 0, 0), (0, 0, side * 0.075), 0.11, "wood_dark", sides=14)


# What the engine builds puzzles from, see balance.cpp, molecules.cpp and peas.cpp
# in catedu/genobj.
def potion_juice(b):
    b.tube((0, -0.06, 0), (0, 0.008, 0), 0.385, "tint", sides=24)


def potion_glass(b):
    # A test tube with a cork. It's open in the middle, where the juice shows.
    b.tube((0, 0.27, 0), (0, 0.29, 0), 0.066, "white", sides=16)
    b.tube((0, 0.27, 0), (0, 0.35, 0), 0.045, "wood", end_radius=0.054, sides=14)
    b.tube((0, -0.025, 0), (0, 0, 0), 0.04, "brass", end_radius=0.066, sides=16)


def potion_glass_juice(b):
    b.tube((0, 0, 0), (0, 0.27, 0), 0.056, "tint", sides=16)


def potion_star(b):
    # Points down at the glass under it
    points = [(math.sin(math.tau * i / 10) * r, 0.1 + math.cos(math.tau * i / 10) * r)
              for i in range(10) for r in [0.1 if i % 2 == 0 else 0.045]]  # fmt: skip
    for i in range(0, 10, 2):
        b.prism_front([(0, 0.1), points[i - 1], points[i], points[i + 1]], (-0.02, 0.02), "petal_center")


PUZZLE_PARTS = {
    "potion_juice": potion_juice,
    "potion_glass": potion_glass,
    "potion_glass_juice": potion_glass_juice,
    "potion_star": potion_star,
    "balance_beam": balance_beam,
    "balance_weight": balance_weight,
    "atom": atom,
    "bond": bond,
    "pea_board": pea_board,
    "pea_board_empty": pea_board_empty,
    "pea_flower": pea_flower,
    "pea_flower_leaf": pea_flower_leaf,
    "seed_mound": seed_mound,
    "seedling": seedling,
    "carrot_plant": carrot_plant,
    "tomato_plant": tomato_plant,
    "tomato_flowers": tomato_flowers,
    "tomato_fruits": tomato_fruits,
    "sunflower_stem": sunflower_stem,
    "sunflower_head": sunflower_head,
}


# The parts of characters, see catedu/genobj/character.cpp. They face +Z, and
# the origin is the joint they swing around: the hip or the shoulder. For the
# head and what's on it, it's the bottom of the head. What's on the torso has
# its origin on the ground, like the torso.


def person_head(b):
    b.tube((0, -0.1, 0), (0, 0.08, 0), 0.12, "tint")
    b.soft_box((0, 0.29, 0), (0.58, 0.56, 0.54), "tint", 0.15, top=(1.04, 1.02))
    for x in (-0.3, 0.3):
        b.ball((x, 0.27, 0), (0.045, 0.08, 0.06), "tint", detail=2)
    b.ball((0, 0.24, 0.275), (0.045, 0.04, 0.05), "tint", detail=2)


def person_face(b):
    for x in (-0.13, 0.13):
        b.ball((x, 0.32, 0.262), (0.042, 0.062, 0.025), "ink", detail=2)
        b.ball((x + 0.012, 0.342, 0.284), (0.013, 0.016, 0.008), "white")
    smile = [(-0.07, 0.15), (-0.035, 0.132), (0, 0.127), (0.035, 0.132), (0.07, 0.15)]
    for (x0, y0), (x1, y1) in zip(smile, smile[1:]):
        b.tube((x0, y0, 0.268), (x1, y1, 0.268), 0.011, "lips", sides=6)


def person_torso(b):
    b.soft_box((0, 0.97, 0), (0.6, 0.84, 0.36), "tint", 0.1, top=(1.12, 1.0))


def person_sleeve(b):
    b.soft_box((0, -0.13, 0), (0.23, 0.38, 0.26), "tint", 0.08, top=(0.95, 0.95))


def person_hand(b):
    b.soft_box((0, -0.41, 0), (0.16, 0.3, 0.17), "tint", 0.05)
    b.ball((0, -0.58, 0), (0.1, 0.11, 0.11), "tint", detail=2)


def person_leg(b):
    b.soft_box((0, -0.25, 0), (0.27, 0.6, 0.29), "tint", 0.06)


def person_shoe(b):
    b.soft_box((0, -0.525, 0.04), (0.29, 0.15, 0.42), "tint", 0.05)


def person_tie(b):
    b.box((0, 1.33, 0.185), (0.09, 0.07, 0.03), "book_red", bevel=0.01)
    b.box((0, 1.12, 0.185), (0.1, 0.34, 0.02), "book_red", bevel=0.008)


def person_apron(b):
    b.soft_box((0, 0.8, 0.165), (0.5, 0.6, 0.06), "tint", 0.02)
    b.soft_box((0, 1.17, 0.17), (0.34, 0.2, 0.05), "tint", 0.02)
    b.box((0, 0.72, 0.2), (0.26, 0.14, 0.02), "tint", bevel=0.005)  # Pocket
    for x in (-0.14, 0.14):
        b.box((x, 1.31, 0.165), (0.04, 0.14, 0.05), "tint", bevel=0)


def person_backpack(b):
    b.soft_box((0, 1.03, -0.28), (0.46, 0.56, 0.22), "tint", 0.07)
    b.soft_box((0, 0.93, -0.4), (0.32, 0.26, 0.08), "tint", 0.03)
    b.box((0, 1.33, -0.25), (0.12, 0.05, 0.04), "metal_dark", bevel=0.01)
    for x in (-0.2, 0.2):
        b.box((x, 1.12, 0.18), (0.07, 0.46, 0.025), "tint", bevel=0.008)
        b.box((x, 1.375, 0), (0.07, 0.03, 0.36), "tint", bevel=0.008)


def person_robe(b):
    # Covers the legs, and is wide enough for them to walk
    b.soft_box((0, 0.42, 0), (0.78, 0.68, 0.62), "tint", 0.06, top=(0.82, 0.68))
    b.soft_box((0, 1.3, 0), (0.7, 0.16, 0.46), "tint", 0.06)  # Hood on the shoulders


def person_broom(b):
    # Goes under the person who rides it. The origin is between the hips.
    b.tube((0, -0.04, -0.55), (0, 0.13, 1.05), 0.032, "wood", sides=8)
    b.tube((0, -0.04, -0.5), (0, -0.055, -0.66), 0.058, "fabric_red", sides=10)
    b.tube((0, -0.05, -0.62), (0, -0.08, -0.9), 0.065, "straw", end_radius=0.18, sides=10)
    b.tube((0, -0.08, -0.9), (0, -0.11, -1.25), 0.18, "straw", end_radius=0.05, sides=10)


def flight_shadow(b):
    b.tube((0, 0, 0), (0, 0.02, 0), 0.42, "tint", sides=20)


def glasses(b):
    for x in (-0.13, 0.13):
        for i in range(10):
            ends = [
                (x + 0.095 * math.cos(a), 0.32 + 0.095 * math.sin(a), 0.305)
                for a in (math.tau * i / 10, math.tau * (i + 1) / 10)
            ]
            b.tube(*ends, 0.012, "metal_dark", sides=6)
        side = math.copysign(1, x)
        b.tube((0.225 * side, 0.33, 0.3), (0.31 * side, 0.33, 0), 0.011, "metal_dark", sides=6)
    b.tube((-0.04, 0.33, 0.305), (0.04, 0.33, 0.305), 0.011, "metal_dark", sides=6)


def hair_short(b):
    b.soft_box((0, 0.51, -0.025), (0.66, 0.22, 0.6), "tint", 0.1, top=(0.94, 0.94))
    b.soft_box((0, 0.36, -0.2), (0.64, 0.4, 0.22), "tint", 0.09)
    for x in (-0.16, 0.02, 0.18):  # Fringe
        b.soft_box((x, 0.48, 0.25), (0.2, 0.13, 0.1), "tint", 0.045)


def hair_long(b):
    hair_short(b)
    b.soft_box((0, 0.17, -0.24), (0.64, 0.64, 0.18), "tint", 0.08)
    for x in (-0.3, 0.3):
        b.soft_box((x, 0.24, -0.08), (0.12, 0.54, 0.3), "tint", 0.05)


def hair_bun(b):
    hair_short(b)
    b.ball((0, 0.62, -0.26), (0.16, 0.15, 0.16), "tint", detail=2)


def hair_curly(b):
    for x, y, z, size in (
        (0, 0.58, 0, 0.22), (-0.2, 0.54, 0.08, 0.17), (0.2, 0.54, 0.08, 0.17),
        (-0.24, 0.48, -0.12, 0.18), (0.24, 0.48, -0.12, 0.18), (0, 0.52, 0.18, 0.15),
        (0, 0.5, -0.22, 0.2), (-0.2, 0.3, -0.22, 0.17), (0.2, 0.3, -0.22, 0.17),
        (0, 0.28, -0.25, 0.17),
    ):  # fmt: skip
        b.ball((x, y, z), (size,) * 3, "tint", detail=2)


def hat_hard(b):
    b.lathe(
        [(0, 0.46), (0.42, 0.46), (0.42, 0.49), (0.39, 0.5), (0.38, 0.62)]
        + [(0.31, 0.75), (0.17, 0.82), (0, 0.84)],
        "book_yellow",
    )
    b.soft_box((0, 0.475, 0.36), (0.42, 0.035, 0.26), "book_yellow", 0.015)
    b.soft_box((0, 0.7, 0), (0.09, 0.3, 0.6), "book_yellow", 0.04, top=(1, 0.5))


def hat_straw(b):
    b.lathe(
        [(0, 0.51), (0.5, 0.52), (0.51, 0.55), (0.39, 0.56), (0.36, 0.74)]
        + [(0.28, 0.79), (0, 0.8)],
        "petal_center",
        sides=20,
    )
    b.tube((0, 0.55, 0), (0, 0.62, 0), 0.395, "book_green", end_radius=0.385, sides=20)


def hat_top(b):
    b.lathe(
        [(0, 0.5), (0.52, 0.5), (0.52, 0.54), (0.38, 0.54), (0.36, 0.98)]
        + [(0.38, 1.0), (0, 1.0)],
        "ink",
        sides=20,
    )
    b.tube((0, 0.55, 0), (0, 0.65, 0), 0.386, "book_red", end_radius=0.382, sides=20)


def hat_wizard(b):
    b.lathe([(0, 0.5), (0.56, 0.48), (0.57, 0.52), (0.37, 0.56), (0, 0.57)], "magic", sides=20)
    # The tip is bent to the back.
    points = [(0.56, 0, 0.37), (0.86, 0, 0.25), (1.12, -0.05, 0.14), (1.3, -0.17, 0.03)]
    for (y0, z0, r0), (y1, z1, r1) in zip(points, points[1:]):
        b.tube((0, y0, z0), (0, y1, z1), r0, "magic", end_radius=r1, sides=16)
    b.tube((0, 0.55, 0), (0, 0.65, 0), 0.385, "brass", end_radius=0.35, sides=20)
    for x, y, z in ((0, 0.82, 0.27), (-0.2, 0.74, 0.23), (0.17, 0.93, 0.17)):
        b.ball((x, y, z), (0.045, 0.045, 0.03), "petal_center")


def hat_chef(b):
    b.tube((0, 0.48, 0), (0, 0.68, 0), 0.38, "white", sides=20)
    for i in range(6):
        angle = math.tau * i / 6
        at = (0.22 * math.cos(angle), 0.76, 0.22 * math.sin(angle))
        b.ball(at, (0.2, 0.16, 0.2), "white", detail=2)
    b.ball((0, 0.84, 0), (0.24, 0.14, 0.24), "white", detail=2)


def sheep_body(b):
    # Bumps of wool, spread evenly over the body
    b.ball((0, 0.68, 0), (0.33, 0.29, 0.47), "wool", detail=2)
    count = 34
    for i in range(count):
        y = 1 - 2 * (i + 0.5) / count
        around = math.sqrt(1 - y * y)
        angle = i * math.pi * (3 - math.sqrt(5))
        at = Vector((around * math.cos(angle), y, around * math.sin(angle)))
        center = (0.3 * at.x, 0.68 + 0.25 * at.y, 0.44 * at.z)
        b.ball(center, (0.125, 0.115, 0.125), "wool", detail=2)
    b.ball((0, 0.76, -0.55), (0.08, 0.08, 0.08), "wool", detail=2)  # Tail


def sheep_head(b):
    b.soft_box((0, 0.88, 0.62), (0.26, 0.3, 0.32), "fleece_skin", 0.09, top=(1.1, 0.9))
    for x in (-0.21, 0.21):
        b.ball((x, 0.93, 0.57), (0.1, 0.04, 0.055), "fleece_skin", detail=2)
    for x in (-0.09, 0.09):
        b.ball((x, 0.93, 0.76), (0.04, 0.045, 0.025), "white", detail=2)
        b.ball((x, 0.93, 0.782), (0.02, 0.025, 0.012), "ink", detail=2)
    for x, y, z in ((0, 1.05, 0.58), (-0.09, 1.02, 0.52), (0.09, 1.02, 0.52)):
        b.ball((x, y, z), (0.11, 0.09, 0.11), "wool", detail=2)


def sheep_leg(b):
    b.soft_box((0, -0.15, 0), (0.13, 0.42, 0.13), "fleece_skin", 0.03)
    b.soft_box((0, -0.36, 0.01), (0.15, 0.08, 0.16), "ink", 0.02)


# Chalk signs that the engine writes sums with, see catedu/genobj/chalk.cpp. Each
# is centered on the origin, 0.16 tall, and looks right when seen from -Z.


def chalk_arc(center, radius, start, end, steps=10):
    """Points around a center, by angles that go counterclockwise from +X."""
    points = []
    for i in range(steps + 1):
        angle = math.radians(start + (end - start) * i / steps)
        points.append(
            (center[0] + radius[0] * math.cos(angle),
             center[1] + radius[1] * math.sin(angle))
        )  # fmt: skip
    return points


CHALK_STROKES = {
    "0": [chalk_arc((0, 0), (0.042, 0.08), 0, 360, 16)],
    "1": [[(-0.03, 0.045), (0.005, 0.08), (0.005, -0.08)]],
    "2": [chalk_arc((0, 0.038), (0.042, 0.042), 165, -35) + [(-0.045, -0.08), (0.045, -0.08)]],
    "3": [chalk_arc((-0.002, 0.04), (0.04, 0.04), 150, -90)
          + chalk_arc((-0.002, -0.04), (0.045, 0.04), 90, -150)],
    "4": [[(0.022, -0.08), (0.022, 0.08), (-0.048, -0.03), (0.048, -0.03)]],
    "5": [[(0.04, 0.08), (-0.032, 0.08), (-0.036, 0.01)]
          + chalk_arc((-0.002, -0.03), (0.045, 0.05), 125, -145)],
    "6": [[(0.028, 0.08), (-0.012, 0.045), (-0.038, 0)]
          + chalk_arc((0, -0.034), (0.042, 0.046), 150, 510, 14)],
    "7": [[(-0.044, 0.08), (0.044, 0.08), (-0.012, -0.08)]],
    "8": [chalk_arc((0, 0.041), (0.035, 0.039), 0, 360, 14),
          chalk_arc((0, -0.039), (0.043, 0.041), 0, 360, 14)],
    "9": [chalk_arc((0, 0.034), (0.042, 0.046), 0, 360, 14),
          [(0.042, 0.034), (0.034, -0.025), (0.01, -0.08)]],
    "plus": [[(-0.04, 0), (0.04, 0)], [(0, 0.04), (0, -0.04)]],
    "minus": [[(-0.04, 0), (0.04, 0)]],
    "times": [[(-0.032, 0.032), (0.032, -0.032)], [(-0.032, -0.032), (0.032, 0.032)]],
    "equals": [[(-0.04, 0.02), (0.04, 0.02)], [(-0.04, -0.02), (0.04, -0.02)]],
    "h": [[(-0.04, 0.08), (-0.04, -0.08)], [(0.04, 0.08), (0.04, -0.08)], [(-0.04, 0), (0.04, 0)]],
    "c": [chalk_arc((0.008, 0), (0.05, 0.08), 45, 315, 14)],
    "n": [[(-0.04, -0.08), (-0.04, 0.08), (0.04, -0.08), (0.04, 0.08)]],
    "o": [chalk_arc((0, 0), (0.055, 0.08), 0, 360, 16)],
    "question": [chalk_arc((0, 0.042), (0.036, 0.038), 170, -60) + [(0, -0.01), (0, -0.035)],
                 [(0, -0.066), (0, -0.08)]],
}  # fmt: skip


def chalk_sign(strokes):
    def build(b):
        for stroke in strokes:
            for start, end in zip(stroke, stroke[1:]):
                # Arcs that continue each other share a point.
                if math.dist(start, end) > 1e-6:
                    b.tube((*start, 0), (*end, 0), 0.0075, "tint", sides=6)

    return build


def chalk_dot(b):
    b.ball((0, 0, 0), (1, 1, 0.3), "tint", detail=3)


CHALK_SIGNS = {
    **{f"chalk_{name}": chalk_sign(strokes) for name, strokes in CHALK_STROKES.items()},
    "chalk_dot": chalk_dot,
}

BODY_PARTS = {
    part.__name__: part
    for part in (
        person_head, person_face, person_torso, person_sleeve, person_hand,
        person_leg, person_shoe, person_tie, person_apron, person_backpack,
        person_robe, person_broom, flight_shadow,
        glasses, hair_short, hair_long, hair_bun, hair_curly, hat_hard,
        hat_straw, hat_top, hat_wizard, hat_chef, sheep_body, sheep_head, sheep_leg,
    )
}  # fmt: skip


# Parts of buildings. The engine stacks them on a building that's 8 wide, with
# its front at z = -4 and floors that are 2 high. Those that are "tint" get
# their color from the engine, and have to be models of their own for that.
def on_each_side(b, side, x, y, z, size, color):
    """A box on a side of a building, `z` out from its wall."""
    width, height, depth = size
    if side in ("front", "back"):
        sign = -1 if side == "front" else 1
        b.box((x, y, sign * (4 + z)), (width, height, depth), color, bevel=0)
    else:
        sign = -1 if side == "left" else 1
        b.box((sign * (4 + z), y, x), (depth, height, width), color, bevel=0)


def windows_of(ground):
    """The side, middle, width and number of panes of each window on a floor."""
    for side in ("front", "back", "left", "right"):
        if ground and side == "front":
            # Leaves room for the door.
            yield from ((side, x, 1.7, 3) for x in (-2.45, 2.45))
        else:
            yield from ((side, x, 0.9, 2) for x in (-3, -1.15, 1.15, 3))


def window_frames(ground):
    def build(b):
        for side, x, width, panes in windows_of(ground):
            for offset in (-width / 2, width / 2):
                on_each_side(b, side, x + offset, 1.1, 0.03, (0.09, 1.19, 0.1), "white")
            on_each_side(b, side, x, 1.65, 0.04, (width + 0.18, 0.1, 0.14), "white")
            on_each_side(b, side, x, 0.53, 0.08, (width + 0.24, 0.08, 0.24), "stone_light")
            on_each_side(b, side, x, 1.22, 0.02, (width, 0.05, 0.07), "white")
            for i in range(1, panes):
                offset = width * (i / panes - 0.5)
                on_each_side(b, side, x + offset, 1.1, 0.02, (0.05, 1.1, 0.07), "white")

    return build


def window_glass(ground):
    def build(b):
        for side, x, width, _ in windows_of(ground):
            on_each_side(b, side, x, 1.1, 0.005, (width, 1.1, 0.05), "tint")

    return build


def flower_boxes(b):
    # Under the front windows of an upper floor
    for x in (-3, -1.15, 1.15, 3):
        b.box((x, 0.4, -4.17), (0.86, 0.2, 0.24), "wood")
        for i in range(5):
            at = x - 0.32 + i * 0.16
            b.ball((at, 0.54, -4.17), (0.11, 0.09, 0.1), "leaf" if i % 2 else "leaf_light")
            color = ("petal", "book_yellow", "book_red")[i % 3]
            b.ball((at, 0.63, -4.21 + 0.05 * (i % 2)), (0.05, 0.05, 0.05), color)


def house_door(b):
    b.box((0, 0.94, -4.02), (0.94, 1.72, 0.08), "tint", bevel=0)
    for x in (-0.22, 0.22):
        b.box((x, 0.5, -4.07), (0.32, 0.62, 0.04), "tint")
        b.box((x, 1.22, -4.07), (0.32, 0.6, 0.04), "tint")


def house_door_frame(b):
    for x in (-0.54, 0.54):
        b.box((x, 0.98, -4.06), (0.14, 1.8, 0.16), "white")
    b.box((0, 1.87, -4.06), (1.22, 0.12, 0.18), "white")
    b.box((0, 0.04, -4.25), (1.5, 0.08, 0.5), "stone_light")
    b.ball((0.38, 0.92, -4.12), (0.045, 0.045, 0.045), "brass")
    # A roof over the door, held by two braces
    b.box((0, 2.02, -4.32), (1.6, 0.07, 0.7), "metal_dark", tilt=-10)
    for x in (-0.66, 0.66):
        b.tube((x, 1.62, -4.03), (x, 1.96, -4.5), 0.025, "metal_dark", sides=6)


ROOF_RISE, ROOF_RUN = 2.3, 4.5  # How far a slope goes up and in


def roof_gable(b):
    # The ridge goes along X, so that the front shows the tiles.
    rows = 9
    angle = math.degrees(math.atan2(ROOF_RISE, ROOF_RUN))
    length = math.hypot(ROOF_RISE, ROOF_RUN) / rows
    for side in SIDES:
        for i in range(rows):
            up = (i + 0.5) / rows
            b.box(
                (0, up * ROOF_RISE + 0.02, side * (1 - up) * ROOF_RUN),
                (8.8, 0.1, length + 0.1), "tint", bevel=0,
                tilt=side * (angle - 5),
            )  # fmt: skip
    b.box((0, ROOF_RISE + 0.08, 0), (8.86, 0.16, 0.3), "tint", bevel=0.03)


def roof_gable_wall(b):
    # The triangles at the ends, with the part under the roof in between
    low, high = 0, ROOF_RISE * 4 / ROOF_RUN
    b.prism([(-4, low), (4, low), (0, high)], 3.99, "tint")


def roof_gable_trim(b):
    # The boards along the edges, and a round window at each end
    angle = math.degrees(math.atan2(ROOF_RISE, ROOF_RUN))
    length = math.hypot(ROOF_RISE, ROOF_RUN)
    for x in (-4.38, 4.38):
        for side in SIDES:
            b.box(
                (x, ROOF_RISE / 2 - 0.09, side * ROOF_RUN / 2),
                (0.08, 0.2, length), "white", bevel=0, tilt=side * angle,
            )  # fmt: skip
        wall = math.copysign(3.98, x)
        out = math.copysign(0.06, x)
        b.tube((wall, 0.85, 0), (wall + out, 0.85, 0), 0.42, "white", sides=20)
        b.tube((wall, 0.85, 0), (wall + out * 1.3, 0.85, 0), 0.33, "water", sides=20)
    for z in (-4.47, 4.47):
        b.box((0, -0.06, z), (8.8, 0.13, 0.1), "white", bevel=0)  # Gutter


def roof_machines(b):
    # What stands on a flat roof
    b.box((-1.9, 0.5, 1.2), (1.6, 1, 1.4), "stone")  # Way up
    b.box((-1.9, 1.04, 1.2), (1.8, 0.1, 1.6), "metal_dark")
    b.box((-1.9, 0.42, 0.48), (0.6, 0.84, 0.05), "metal", bevel=0)
    b.box((1.9, 0.35, -0.8), (1.2, 0.6, 0.9), "stone_light")  # Air conditioning
    b.box((1.9, 0.03, -0.8), (1.3, 0.06, 1), "metal_dark", bevel=0)
    b.tube((1.9, 0.65, -0.8), (1.9, 0.68, -0.8), 0.34, "metal_dark", sides=16)
    for x in (1.2, 1.8):
        b.tube((x, 0, 1.8), (x, 0.6, 1.8), 0.1, "metal", sides=10)
        b.tube((x, 0.6, 1.8), (x, 0.72, 1.8), 0.17, "metal_dark", end_radius=0.05, sides=10)


def roof_flag(b):
    b.box((0, 0.1, 0), (0.5, 0.2, 0.5), "stone_light")
    b.tube((0, 0.2, 0), (0, 3, 0), 0.05, "metal", sides=8)
    b.ball((0, 3.03, 0), (0.09, 0.09, 0.09), "brass")
    for i in range(6):
        # It waves in the wind.
        z = 0.07 * math.sin(i * 1.1)
        for y, color in ((2.72, "book_blue"), (2.5, "book_yellow"), (2.28, "leaf")):
            b.box((0.16 + i * 0.22, y, z), (0.23, 0.22, 0.03), color, bevel=0)


def pediment(b):
    # The triangle on top of the front of the town hall
    b.prism_front([(-3, 0), (3, 0), (0, 1.25)], (-4.3, -3.7), "stone_light")
    b.prism_front([(-2.3, 0.16), (2.3, 0.16), (0, 1.08)], (-4.33, -4.2), "white")
    b.box((0, 0.04, -4), (6.3, 0.14, 0.8), "white")


def sign(emblem):
    """A round sign over the door, with an emblem that faces -Z."""

    def build(b):
        b.tube((0, 0, -3.98), (0, 0, -4.12), 0.5, "wood_dark", sides=28)
        b.tube((0, 0, -4.05), (0, 0, -4.14), 0.44, "cream", sides=28)
        emblem(b)

    return build


def emblem_book(b):
    b.box((0, -0.01, -4.15), (0.62, 0.42, 0.03), "book_green", bevel=0)
    for x in (-0.15, 0.15):
        b.box((x, 0.01, -4.17), (0.27, 0.37, 0.04), "white", bevel=0)
        for y in (-0.08, 0, 0.08):
            b.box((x, y, -4.195), (0.18, 0.02, 0.01), "ink", bevel=0)


def emblem_gear(b):
    for i in range(8):
        turn = math.tau * i / 8
        x, y = math.cos(turn), math.sin(turn)
        b.tube((x * 0.2, y * 0.2, -4.17), (x * 0.34, y * 0.34, -4.17), 0.055, "metal", sides=6)
    b.tube((0, 0, -4.13), (0, 0, -4.2), 0.26, "metal", sides=24)
    b.tube((0, 0, -4.15), (0, 0, -4.21), 0.11, "cream", sides=16)


def emblem_cap(b):
    # A graduation cap, seen from the front
    b.prism_front([(-0.36, 0.08), (0, -0.06), (0.36, 0.08), (0, 0.22)], (-4.2, -4.13), "ink")
    b.prism_front([(-0.2, -0.18), (0.2, -0.18), (0.2, 0.0), (0, -0.08), (-0.2, 0.0)], (-4.18, -4.13), "ink")
    b.box((0.3, -0.06, -4.2), (0.025, 0.26, 0.02), "book_yellow", bevel=0)
    b.ball((0.3, -0.2, -4.2), (0.04, 0.06, 0.03), "book_yellow")


def emblem_clock(b):
    for i in range(12):
        turn = math.tau * i / 12
        size = 0.045 if i % 3 == 0 else 0.025
        b.tube(
            (math.cos(turn) * 0.36, math.sin(turn) * 0.36, -4.13),
            (math.cos(turn) * 0.36, math.sin(turn) * 0.36, -4.16), size, "ink", sides=8,
        )  # fmt: skip
    b.tube((0, 0, -4.16), (0.16, 0.12, -4.16), 0.025, "ink", sides=6)
    b.tube((0, 0, -4.165), (-0.17, 0.25, -4.165), 0.018, "ink", sides=6)
    b.ball((0, 0, -4.17), (0.04, 0.04, 0.03), "book_red")


# Parts of a room, seen from the inside. The front of each is at +Z, which is
# where the camera is, and the wall behind it ends at z = 0.
def room_door(b):
    for x in (-0.46, 0.46):
        b.box((x, 0.85, 0.03), (0.9, 1.7, 0.08), "wood", bevel=0.01)
        b.box((x, 0.42, 0.075), (0.6, 0.5, 0.03), "wood_dark")
        b.box((x, 1.2, 0.07), (0.6, 0.66, 0.03), "white", bevel=0)
        b.box((x, 1.2, 0.08), (0.5, 0.56, 0.03), "water", bevel=0)
        b.box((x * 0.2, 0.85, 0.11), (0.04, 0.24, 0.05), "brass", bevel=0)
    for x in (-0.99, 0.99):
        b.box((x, 0.88, 0.05), (0.16, 1.76, 0.18), "white")
    b.box((0, 1.77, 0.05), (2.14, 0.14, 0.2), "white")
    # A mat, and a sign with somebody running out
    b.box((0, 0.015, 0.75), (1.5, 0.03, 0.7), "leaf", bevel=0)
    b.box((0, 0.025, 0.75), (1.3, 0.03, 0.5), "leaf_light", bevel=0)


def room_window(b):
    for x in (-0.62, 0.62):
        b.box((x, 1.3, 0.03), (0.09, 0.96, 0.12), "white", bevel=0)
    b.box((0, 1.76, 0.03), (1.33, 0.09, 0.13), "white", bevel=0)
    b.box((0, 0.84, 0.07), (1.45, 0.07, 0.24), "white", bevel=0)
    b.box((0, 1.3, 0.02), (0.05, 0.9, 0.08), "white", bevel=0)
    b.box((0, 1.38, 0.02), (1.2, 0.05, 0.08), "white", bevel=0)
    b.tube((-0.88, 1.84, 0.11), (0.88, 1.84, 0.11), 0.025, "brass", sides=8)
    for side in SIDES:
        for i in range(4):  # Folds of the curtain
            b.box(
                (side * (0.8 - i * 0.075), 1.31, 0.1 + 0.02 * (i % 2)),
                (0.08, 1.04, 0.05), "fabric_red", bevel=0.01,
            )  # fmt: skip


def room_window_glass(b):
    b.box((0, 1.3, 0), (1.2, 0.9, 0.05), "tint", bevel=0)


# Furniture
def rug(b):
    b.box((0, 0.008, 0), (3, 0.016, 2), "fabric_red", bevel=0)
    b.box((0, 0.013, 0), (2.7, 0.016, 1.7), "cream", bevel=0)
    b.box((0, 0.018, 0), (2.5, 0.016, 1.5), "fabric_red", bevel=0)
    for x in (-0.75, 0, 0.75):
        b.prism_flat([(x - 0.3, 0), (x, -0.5), (x + 0.3, 0), (x, 0.5)], (0.01, 0.03), "book_yellow")
        b.prism_flat([(x - 0.16, 0), (x, -0.28), (x + 0.16, 0), (x, 0.28)], (0.01, 0.034), "fabric")
    for x in (-1.54, 1.54):
        for i in range(12):
            b.box((x, 0.006, -0.93 + i * 0.169), (0.09, 0.012, 0.05), "cream", bevel=0)


def table(b):
    b.tube((0, 0.56, 0), (0, 0.62, 0), 0.62, "wood", sides=28)
    b.tube((0, 0.06, 0), (0, 0.56, 0), 0.07, "wood_dark", sides=12)
    b.tube((0, 0, 0), (0, 0.08, 0), 0.34, "wood_dark", end_radius=0.2, sides=20)
    # A bowl of fruit and a cup
    b.lathe([(0, 0.62), (0.1, 0.62), (0.21, 0.72), (0.19, 0.72), (0, 0.66)], "white")
    b.ball((-0.07, 0.74, 0.02), (0.075, 0.075, 0.075), "book_red", detail=2)
    b.ball((0.07, 0.74, 0.05), (0.075, 0.075, 0.075), "book_yellow", detail=2)
    b.ball((0.01, 0.75, -0.08), (0.075, 0.075, 0.075), "leaf_light", detail=2)
    b.tube((0.36, 0.62, 0.2), (0.36, 0.72, 0.2), 0.05, "fabric", end_radius=0.06)


def chair(b):
    b.box((0, 0.37, 0), (0.46, 0.06, 0.44), "wood")
    b.soft_box((0, 0.42, 0.01), (0.4, 0.06, 0.38), "fabric", 0.02)
    for x in (-0.19, 0.19):
        b.box((x, 0.17, 0.17), (0.05, 0.34, 0.05), "wood_dark", bevel=0)
        b.box((x, 0.43, -0.19), (0.05, 0.86, 0.05), "wood_dark", bevel=0)
    for y in (0.6, 0.78):
        b.box((0, y, -0.19), (0.38, 0.1, 0.035), "wood")


def sofa(b):
    for x in (-0.75, 0.75):
        for z in (-0.25, 0.25):
            b.box((x, 0.04, z), (0.08, 0.08, 0.08), "wood_dark", bevel=0)
    b.soft_box((0, 0.2, 0), (1.7, 0.26, 0.72), "fabric", 0.05)
    b.soft_box((0, 0.5, -0.27), (1.7, 0.6, 0.22), "fabric", 0.08)
    for x in (-0.8, 0.8):
        b.soft_box((x, 0.36, 0.02), (0.2, 0.46, 0.74), "fabric", 0.08)
    for x in (-0.35, 0.35):
        b.soft_box((x, 0.38, 0.06), (0.68, 0.16, 0.56), "fabric_light", 0.05)
    b.soft_box((-0.52, 0.56, -0.06), (0.32, 0.3, 0.14), "book_yellow", 0.06)


def plant(b):
    b.lathe([(0, 0), (0.17, 0), (0.24, 0.36), (0.2, 0.36), (0, 0.33)], "white")
    b.tube((0, 0.3, 0), (0, 0.335, 0), 0.2, "soil", sides=16)
    b.tube((0, 0.33, 0), (0, 0.75, 0), 0.03, "wood_dark", sides=6)
    for i in range(11):
        turn = i * 2.4  # The golden angle, so leaves don't cover each other
        height = 0.5 + i * 0.065
        reach = 0.34 - i * 0.022
        b.ball(
            (math.cos(turn) * reach * 0.6, height, math.sin(turn) * reach * 0.6),
            (0.17, 0.09, 0.17), "leaf" if i % 2 else "leaf_light", detail=2,
        )  # fmt: skip


def painting(b):
    # Hangs on a wall that ends at the middle of its tile.
    b.box((0, 1.32, 0.02), (0.96, 0.72, 0.06), "brass")
    b.box((0, 1.32, 0.045), (0.84, 0.6, 0.03), "water", bevel=0)
    b.box((0, 1.11, 0.05), (0.84, 0.18, 0.03), "leaf_light", bevel=0)
    b.prism_front([(-0.38, 1.2), (0.06, 1.2), (-0.16, 1.45)], (0.05, 0.067), "stone")
    b.prism_front([(-0.08, 1.2), (0.36, 1.2), (0.14, 1.38)], (0.05, 0.069), "stone_light")
    b.tube((0.27, 1.5, 0.05), (0.27, 1.5, 0.068), 0.06, "book_yellow", sides=16)


def workbench(b):
    b.box((0, 0.62, 0), (1.6, 0.08, 0.6), "wood")
    b.box((0, 0.2, 0), (1.4, 0.04, 0.46), "wood_dark", bevel=0)
    for x in (-0.7, 0.7):
        for z in (-0.22, 0.22):
            b.box((x, 0.3, z), (0.09, 0.6, 0.09), "wood_dark", bevel=0)
    b.box((-0.4, 0.33, 0), (0.42, 0.22, 0.32), "book_red")  # Toolbox
    b.tube((-0.52, 0.47, 0), (-0.28, 0.47, 0), 0.02, "metal", sides=6)
    b.box((0.58, 0.73, 0.12), (0.16, 0.14, 0.24), "metal")  # Vise
    b.tube((0.58, 0.73, 0.24), (0.58, 0.73, 0.36), 0.02, "metal_dark", sides=8)
    b.tube((-0.5, 0.68, 0.1), (-0.16, 0.68, 0.16), 0.02, "wood_dark", sides=6)  # Hammer
    b.box((-0.5, 0.69, 0.1), (0.07, 0.06, 0.2), "metal")
    for x, y, size in ((0.1, -0.02, 0.13), (0.28, 0.1, 0.09)):  # Gears
        for i in range(8):
            turn = math.tau * i / 8
            tip = (x + math.cos(turn) * size, 0.68, y + math.sin(turn) * size)
            b.box(tip, (0.035, 0.03, 0.035), "brass", bevel=0)
        b.tube((x, 0.66, y), (x, 0.7, y), size * 0.92, "brass", sides=16)
    # A board with tools on it
    b.box((0, 1.12, -0.28), (1.6, 0.7, 0.04), "wood_dark", bevel=0)
    for i, color in enumerate(("book_red", "book_blue", "book_yellow", "book_green")):
        x = -0.55 + i * 0.36
        b.box((x, 1.0, -0.24), (0.05, 0.2, 0.04), color, bevel=0)
        b.box((x, 1.2, -0.24), (0.03 + 0.04 * (i % 2), 0.2, 0.03), "metal", bevel=0)


# The church and the monastery, which have shapes of their own
def arch(b, side, x, y, size, depths, color):
    """A panel with a round top on a side, between two distances from the middle."""
    width, height = size
    radius = width / 2
    outline = [(x - radius, y), (x + radius, y)] + [
        (x + radius * math.cos(turn), y + height - radius + radius * math.sin(turn))
        for turn in (math.pi * i / 10 for i in range(11))
    ]
    sign = -1 if side in ("front", "left") else 1
    ends = [sign * depth for depth in depths]
    if side in ("front", "back"):
        b.prism_front(outline, ends, color)
    else:
        b._extrude(outline, ends, color, lambda p, d: (d, p[1], p[0]))


# The side, middle, bottom, size and wall of each window. The church is narrower
# than its tile, and its tower stands in front.
CHURCH_WINDOWS = [
    *((side, z, 1, (0.8, 2.3), 3.7) for side in ("left", "right") for z in (-2.5, -0.6, 1.3, 3.1)),
    *(("front", x, 1, (0.7, 2), 3.6) for x in (-2.5, 2.5)),
    ("back", 0, 1, (1.5, 2.7), 4),
]
ROSE = (0, 3.05, 0.6)  # The round window over the door


def church_windows(b):
    for side, x, y, (width, height), wall in CHURCH_WINDOWS:
        arch(b, side, x, y - 0.1, (width + 0.24, height + 0.22), (wall - 0.05, wall + 0.05), "stone_light")
    for side in ("left", "right"):
        for z in (-1.55, 0.35, 2.2):  # Buttresses hold the walls up
            on_each_side(b, side, z, 1.4, -0.15, (0.36, 2.8, 0.36), "stone_light")
            on_each_side(b, side, z, 2.85, -0.19, (0.44, 0.12, 0.4), "stone")
    x, y, radius = ROSE
    b.tube((x, y, -3.95), (x, y, -4.06), radius + 0.12, "stone_light", sides=28)


def church_glass(b):
    colors = ("book_blue", "book_red", "book_yellow", "book_green")
    for side, x, y, (width, height), wall in CHURCH_WINDOWS:
        arch(b, side, x, y, (width, height), (wall, wall + 0.07), "book_yellow")
        rows, tall = 4, height - width / 2
        for row in range(rows):
            for column in range(2):
                on_each_side(
                    b, side, x + (column - 0.5) * width / 2,
                    y + (row + 0.5) * tall / rows, wall - 4 + 0.065,
                    (width / 2 - 0.05, tall / rows - 0.05, 0.05),
                    colors[(row + column * 2) % 4],
                )  # fmt: skip
    x, y, radius = ROSE
    b.tube((x, y, -4.0), (x, y, -4.08), radius, "book_blue", sides=28)
    for i in range(8):
        turn = math.tau * i / 8
        at = (x + math.cos(turn) * radius * 0.62, y + math.sin(turn) * radius * 0.62)
        b.tube((*at, -4.05), (*at, -4.1), 0.17, colors[1 + i % 2], sides=12)
    b.tube((x, y, -4.05), (x, y, -4.1), 0.17, "book_green", sides=16)


def church_door(b):
    arch(b, "front", 0, 0.08, (1.1, 1.85), (3.95, 4.08), "tint")
    for x in (-0.36, -0.13, 0.13, 0.36):
        b.box((x, 0.72, -4.09), (0.17, 1.2, 0.04), "tint", bevel=0)


def church_door_frame(b):
    arch(b, "front", 0, 0, (1.55, 2.12), (3.9, 4.05), "stone_light")
    b.box((0, 0.04, -4.25), (1.8, 0.08, 0.5), "stone_light")
    for y in (0.4, 1.05):
        for x in (-0.3, 0.3):
            b.box((x, y, -4.12), (0.44, 0.06, 0.03), "metal_dark", bevel=0)
    for x in (-0.07, 0.07):
        b.ball((x, 0.8, -4.13), (0.04, 0.04, 0.04), "brass")


CHURCH_RISE, CHURCH_RUN = 3.2, 4.0


def church_roof(b):
    # The ridge goes along Z, so that the front has a pointed top.
    rows = 9
    for side in SIDES:
        for i in range(rows):
            low, high = i / rows, (i + 1.1) / rows
            (x0, y0), (x1, y1) = (
                (side * CHURCH_RUN * (1 - up), CHURCH_RISE * up) for up in (low, min(high, 1))
            )
            b.prism_front(
                [(x0, y0), (x1, y1), (x1, y1 + 0.08), (x0, y0 + 0.17)],
                (-3.8, 4.2), "tint",
            )  # fmt: skip
    b.box((0, CHURCH_RISE + 0.08, 0.2), (0.3, 0.14, 8.05), "tint", bevel=0.03)


def church_gable(b):
    top = CHURCH_RISE - 0.05
    b.prism_front([(-3.7, 0), (3.7, 0), (3.7, 0.2), (0, top), (-3.7, 0.2)], (-3.6, 3.99), "tint")


def church_belfry(b):
    # Sits on a tower that's 2.6 wide, and is open on all sides.
    b.box((0, 0.08, 0), (2.9, 0.16, 2.9), "stone_light")
    for x in (-1.08, 1.08):
        for z in (-1.08, 1.08):
            b.box((x, 0.85, z), (0.42, 1.5, 0.42), "cream")
    b.box((0, 1.62, 0), (2.9, 0.18, 2.9), "stone_light")
    b.tube((0, 1.5, 0), (0, 1.2, 0), 0.06, "wood_dark", sides=8)
    b.lathe([(0, 0.42), (0.6, 0.42), (0.5, 0.6), (0.36, 0.95), (0.25, 1.2), (0, 1.25)], "brass", sides=20)
    b.ball((0, 0.4, 0), (0.12, 0.12, 0.12), "metal_dark")


def church_spire(b):
    b.tube((0, 0, 0), (0, 0.5, 0), 1.75, "tint", end_radius=1.25, sides=8)
    b.tube((0, 0.5, 0), (0, 3.6, 0), 1.25, "tint", end_radius=0.05, sides=8)


def church_cross(b):
    b.ball((0, 0.1, 0), (0.13, 0.13, 0.13), "brass", detail=2)
    b.box((0, 0.55, 0), (0.1, 0.9, 0.1), "brass")
    b.box((0, 0.68, 0), (0.52, 0.1, 0.1), "brass")


def monastery_arches():
    """The side and middle of each arch. The front leaves room for the door."""
    for side in ("front", "back", "left", "right"):
        for x in ((-3.05, -1.65, 1.65, 3.05) if side == "front" else (-3, -1, 1, 3)):
            yield side, x


def monastery_arcade(b):
    for side, x in monastery_arches():
        arch(b, side, x, 0.3, (1.26, 1.52), (3.95, 4.09), "stone_light")
        arch(b, side, x, 0.3, (0.98, 1.38), (4.0, 4.11), "wood_dark")
        for offset in (-0.56, 0.56):  # Columns
            on_each_side(b, side, x + offset, 0.72, 0.13, (0.13, 0.84, 0.13), "stone_light")
            on_each_side(b, side, x + offset, 1.15, 0.13, (0.19, 0.08, 0.19), "stone_light")


def monastery_windows(b):
    for side, x in monastery_arches():
        arch(b, side, x, 0.48, (0.86, 1.2), (3.95, 4.05), "stone_light")
        on_each_side(b, side, x, 0.46, 0.07, (0.96, 0.08, 0.2), "stone_light")


def monastery_glass(b):
    for side, x in monastery_arches():
        arch(b, side, x, 0.54, (0.64, 1.04), (4.0, 4.07), "tint")


def monastery_roof(b):
    # Goes up from every side, to a flat place for the turret.
    rows, rise = 8, 2.1
    for i in range(rows):
        low, high = i / rows, (i + 1) / rows
        b.frustum(4.45 - 3.4 * low + 0.05, 4.45 - 3.4 * high, rise * low, rise * high, "tint")


def monastery_turret(b):
    b.box((0, 0.1, 0), (2.1, 0.24, 2.1), "stone_light")
    b.tube((0, 0.2, 0), (0, 1.5, 0), 0.82, "cream", sides=16)
    for i in range(4):
        turn = math.tau * i / 4
        x, z = math.sin(turn), math.cos(turn)
        b.box((x * 0.8, 0.85, z * 0.8), (0.34 if z else 0.1, 0.8, 0.34 if x else 0.1), "wood_dark", bevel=0)
    b.tube((0, 1.45, 0), (0, 1.6, 0), 1, "stone_light", sides=16)
    b.lathe(
        [(0, 1.58), (0.8, 1.6), (1, 1.85), (0.98, 2.1), (0.72, 2.5), (0.34, 2.85),
         (0.13, 3.15), (0.05, 3.4), (0, 3.42)], "copper", sides=20,
    )  # fmt: skip


# Furniture of the church and the monastery
def pew(b):
    b.box((0, 0.36, 0.02), (1.7, 0.06, 0.4), "wood")
    b.box((0, 0.62, -0.2), (1.7, 0.42, 0.05), "wood", tilt=-6)
    b.box((0, 0.85, -0.22), (1.74, 0.06, 0.09), "wood_dark")
    for x in (-0.84, 0.84):
        b.box((x, 0.36, 0), (0.07, 0.72, 0.48), "wood_dark")
        b.tube((x - 0.036, 0.74, -0.03), (x + 0.036, 0.74, -0.03), 0.15, "wood_dark", sides=16)


def candle(b, x, y, z, height):
    b.tube((x, y, z), (x, y + height, z), 0.035, "white", sides=8)


def flame(b, x, y, z):
    b.ball((x, y + 0.05, z), (0.028, 0.055, 0.028), "lamp")


ALTAR_CANDLES = (-0.68, 0.68)


def altar(b):
    b.box((0, 0.06, 0), (2, 0.12, 0.9), "stone_light")
    b.box((0, 0.42, 0), (1.5, 0.62, 0.5), "stone")
    b.box((0, 0.76, 0), (1.74, 0.07, 0.64), "white")
    b.box((0, 0.6, 0), (0.6, 0.36, 0.67), "fabric_red", bevel=0)  # Cloth, on both sides
    b.box((0, 0.8, 0), (0.62, 0.015, 0.66), "fabric_red", bevel=0)
    for side in SIDES:
        b.box((0, 0.62, side * 0.34), (0.05, 0.24, 0.01), "brass", bevel=0)
        b.box((0, 0.66, side * 0.34), (0.16, 0.05, 0.01), "brass", bevel=0)
    b.box((0, 0.83, 0), (0.22, 0.05, 0.16), "brass")
    b.box((0, 1.12, 0), (0.06, 0.56, 0.06), "brass")
    b.box((0, 1.22, 0), (0.32, 0.06, 0.06), "brass")
    for x in ALTAR_CANDLES:
        b.tube((x, 0.79, 0), (x, 0.85, 0), 0.09, "brass", end_radius=0.05)
        candle(b, x, 0.85, 0, 0.22)


def altar_glow(b):
    for x in ALTAR_CANDLES:
        flame(b, x, 1.07, 0)


STAND_CANDLES = ((-0.2, 1.05), (0, 1.17), (0.2, 1.05))


def candle_stand(b):
    b.tube((0, 0, 0), (0, 0.06, 0), 0.2, "brass", end_radius=0.12, sides=14)
    b.tube((0, 0.05, 0), (0, 1.0, 0), 0.03, "brass", sides=8)
    b.box((0, 0.95, 0), (0.46, 0.04, 0.05), "brass")
    for x, y in STAND_CANDLES:
        b.tube((x, y - 0.12, 0), (x, y, 0), 0.03, "brass", end_radius=0.06, sides=8)
        candle(b, x, y, 0, 0.18)


def candle_stand_glow(b):
    for x, y in STAND_CANDLES:
        flame(b, x, y + 0.18, 0)


def lectern(b):
    # An open manuscript on a slope towards the camera, see SIDES
    b.box((0, 0.04, 0), (0.44, 0.08, 0.4), "wood_dark")
    b.box((0, 0.42, 0), (0.12, 0.76, 0.12), "wood")
    b.box((0, 0.84, 0), (0.66, 0.05, 0.48), "wood", tilt=24)
    b.box((0, 0.875, 0.01), (0.58, 0.02, 0.4), "book_red", bevel=0, tilt=24)
    for x in (-0.14, 0.14):
        b.box((x, 0.895, 0.01), (0.26, 0.03, 0.36), "cream", bevel=0, tilt=24)
        for i in range(4):
            z = -0.1 + i * 0.075
            b.box((x, 0.914 - z * 0.445, z + 0.015), (0.18, 0.01, 0.02), "ink", bevel=0, tilt=24)
    b.box((-0.21, 0.965, -0.115), (0.07, 0.012, 0.07), "book_blue", bevel=0, tilt=24)


def pea_plants(b):
    b.box((0, 0.14, 0), (0.92, 0.28, 0.42), "wood")
    b.box((0, 0.27, 0), (0.84, 0.04, 0.34), "soil", bevel=0)


def pea_plants_idle(b):
    # What puzzles replace: the plants that Gregor Mendel bred, some with purple
    # flowers and some with white ones
    for i in range(4):
        x = -0.33 + i * 0.22
        tall = 1.0 if i != 2 else 0.62  # Mendel compared tall and short ones too.
        b.tube((x, 0.28, 0), (x, 0.28 + tall, 0), 0.012, "wood_dark", sides=6)
        steps = round(tall / 0.16)
        for k in range(steps):
            y = 0.36 + k * 0.16
            swing = 0.06 if k % 2 else -0.06
            b.ball((x + swing, y, 0.03), (0.075, 0.05, 0.075), "leaf" if k % 2 else "leaf_light")
            if k % 3 == 1:  # Pods
                b.ball((x - swing, y - 0.02, 0.07), (0.022, 0.07, 0.022), "leaf_light")
        b.ball((x, 0.3 + tall, 0.05), (0.06, 0.055, 0.05), "white" if i == 3 else "purple")
        b.ball((x + 0.05, 0.16 + tall, 0.08), (0.045, 0.04, 0.04), "white" if i == 3 else "purple")


def garden_soil(b):
    """A raised bed, with soil at 0.24."""
    b.box((0, 0.12, 0), (1.7, 0.24, 0.8), "wood")
    b.box((0, 0.23, 0), (1.6, 0.05, 0.7), "soil", bevel=0)
    for x in (-0.83, 0.83):
        for z in (-0.38, 0.38):
            b.box((x, 0.15, z), (0.09, 0.3, 0.09), "wood_dark")


def carrot_bed(b):
    garden_soil(b)
    for row in range(2):
        for i in range(6):
            x, z = -0.65 + i * 0.26, -0.17 + row * 0.34
            b.tube((x, 0.24, z), (x, 0.31, z), 0.055, "carrot", end_radius=0.04, sides=8)
            for k in range(5):
                turn = math.tau * k / 5 + i
                b.tube(
                    (x, 0.3, z), (x + 0.1 * math.cos(turn), 0.52, z + 0.1 * math.sin(turn)),
                    0.012, "leaf_light" if k % 2 else "leaf", end_radius=0.03, sides=5,
                )  # fmt: skip


def seed_bed(b):
    # An empty bed that the player plants something in, see growth.cpp
    garden_soil(b)
    b.box((-0.72, 0.36, 0.3), (0.03, 0.3, 0.03), "wood_dark", bevel=0)
    b.box((-0.72, 0.46, 0.3), (0.2, 0.13, 0.04), "cream", bevel=0)
    for side in SIDES:  # A leaf on both sides of its sign
        b.ball((-0.72, 0.46, 0.3 + side * 0.02), (0.05, 0.035, 0.01), "leaf")


def cabbage_bed(b):
    garden_soil(b)
    for row in range(2):
        for i in range(4):
            x, z = -0.6 + i * 0.4, -0.17 + row * 0.34
            for k in range(6):
                turn = math.tau * k / 6 + i
                b.ball(
                    (x + 0.1 * math.cos(turn), 0.3, z + 0.1 * math.sin(turn)),
                    (0.09, 0.06, 0.09), "leaf_light" if k % 2 else "leaf",
                )  # fmt: skip
            b.ball((x, 0.35, z), (0.12, 0.11, 0.12), "cabbage", detail=2)


def tomato_bed(b):
    garden_soil(b)
    for i in range(4):
        x = -0.6 + i * 0.4
        b.tube((x, 0.24, 0), (x, 1.2, 0), 0.018, "wood_dark", sides=6)
        for k in range(6):
            turn, y = k * 2.4 + i, 0.42 + k * 0.13
            dx, dz = math.cos(turn), math.sin(turn)
            b.ball((x + dx * 0.08, y, dz * 0.1), (0.13, 0.08, 0.13), "leaf" if k % 2 else "leaf_light")
            if k < 5:
                b.ball(
                    (x - dx * 0.12, y - 0.02, -dz * 0.17), (0.06, 0.055, 0.06),
                    "leaf_light" if k == 4 else "book_red", detail=2,
                )  # fmt: skip


def flower_bed(b):
    garden_soil(b)
    colors = ("petal", "white", "purple", "petal_center", "book_red")
    for row in range(3):
        for i in range(6):
            x, z = -0.68 + i * 0.26 + (row % 2) * 0.07, -0.22 + row * 0.22
            y = 0.44 + (i * 2 + row) % 3 * 0.06
            b.ball((x, 0.28, z), (0.1, 0.07, 0.1), "leaf")
            b.tube((x, 0.25, z), (x, y, z), 0.012, "leaf_light", sides=5)
            color = colors[(i + row * 2) % 5]
            for k in range(5):
                turn = math.tau * k / 5
                b.ball((x + 0.05 * math.cos(turn), y, z + 0.05 * math.sin(turn)), (0.04, 0.022, 0.04), color)
            b.ball((x, y + 0.015, z), (0.028, 0.022, 0.028), "carrot" if color == "petal_center" else "petal_center")


def sunflowers(b):
    garden_soil(b)
    for i in range(4):
        x, top = -0.6 + i * 0.4, (1.3, 1.5, 1.2, 1.42)[i]
        b.tube((x, 0.24, 0), (x, top, 0), 0.025, "leaf", sides=6)
        for k, y in enumerate((0.5, 0.75, 1.0)):
            b.ball((x + (0.1 if k % 2 else -0.1), y, 0), (0.12, 0.03, 0.08), "leaf_light")
        for side in SIDES:  # One on each side, see SIDES
            for k in range(12):
                turn = math.tau * k / 12
                b.ball(
                    (x + 0.14 * math.cos(turn), top + 0.14 * math.sin(turn), side * 0.04),
                    (0.05, 0.05, 0.02), "petal_center",
                )  # fmt: skip
            b.tube((x, top, 0), (x, top, side * 0.075), 0.11, "wood_dark", sides=14)


def hedge(b):
    # Fills its tile, so that it can go on in every direction
    b.box((0, 0.42, 0), (1, 0.84, 1), "leaf", bevel=0)
    for i in range(14):
        turn, reach = i * 2.4, 0.1 + 0.025 * i
        b.ball(
            (math.cos(turn) * reach, 0.83, math.sin(turn) * reach),
            (0.13, 0.06, 0.13), "leaf_light" if i % 3 else "leaf",
        )  # fmt: skip
    for side in SIDES:
        for i in range(7):
            along, y = -0.4 + i * 0.135, 0.2 + (i * 3 % 5) * 0.12
            b.ball((along, y, side * 0.49), (0.09, 0.07, 0.035), "leaf_light")
            b.ball((side * 0.49, y, along), (0.035, 0.07, 0.09), "leaf_light")


def garden_arch(b):
    # Stands between two hedges that are 3 tiles apart
    garden_path(b)
    points = [(-1.4, 0), (-1.4, 1.5)] + [
        (-1.4 * math.cos(math.pi * i / 10), 1.5 + 0.8 * math.sin(math.pi * i / 10))
        for i in range(1, 10)
    ] + [(1.4, 1.5), (1.4, 0)]  # fmt: skip
    for z in (-0.2, 0.2):
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            b.tube((x0, y0, z), (x1, y1, z), 0.035, "white", sides=8)
    for x, y in points[1:-1]:
        b.tube((x, y, -0.2), (x, y, 0.2), 0.025, "white", sides=6)
    for i in range(30):  # Roses climb over it
        way = i / 29 * (len(points) - 1)
        k = min(int(way), len(points) - 2)
        (x0, y0), (x1, y1) = points[k], points[k + 1]
        x, y = x0 + (x1 - x0) * (way - k), y0 + (y1 - y0) * (way - k)
        y = max(y, 0.1)
        z = 0.2 * math.sin(i * 2.4)
        b.ball((x, y, z), (0.11, 0.1, 0.13), "leaf" if i % 2 else "leaf_light")
        if i % 2:
            for side in SIDES:
                b.ball((x, y + 0.02, side * 0.27), (0.065, 0.065, 0.05), "petal" if i % 4 == 1 else "fabric_red")


def garden_path(b):
    for x, z, size in ((-0.22, -0.26, 0.2), (0.24, -0.2, 0.22), (-0.24, 0.22, 0.23), (0.22, 0.27, 0.19)):
        b.tube((x, 0, z), (x, 0.035, z), size, "stone", end_radius=size * 0.93, sides=9)


def beehive(b):
    for x in (-0.2, 0.2):
        for z in (-0.16, 0.16):
            b.box((x, 0.11, z), (0.06, 0.22, 0.06), "wood_dark")
    b.box((0, 0.24, 0), (0.6, 0.05, 0.52), "wood_dark")
    for i, color in enumerate(("white", "petal_center", "white")):
        b.box((0, 0.37 + i * 0.22, 0), (0.5, 0.2, 0.42), color)
        for side in SIDES:
            b.box((0, 0.4 + i * 0.22, side * 0.212), (0.14, 0.03, 0.01), "wood_dark", bevel=0)
    b.box((0, 0.94, 0), (0.58, 0.06, 0.5), "metal")
    for side in SIDES:
        b.box((0, 0.285, side * 0.213), (0.3, 0.03, 0.01), "ink", bevel=0)
        for x, y in ((-0.17, 0.48), (0.2, 0.68), (0.05, 0.34)):  # Bees
            b.ball((x, y, side * 0.235), (0.03, 0.022, 0.022), "petal_center")
            b.ball((x + 0.02, y, side * 0.235), (0.014, 0.024, 0.024), "ink")
            b.ball((x, y + 0.025, side * 0.235), (0.018, 0.012, 0.024), "white")


def scarecrow(b):
    b.tube((0, 0, 0), (0, 1.5, 0), 0.035, "wood_dark", sides=8)
    b.tube((-0.6, 1.1, 0), (0.6, 1.1, 0), 0.03, "wood_dark", sides=8)
    b.soft_box((0, 0.92, 0), (0.4, 0.56, 0.24), "fabric_red", 0.05)
    b.box((0, 0.76, 0), (0.42, 0.06, 0.26), "wood_dark")
    for side in SIDES:
        b.tube((side * 0.15, 1.1, 0), (side * 0.5, 1.1, 0), 0.085, "fabric_red", end_radius=0.1, sides=10)
        for i in range(5):  # Straw sticks out of the sleeves and the shirt
            turn = math.tau * i / 5
            b.tube((side * 0.48, 1.1, 0), (side * 0.64, 1.1 + 0.07 * math.sin(turn), 0.07 * math.cos(turn)), 0.014, "straw", sides=5)
        for i in range(5):
            x = -0.16 + i * 0.08
            b.tube((x, 0.68, side * 0.06), (x * 1.2, 0.5, side * 0.09), 0.02, "straw", sides=5)
        for x in (-0.06, 0.06):
            b.ball((x, 1.42, side * 0.15), (0.022, 0.028, 0.015), "ink")
        b.box((0, 1.33, side * 0.15), (0.11, 0.015, 0.02), "ink", bevel=0)
    b.ball((0, 1.38, 0), (0.17, 0.18, 0.16), "cream", detail=2)
    b.tube((0, 1.5, 0), (0, 1.53, 0), 0.3, "straw", sides=16)
    b.tube((0, 1.52, 0), (0, 1.7, 0), 0.16, "straw", end_radius=0.1, sides=14)


def stained_glass(b):
    # Hangs on a wall that ends at the middle of its tile, like a painting.
    b._extrude(
        arch_outline(1.0, 1.42), (-0.01, 0.05), "stone_light", lambda p, d: (p[0], p[1] + 0.44, d)
    )


def arch_outline(width, height):
    radius = width / 2
    return [(-radius, 0), (radius, 0)] + [
        (radius * math.cos(turn), height - radius + radius * math.sin(turn))
        for turn in (math.pi * i / 10 for i in range(11))
    ]


def stained_glass_pane(b):
    b._extrude(
        arch_outline(0.8, 1.22), (0, 0.065), "book_blue", lambda p, d: (p[0], p[1] + 0.54, d)
    )
    colors = ("book_red", "book_yellow", "book_green", "water")
    for row in range(4):
        for column in range(3):
            b.box(
                ((column - 1) * 0.26, 0.65 + row * 0.2, 0.06), (0.22, 0.16, 0.03),
                colors[(row + column * 3) % 4], bevel=0,
            )  # fmt: skip
    b.tube((0, 1.48, 0.05), (0, 1.48, 0.08), 0.18, "book_yellow", sides=16)
    b.tube((0, 1.48, 0.05), (0, 1.48, 0.085), 0.09, "book_red", sides=12)


# What stands around in Brno. Rooms are seen from +Z and the streets from -Z,
# so what's outdoors looks the same from both sides.
def brno_clock(b):
    # The black clock on Freedom Square, which drops a marble at 11 o'clock
    b.lathe([(0, 0), (1.05, 0), (1.05, 0.14), (0.95, 0.16), (0, 0.17)], "paving_dark", sides=28)
    b.lathe(
        [(0, 0.16), (0.62, 0.16), (0.66, 0.5), (0.66, 1.9), (0.6, 2.5), (0.5, 2.95)]
        + [(0.34, 3.35), (0.17, 3.65), (0.1, 3.95), (0, 4.0)],
        "ink", sides=28,
    )  # fmt: skip
    for y, radius in ((1.95, 0.668), (2.5, 0.612), (2.95, 0.512)):
        b.tube((0, y, 0), (0, y + 0.05, 0), radius, "metal", sides=28)
    for i in range(4):  # The holes that the marble falls out of
        turn = math.tau * (i + 0.5) / 4
        x, z = math.sin(turn), math.cos(turn)
        b.tube((x * 0.5, 1.0, z * 0.5), (x * 0.68, 1.0, z * 0.68), 0.15, "metal", sides=14)
        b.tube((x * 0.5, 1.0, z * 0.5), (x * 0.69, 1.0, z * 0.69), 0.1, "metal_dark", sides=14)


def brno_clock_glow(b):
    for i in range(12):
        turn = math.tau * i / 12
        size = 0.05 if i % 3 == 0 else 0.03
        b.ball((math.sin(turn) * 0.63, 2.25, math.cos(turn) * 0.63), (size, size, size), "potion")


def parnas_fountain(b):
    # Rocks in a pool with a statue on top, on the Cabbage Market
    b.tube((0, 0, 0), (0, 0.42, 0), 1.9, "stone_light", sides=12)
    b.tube((0, 0.3, 0), (0, 0.43, 0), 1.68, "water", sides=12)
    for i in range(3):
        turn = math.tau * (i + 0.25) / 3
        x, z = math.sin(turn), math.cos(turn)
        b.ball((x * 0.72, 0.75, z * 0.72), (0.5, 0.72, 0.5), "stone")
        b.ball((x * 0.5, 1.25, z * 0.5), (0.42, 0.5, 0.42), "stone_light")
        b.ball((x * 1.05, 0.52, z * 1.05), (0.26, 0.24, 0.26), "stone")
        # Water that runs down between the rocks
        turn += math.tau / 6
        x, z = math.sin(turn), math.cos(turn)
        b.tube((x * 0.3, 1.35, z * 0.3), (x * 0.95, 0.42, z * 0.95), 0.12, "water", end_radius=0.2, sides=8)
    b.ball((0, 1.55, 0), (0.45, 0.35, 0.45), "stone")
    b.tube((0, 1.75, 0), (0, 2.5, 0), 0.24, "stone_light", end_radius=0.13, sides=10)
    b.ball((0, 2.66, 0), (0.14, 0.17, 0.14), "stone_light", detail=2)
    b.tube((0.1, 2.35, 0), (0.42, 2.72, 0), 0.05, "stone_light", sides=8)
    b.ball((0.45, 2.8, 0), (0.1, 0.14, 0.1), "brass")


def market_stall(b):
    for x in (-0.85, 0.85):
        for z in (-0.42, 0.42):
            b.box((x, 0.95, z), (0.07, 1.9, 0.07), "wood_dark")
    b.box((0, 0.42, 0), (1.7, 0.75, 0.8), "wood")
    b.box((0, 0.8, 0), (1.8, 0.06, 0.9), "wood_dark")
    for i in range(8):  # A striped roof that slopes down on both sides
        x = -0.92 + (i + 0.5) * 0.23
        color = "white" if i % 2 else "red_cabbage"
        b.prism_flat([(x - 0.115, -0.01), (x + 0.115, -0.01), (x + 0.115, 0.01), (x - 0.115, 0.01)], (2.14, 2.16), color)
        for side in SIDES:
            b._extrude(
                [(0, 2.18), (0, 2.13), (0.62 * side, 1.83), (0.62 * side, 1.88)],
                (x - 0.115, x + 0.115), color, lambda p, d: (d, p[1], p[0]),
            )  # fmt: skip
            b.box((x, 1.79, 0.62 * side), (0.23, 0.14, 0.02), color, bevel=0)
    for i in range(5):
        for side in SIDES:
            color = "red_cabbage" if (i + (side > 0)) % 2 else "cabbage"
            x = -0.66 + i * 0.33
            b.ball((x, 0.95, side * 0.2), (0.15, 0.14, 0.15), color)
            b.ball((x, 0.92, side * 0.2), (0.165, 0.09, 0.165), "purple" if color == "red_cabbage" else "leaf_light")


def tram(b):
    # Hovers a bit over the rails
    lift = 0.12
    b.box((0, lift + 0.55, 0), (6, 0.8, 1.5), "fabric_red", bevel=0.08)
    b.box((0, lift + 1.45, 0), (5.9, 1.1, 1.42), "cream", bevel=0.06)
    b.box((0, lift + 2.05, 0), (6, 0.2, 1.54), "fabric_red", bevel=0.05)
    b.box((0, lift + 2.2, 0), (5.2, 0.14, 1.1), "metal")
    b.box((0, lift + 0.93, 0), (6.04, 0.07, 1.54), "brass", bevel=0)
    for side in SIDES:
        for i in range(6):
            x = -2.4 + i * 0.96
            if i in (1, 4):  # Doors
                b.box((x, lift + 1.1, side * 0.74), (0.74, 1.7, 0.05), "metal_dark", bevel=0)
                for dx in (-0.18, 0.18):
                    b.box((x + dx, lift + 1.2, side * 0.755), (0.28, 1.3, 0.05), "water", bevel=0)
            else:
                b.box((x, lift + 1.45, side * 0.72), (0.78, 0.7, 0.05), "water", bevel=0)
        b.box((side * 2.95, lift + 1.45, 0), (0.06, 0.72, 1.14), "water", bevel=0)
        b.box((side * 3.0, lift + 0.6, 0), (0.12, 0.2, 1.2), "metal_dark")
        b.box((side * 2.97, lift + 1.95, 0), (0.08, 0.24, 0.7), "ink", bevel=0)
        for x in (-1.9, 1.9):
            for dx in (-0.35, 0.35):
                b.tube((x + dx, lift + 0.2, side * 0.42), (x + dx, lift + 0.2, side * 0.56), 0.2, "metal_dark", sides=14)
    # The pole that takes electricity from the wire
    b.tube((-0.3, lift + 2.25, 0), (0.35, lift + 2.6, 0), 0.03, "metal_dark", sides=6)
    b.tube((0.35, lift + 2.6, 0), (-0.2, lift + 2.95, 0), 0.03, "metal_dark", sides=6)
    b.box((-0.2, lift + 2.97, 0), (0.08, 0.04, 1), "metal_dark", bevel=0)


def tram_glow(b):
    lift = 0.12
    for side in SIDES:
        for i in (0, 2, 3, 5):
            b.box((-2.4 + i * 0.96, lift + 1.72, side * 0.735), (0.7, 0.08, 0.05), "lamp", bevel=0)
        for z in (-0.45, 0.45):
            b.ball((side * 3.0, lift + 0.78, z), (0.06, 0.09, 0.09), "lamp", detail=2)
        for i in range(5):  # Whatever keeps it in the air
            b.ball((-2.4 + i * 1.2, 0.12, side * 0.5), (0.14, 0.05, 0.1), "potion")


def tram_rails(b):
    for i in range(6):
        b.box((-1.67 + i * 0.667, 0.02, 0), (0.24, 0.04, 1.5), "wood_dark", bevel=0)
    for z in (-0.49, 0.49):
        b.box((0, 0.07, z), (4, 0.07, 0.08), "metal", bevel=0)


def cobbles(b):
    # Paving that's 4 wide
    b.box((0, 0.015, 0), (4, 0.03, 4), "paving_dark", bevel=0)
    for row in range(8):
        for i in range(8):
            x, z = -1.75 + i * 0.5, -1.75 + row * 0.5
            shade = "paving" if (i * 5 + row * 3) % 7 else "stone_light"
            b.box((x, 0.02, z), (0.44, 0.04, 0.44), shade, bevel=0)


def brno_dragon(b):
    # The stuffed crocodile in the Old Town Hall, on chains from a beam
    b.box((0, 1.9, 0.35), (3, 0.14, 0.16), "wood_dark")
    for x in (-1.4, 1.4):
        b.box((x, 1.9, 0.18), (0.12, 0.12, 0.36), "wood_dark")
    for x in (-0.6, 0.55):
        for i in range(7):
            b.ball((x, 1.81 - i * 0.075, 0.35), (0.022, 0.045, 0.022), "metal")
    y, z = 1.18, 0.35
    b.ball((0, y, z), (0.8, 0.2, 0.25), "scales", detail=2)
    b.ball((0, y - 0.05, z), (0.74, 0.17, 0.22), "straw", detail=2)
    b.tube((-0.55, y, z), (-1.35, y + 0.08, z), 0.17, "scales", end_radius=0.03, sides=10)
    b.ball((0.85, y + 0.03, z), (0.25, 0.14, 0.18), "scales", detail=2)
    b.box((1.15, y + 0.06, z), (0.52, 0.07, 0.2), "scales", bevel=0.02)
    b.box((1.13, y - 0.09, z), (0.48, 0.05, 0.18), "scales", bevel=0.02)
    for i in range(5):
        for side in SIDES:
            b.tube((0.97 + i * 0.09, y + 0.03, z + side * 0.085), (0.97 + i * 0.09, y - 0.04, z + side * 0.085),
                   0.022, "white", end_radius=0.003, sides=6)  # fmt: skip
    for side in SIDES:
        b.ball((0.9, y + 0.17, z + side * 0.1), (0.05, 0.05, 0.05), "petal_center", detail=2)
        b.ball((0.915, y + 0.18, z + side * 0.135), (0.022, 0.035, 0.022), "ink")
        for x in (-0.4, 0.45):
            b.tube((x, y - 0.05, z + side * 0.18), (x - 0.12, y - 0.24, z + side * 0.27), 0.065, "scales", sides=8)
            b.ball((x - 0.1, y - 0.26, z + side * 0.29), (0.1, 0.035, 0.06), "scales")
    for i in range(12):
        x = -1.2 + i * 0.16
        top = y + (0.19 if x > -0.5 else 0.13)
        b.tube((x, top - 0.05, z), (x - 0.03, top + 0.07, z), 0.05, "leaf", end_radius=0.005, sides=4)


def brno_wheel(b):
    # The wheel in the Old Town Hall, which leans on the wall
    middle, radius = 0.85, 0.72
    for i in range(20):
        a, c = math.tau * i / 20, math.tau * (i + 1) / 20
        b.tube((radius * math.cos(a), middle + radius * math.sin(a), 0.2),
               (radius * math.cos(c), middle + radius * math.sin(c), 0.2), 0.085, "wood", sides=8)  # fmt: skip
    for i in range(10):
        a = math.tau * i / 10
        b.tube((0, middle, 0.2), (radius * math.cos(a), middle + radius * math.sin(a), 0.2), 0.035, "wood_dark", sides=8)
    b.tube((0, middle, 0.02), (0, middle, 0.4), 0.15, "wood_dark", sides=14)
    b.tube((0, middle, 0.36), (0, middle, 0.44), 0.07, "metal", sides=10)
    for x in (-0.4, 0.4):
        b.box((x, 0.07, 0.2), (0.16, 0.14, 0.36), "wood_dark")


def cauldron(b):
    for i in range(3):
        turn = math.tau * i / 3
        b.tube((math.sin(turn) * 0.3, 0.3, math.cos(turn) * 0.3), (math.sin(turn) * 0.42, 0.02, math.cos(turn) * 0.42),
               0.05, "metal_dark", sides=8)  # fmt: skip
        b.tube((math.sin(turn + 1) * 0.28, 0.05, math.cos(turn + 1) * 0.28),
               (math.sin(turn + 4) * 0.28, 0.07, math.cos(turn + 4) * 0.28), 0.05, "wood", sides=8)  # fmt: skip
    b.tube((0, 0, 0), (0, 0.02, 0), 0.46, "stone", sides=16)
    b.lathe(
        [(0, 0.16), (0.26, 0.19), (0.45, 0.38), (0.48, 0.55), (0.4, 0.74), (0.46, 0.8), (0.46, 0.84), (0.39, 0.85), (0, 0.8)],
        "ink", sides=20,
    )  # fmt: skip


def cauldron_idle(b):
    # What puzzles replace: the juice, its bubbles and the ladle
    b.tube((0.1, 0.8, 0.05), (0.4, 1.35, -0.12), 0.025, "wood", sides=8)
    b.tube((0, 0.78, 0), (0, 0.84, 0), 0.38, "red_cabbage", sides=20)
    for x, z, size in ((-0.15, 0.1, 0.08), (0.1, -0.17, 0.06), (-0.05, -0.12, 0.05), (0.2, 0.14, 0.07), (-0.24, -0.08, 0.04)):
        b.ball((x, 0.85, z), (size, size * 0.8, size), "purple", detail=2)


def cauldron_glow(b):
    for i in range(3):
        turn = math.tau * (i + 0.5) / 3
        b.tube((math.sin(turn) * 0.1, 0.08, math.cos(turn) * 0.1), (math.sin(turn) * 0.12, 0.26, math.cos(turn) * 0.12),
               0.08, "carrot", end_radius=0.01, sides=6)  # fmt: skip


POTION_COLORS = ("petal", "potion", "purple", "book_yellow", "book_blue", "carrot")


def potion_shelf(b):
    b.box((0, 0.9, -0.15), (0.96, 1.8, 0.05), "wood_dark", bevel=0)
    for x in (-0.46, 0.46):
        b.box((x, 0.9, 0), (0.06, 1.8, 0.34), "wood")
    for y in (0.05, 0.48, 0.92, 1.36, 1.78):
        b.box((0, y, 0), (0.94, 0.05, 0.34), "wood")
    for row in range(4):
        for i in range(4):
            x, y = -0.32 + i * 0.213, (0.075, 0.505, 0.945, 1.385)[row]
            color = POTION_COLORS[(row * 5 + i * 2 + row // 2) % 6]
            if (row + i) % 3:
                b.ball((x, y + 0.09, 0.02), (0.08, 0.085, 0.08), color, detail=2)
                b.tube((x, y + 0.15, 0.02), (x, y + 0.24, 0.02), 0.027, color, sides=8)
                b.tube((x, y + 0.23, 0.02), (x, y + 0.28, 0.02), 0.032, "wood", sides=8)
            else:
                b.tube((x, y, 0.02), (x, y + 0.2, 0.02), 0.06, color, sides=10)
                b.tube((x, y + 0.2, 0.02), (x, y + 0.26, 0.02), 0.045, "wood", sides=8)


FLOATING_CANDLES = ((-0.75, 2.0, 0.1), (-0.35, 2.35, -0.15), (0.05, 2.05, 0.2), (0.4, 2.45, 0), (0.8, 2.15, -0.1))


def floating_candles(b):
    for x, y, z in FLOATING_CANDLES:
        candle(b, x, y, z, 0.26)


def floating_candles_glow(b):
    for x, y, z in FLOATING_CANDLES:
        flame(b, x, y + 0.26, z)


def broomstick(b):
    # Hovers and waits for somebody to fly it
    b.tube((-0.45, 0.72, 0), (0.95, 0.86, 0), 0.03, "wood", sides=8)
    b.tube((-0.42, 0.723, 0), (-0.55, 0.71, 0), 0.055, "fabric_red", sides=10)
    b.tube((-0.52, 0.713, 0), (-0.78, 0.69, 0), 0.06, "straw", end_radius=0.17, sides=10)
    b.tube((-0.78, 0.69, 0), (-1.1, 0.66, 0), 0.17, "straw", end_radius=0.05, sides=10)


def owl(b):
    b.tube((0, 0, 0), (0, 0.05, 0), 0.22, "wood_dark", sides=14)
    b.tube((0, 0.04, 0), (0, 1.0, 0), 0.035, "wood", sides=8)
    b.tube((-0.28, 1.0, 0), (0.28, 1.0, 0), 0.035, "wood", sides=8)
    b.ball((0, 1.24, 0), (0.17, 0.23, 0.16), "wool", detail=2)
    b.ball((0, 1.5, 0), (0.17, 0.15, 0.15), "wool", detail=2)
    for side in SIDES:
        b.ball((side * 0.16, 1.22, 0), (0.05, 0.2, 0.12), "stone_light", detail=2)
        b.tube((side * 0.1, 1.6, 0), (side * 0.15, 1.72, 0), 0.05, "stone_light", end_radius=0.005, sides=6)
        for x in (-0.07, 0.07):  # A face on both sides, see SIDES
            b.ball((x, 1.52, side * 0.13), (0.062, 0.062, 0.03), "petal_center", detail=2)
            b.ball((x, 1.52, side * 0.155), (0.03, 0.03, 0.02), "ink", detail=2)
        b.tube((0, 1.48, side * 0.14), (0, 1.43, side * 0.19), 0.025, "carrot", end_radius=0.005, sides=6)


def linden(b):
    # A wide round crown. Trees stay lower than 4, see object_height.
    b.tube((0, 0, 0), (0, 0.5, 0), 0.2, "wood_dark", end_radius=0.14, sides=10)
    b.tube((0, 0.45, 0), (0, 1.7, 0), 0.14, "wood_dark", end_radius=0.09, sides=10)
    for turn in (0.4, 2.5, 4.6):  # Roots and branches
        x, z = math.cos(turn), math.sin(turn)
        b.tube((x * 0.3, 0.06, z * 0.3), (x * 0.06, 0.3, z * 0.06), 0.08, "wood_dark", sides=6)
        b.tube((0, 1.0, 0), (x * 0.5, 1.7, z * 0.5), 0.06, "wood_dark", sides=6)
    b.clump((0, 2.35, 0), (0.92, 0.95, 0.92), "linden", 1)
    for i in range(7):
        turn = i * 2.4
        height = (1.75, 2.0, 1.7, 2.35, 2.1, 1.85, 2.5)[i]
        b.clump(
            (math.cos(turn) * 0.62, height, math.sin(turn) * 0.62),
            (0.52, 0.45, 0.52), "linden" if i % 2 else "linden_light", i + 2,
        )  # fmt: skip
    b.clump((0.1, 3.05, 0.05), (0.58, 0.5, 0.58), "linden_light", 9)
    b.clump((-0.3, 2.85, -0.3), (0.45, 0.4, 0.45), "linden_light", 11)


def birch(b):
    # A slim white trunk with dark marks
    points = [(0, 0, 0), (0, 0.9, 0), (-0.02, 1.8, 0), (0.03, 2.9, 0.02)]
    for i, (start, end) in enumerate(zip(points, points[1:])):
        b.tube(start, end, 0.12 - i * 0.03, "birch_bark", end_radius=0.09 - i * 0.03, sides=10)
    for i in range(9):
        turn, y = i * 2.4, 0.18 + i * 0.14
        reach = 0.108 - y * 0.03
        b.ball(
            (math.cos(turn) * reach, y, math.sin(turn) * reach),
            (0.045, 0.02, 0.045), "ink",
        )  # fmt: skip
    for i in range(9):
        turn, y = i * 2.4, 1.6 + i * 0.2
        reach = (0.32, 0.42, 0.46, 0.44, 0.4, 0.34, 0.27, 0.18, 0.04)[i]
        size = 0.42 - i * 0.018
        b.tube((0, y - 0.3, 0), (math.cos(turn) * reach, y, math.sin(turn) * reach), 0.025, "birch_bark", sides=5)
        b.clump(
            (math.cos(turn) * reach, y, math.sin(turn) * reach),
            (size, size * 1.05, size), "birch_leaf_light" if i % 3 == 0 else "birch_leaf", i,
        )  # fmt: skip


def spruce(b):
    b.tube((0, 0, 0), (0, 0.8, 0), 0.15, "wood_dark", end_radius=0.12, sides=10)
    # Layers of branches, whose tips hang down
    layers = 7
    for i in range(layers):
        low, reach = 0.42 + i * 0.45, 0.98 - i * 0.125
        part = bmesh.new()
        sides = 22
        outer = [
            part.verts.new((
                math.cos(math.tau * k / sides + i) * reach * (1 if k % 2 else 0.78),
                low + (0 if k % 2 else 0.09),
                math.sin(math.tau * k / sides + i) * reach * (1 if k % 2 else 0.78),
            ))
            for k in range(sides)
        ]  # fmt: skip
        top = part.verts.new((0, low + 0.75, 0))
        under = part.verts.new((0, low + 0.2, 0))
        for k in range(sides):
            j = (k + 1) % sides
            part.faces.new([outer[j], outer[k], top])
            part.faces.new([outer[k], outer[j], under])
        bmesh.ops.recalc_face_normals(part, faces=part.faces[:])
        b._add(part, "spruce_light" if i % 2 else "spruce", Matrix())


def tall_grass(b):
    # Blades that bend outwards. The engine lets them sway.
    for i in range(46):
        turn, reach = i * 2.4, 0.46 * math.sqrt((i + 0.5) / 46)
        x, z = math.cos(turn) * reach, math.sin(turn) * reach
        height = 0.4 + 0.32 * ((i * 7 % 11) / 10) * (1.2 - reach)
        lean = 0.1 + 0.12 * ((i * 5 % 7) / 6)
        dx, dz = math.cos(turn + i % 3 - 1) * lean, math.sin(turn + i % 3 - 1) * lean
        color = "blade_light" if i % 3 == 0 else "blade"
        middle = (x + dx * 0.35, height * 0.55, z + dz * 0.35)
        tip = (x + dx, height, z + dz)
        b.tube((x, 0.008, z), middle, 0.028, color, end_radius=0.023, sides=3)
        b.tube(middle, tip, 0.023, color, end_radius=0.002, sides=3)
    for i in range(5):  # Stalks with seeds
        turn = i * 2.4 + 1
        x, z = math.cos(turn) * 0.25, math.sin(turn) * 0.25
        top = 0.6 + 0.05 * (i % 3)
        b.tube((x, 0.01, z), (x * 1.3, top, z * 1.3), 0.009, "blade_dry", sides=4)
        b.ball((x * 1.32, top + 0.05, z * 1.32), (0.02, 0.06, 0.02), "blade_dry")


def sky_star(b):
    for i in range(0, 10, 2):
        points = [
            (math.sin(math.tau * k / 10) * r, 0.5 + math.cos(math.tau * k / 10) * r)
            for k, r in ((i - 1, 0.23), (i, 0.5), (i + 1, 0.23))
        ]
        b.prism_front([(0, 0.5), *points], (-0.1, 0.1), "petal_center")


def sky_star_glow(b):
    for i in range(3):
        turn = math.tau * i / 3
        b.ball((math.sin(turn) * 0.7, 0.5 + math.cos(turn) * 0.7, 0), (0.05, 0.05, 0.05), "lamp")


BRNO_PROPS = {
    part.__name__: part
    for part in (
        brno_clock, brno_clock_glow, parnas_fountain, market_stall, tram, tram_glow,
        tram_rails, cobbles, brno_dragon, brno_wheel, cauldron, cauldron_glow, cauldron_idle,
        potion_shelf, floating_candles, floating_candles_glow, broomstick, owl,
        sky_star, sky_star_glow, linden, birch, spruce, tall_grass,
    )
}  # fmt: skip


# Landmarks of Brno, with some magic
CATHEDRAL_TOWERS = (-2.7, 2.7)


def cathedral_spires(b):
    # Two slender spires with small ones around them, on towers that are 2 wide
    for x in CATHEDRAL_TOWERS:
        b.box((x, 0.08, -3), (2.2, 0.16, 2.2), "stone_light")
        b.tube((x, 0.1, -3), (x, 5.4, -3), 0.92, "tint", end_radius=0.03, sides=8)
        for dx in SIDES:
            for dz in SIDES:
                at = (x + dx * 0.9, -3 + dz * 0.9)
                b.tube((at[0], 0.1, at[1]), (at[0], 0.7, at[1]), 0.16, "stone_light", sides=6)
                b.tube((at[0], 0.7, at[1]), (at[0], 1.7, at[1]), 0.17, "tint", end_radius=0.02, sides=6)
        b.ball((x, 5.45, -3), (0.09, 0.09, 0.09), "brass")


def cathedral_openings(b, inset, color):
    """The tall openings at the top of the towers, where the sound comes out."""
    for x in CATHEDRAL_TOWERS:
        for dx in (-0.4, 0.4):
            outline = [(-0.24, 0), (0.24, 0), (0.24, 1.5), (0, 1.95), (-0.24, 1.5)]
            outline = [(px * (1 - inset), py + inset * (0.2 - 0.25 * py / 1.95)) for px, py in outline]
            out = 1.04 + inset * 0.1
            b.prism_front([(x + dx + px, py) for px, py in outline], (-3 - out, -3 + out), color)
            b._extrude(outline, (x - out, x + out), color, lambda p, d, dx=dx: (d, p[1], -3 + dx + p[0]))


def cathedral_belfry(b):
    cathedral_openings(b, 0, "stone_light")


def cathedral_louvers(b):
    cathedral_openings(b, 0.25, "tint")


CASTLE_CORNERS = [(x, z) for x in (-3.1, 3.1) for z in (-3.1, 3.1)]


def castle_towers(b):
    # A floor of the round towers on the corners
    for x, z in CASTLE_CORNERS:
        b.tube((x, 0, z), (x, 2, z), 1.05, "cream", sides=16)
        b.tube((x, 0, z), (x, 0.14, z), 1.12, "stone_light", sides=16)


def castle_glass(b):
    # A floor of windows, on the towers and between them
    for x, z in CASTLE_CORNERS:
        dx, dz = math.copysign(1, x), math.copysign(1, z)
        b.box((x, 1.05, z + dz * 1.03), (0.26, 0.8, 0.08), "tint", bevel=0)
        b.box((x + dx * 1.03, 1.05, z), (0.08, 0.8, 0.26), "tint", bevel=0)
    for side in ("back", "left", "right"):
        for x in (-1.2, 0, 1.2):
            arch(b, side, x, 0.5, (0.5, 1.0), (3.4, 3.56), "tint")


def castle_battlements(b):
    for turn in range(4):
        for i in range(5):
            along, out = -1.84 + i * 0.92, 3.42
            x, z = [(along, -out), (along, out), (-out, along), (out, along)][turn]
            size = (0.5, 0.6, 0.3) if turn < 2 else (0.3, 0.6, 0.5)
            b.box((x, 0.3, z), size, "cream", bevel=0)


def castle_tower_tops(b):
    for x, z in CASTLE_CORNERS:
        b.tube((x, 0, z), (x, 0.3, z), 1.1, "stone_light", end_radius=1.3, sides=16)


def castle_spires(b):
    for x, z in CASTLE_CORNERS:
        b.tube((x, 0.28, z), (x, 0.7, z), 1.45, "tint", end_radius=1.05, sides=16)
        b.tube((x, 0.7, z), (x, 3.1, z), 1.05, "tint", end_radius=0.03, sides=16)


def castle_spire_stars(b):
    for x, z in CASTLE_CORNERS:
        b.ball((x, 3.15, z), (0.14, 0.14, 0.14), "brass")


def castle_keep(b):
    # The tall tower in the middle, under its roof
    b.tube((0, 0, 0.6), (0, 4.6, 0.6), 1.35, "cream", sides=20)
    b.tube((0, 4.5, 0.6), (0, 4.9, 0.6), 1.4, "stone_light", end_radius=1.75, sides=20)
    b.tube((0, 4.9, 0.6), (0, 5.4, 0.6), 1.7, "cream", sides=20)
    # A turret that couldn't stay up without magic
    b.tube((1.55, 2.2, 0.1), (1.55, 2.9, 0.1), 0.05, "stone_light", end_radius=0.62, sides=12)
    b.tube((1.55, 2.9, 0.1), (1.55, 4.3, 0.1), 0.58, "cream", sides=12)


def castle_keep_roof(b):
    b.tube((0, 5.4, 0.6), (0, 5.9, 0.6), 2.0, "tint", end_radius=1.4, sides=20)
    b.tube((0, 5.9, 0.6), (0.15, 8.4, 0.6), 1.4, "tint", end_radius=0.35, sides=20)
    b.tube((0.15, 8.4, 0.6), (0.5, 9.5, 0.6), 0.35, "tint", end_radius=0.03, sides=20)
    b.tube((1.55, 4.3, 0.1), (1.55, 5.9, 0.1), 0.78, "tint", end_radius=0.03, sides=12)


def castle_keep_glass(b):
    for i in range(6):
        turn = math.tau * (i + 0.5) / 6
        for y in (1.2, 3.4):
            x, z = math.sin(turn) * 1.35, 0.6 + math.cos(turn) * 1.35
            b.ball((x, y, z), (0.2, 0.42, 0.2), "tint", detail=2)
    b.ball((1.6, 3.6, -0.45), (0.17, 0.32, 0.1), "tint", detail=2)


def old_town_tower(b):
    # A gallery with an onion dome and a lantern, on a tower that's 2.4 wide
    b.box((0, 0.1, 0), (3, 0.2, 3), "stone_light")
    for i in range(8):
        turn = math.tau * (i + 0.5) / 8
        b.box((math.sin(turn) * 1.36, 0.45, math.cos(turn) * 1.36), (0.1, 0.5, 0.1), "stone_light", bevel=0)
    for side in SIDES:
        b.box((0, 0.72, side * 1.4), (2.9, 0.1, 0.12), "stone_light", bevel=0)
        b.box((side * 1.4, 0.72, 0), (0.12, 0.1, 2.9), "stone_light", bevel=0)
    b.tube((0, 0.2, 0), (0, 1.7, 0), 1.0, "cream", sides=8)
    b.lathe(
        [(0, 1.68), (1.15, 1.7), (1.3, 1.95), (1.2, 2.3), (0.75, 2.75), (0.4, 3.0), (0, 3.02)],
        "copper", sides=16,
    )  # fmt: skip
    for i in range(6):
        turn = math.tau * i / 6
        b.tube((math.sin(turn) * 0.3, 2.95, math.cos(turn) * 0.3),
               (math.sin(turn) * 0.3, 3.6, math.cos(turn) * 0.3), 0.05, "cream", sides=6)  # fmt: skip
    b.lathe([(0, 3.58), (0.48, 3.6), (0.42, 3.85), (0.16, 4.2), (0.04, 5.0), (0, 5.02)], "copper", sides=16)
    b.ball((0, 5.05, 0), (0.1, 0.1, 0.1), "brass")


def old_town_clock(b):
    for side in SIDES:
        b.tube((0, 0, 0), (0, 0, side * 1.28), 0.75, "cream", sides=28)
        for i in range(12):
            turn = math.tau * i / 12
            at = (math.cos(turn) * 0.6, math.sin(turn) * 0.6)
            b.box((*at, side * 1.29), (0.07, 0.07, 0.03), "ink", bevel=0)
        # It shows 11 o'clock, when the bells ring noon in Brno.
        b.tube((0, 0, side * 1.3), (0, 0.52, side * 1.3), 0.03, "ink", sides=6)
        b.tube((0, 0, side * 1.31), (side * 0.18, 0.31, side * 1.31), 0.04, "ink", sides=6)


def old_town_portal(b):
    # Five pinnacles over the door. The middle one is crooked: they say that
    # its maker, Anton Pilgram, wasn't paid enough.
    for x, top in ((-1.15, 3.1), (-0.62, 3.5), (0.62, 3.5), (1.15, 3.1)):
        b.box((x, top / 2, -4.12), (0.2, top, 0.26), "stone_light")
        b.tube((x, top, -4.12), (x, top + 0.75, -4.12), 0.17, "stone_light", end_radius=0.02, sides=6)
        b.ball((x, top + 0.76, -4.12), (0.07, 0.07, 0.07), "stone")
    b.box((0, 2.42, -4.12), (2.4, 0.16, 0.3), "stone_light")
    points = [(0, 2.45), (0.02, 2.95), (0.2, 3.3), (0.1, 3.65), (-0.16, 3.95), (-0.1, 4.35), (0.12, 4.7)]
    for i, (start, end) in enumerate(zip(points, points[1:])):
        b.tube((*start, -4.14), (*end, -4.14), 0.19 - i * 0.028, "stone_light",
               end_radius=0.17 - i * 0.028, sides=8)  # fmt: skip
        b.ball((*end, -4.14), (0.21 - i * 0.03,) * 3, "stone_light")


def emblem_potion(b):
    b.ball((0, -0.08, -4.15), (0.24, 0.24, 0.06), "potion", detail=2)
    b.box((0, 0.2, -4.17), (0.13, 0.22, 0.05), "potion", bevel=0)
    b.box((0, 0.33, -4.17), (0.17, 0.08, 0.06), "wood", bevel=0)
    for x, y in ((-0.08, -0.06), (0.07, -0.14), (0.04, 0.03)):
        b.ball((x, y, -4.21), (0.04, 0.04, 0.02), "white")


BUILDING_PARTS = {
    "sign_potion": sign(emblem_potion),
    "floor_windows": window_frames(False),
    "floor_glass": window_glass(False),
    "ground_windows": window_frames(True),
    "ground_glass": window_glass(True),
    "sign_library": sign(emblem_book),
    "sign_workshop": sign(emblem_gear),
    "sign_school": sign(emblem_cap),
    "sign_town_hall": sign(emblem_clock),
    **{
        part.__name__: part
        for part in (
            flower_boxes, house_door, house_door_frame, roof_gable, roof_gable_wall,
            roof_gable_trim, roof_machines, roof_flag, pediment, room_door,
            room_window, room_window_glass,
            church_windows, church_glass, church_door, church_door_frame,
            church_roof, church_gable, church_belfry, church_spire,
            church_cross, monastery_arcade, monastery_windows, monastery_glass,
            monastery_roof, monastery_turret,
            cathedral_spires, cathedral_belfry, cathedral_louvers,
            castle_towers, castle_glass, castle_battlements, castle_tower_tops,
            castle_spires, castle_spire_stars, castle_keep, castle_keep_roof, castle_keep_glass,
            old_town_tower, old_town_clock, old_town_portal,
        )
    },
}  # fmt: skip


# A "_glow" model is the part of a prop that shines at night. The engine draws
# it in the same place as the prop. "globe_ball" is the part of the globe that
# turns, and "blackboard_drawing" is what sums replace on the blackboard.
MODELS = {
    "bench": bench,
    "street_light": street_light,
    "street_light_glow": street_light_glow,
    "trash_can": trash_can,
    "flower_pot": flower_pot,
    "fountain": fountain,
    "bookshelf": bookshelf,
    "lantern": lantern,
    "lantern_glow": lantern_glow,
    "desk": desk,
    "blackboard": blackboard,
    "blackboard_drawing": blackboard_drawing,
    "globe": globe,
    "globe_ball": globe_ball,
    "microscope": microscope,
    "balance": balance,
    "balance_idle": balance_idle,
    "molecules": molecules,
    "molecules_idle": molecules_idle,
    "rug": rug,
    "table": table,
    "chair": chair,
    "sofa": sofa,
    "plant": plant,
    "painting": painting,
    "workbench": workbench,
    "pew": pew,
    "altar": altar,
    "altar_glow": altar_glow,
    "candle_stand": candle_stand,
    "candle_stand_glow": candle_stand_glow,
    "lectern": lectern,
    "pea_plants": pea_plants,
    "pea_plants_idle": pea_plants_idle,
    "stained_glass": stained_glass,
    "seed_bed": seed_bed,
    "carrot_bed": carrot_bed,
    "cabbage_bed": cabbage_bed,
    "tomato_bed": tomato_bed,
    "flower_bed": flower_bed,
    "sunflowers": sunflowers,
    "hedge": hedge,
    "garden_arch": garden_arch,
    "garden_path": garden_path,
    "beehive": beehive,
    "scarecrow": scarecrow,
    "stained_glass_glow": stained_glass_pane,
    **BRNO_PROPS,
    **BUILDING_PARTS,
    **PUZZLE_PARTS,
    **BODY_PARTS,
    **CHALK_SIGNS,
}

# Models with a texture of their own
MAPPED = {"globe_ball"}


def main(names):
    unknown = [name for name in names if name not in MODELS]
    if unknown:
        sys.exit(f"Unknown models: {', '.join(unknown)}. Known: {', '.join(MODELS)}")
    write_palette(OUT / "palette.png")
    write_palette_surfaces(OUT / "palette_surface.png")
    for name in names or MODELS:
        builder = Builder()
        MODELS[name](builder)
        check(builder.export(name))


if __name__ == "__main__":
    main(sys.argv[1:])
