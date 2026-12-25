"""Builds the prop models in assets/models with Blender's Python package.

Only needed when changing a model, since the built files are committed. bpy
needs the Python version it was built for (3.13 for bpy 5.1-5.3):

    python3.13 -m venv ~/.venvs/bpy && ~/.venvs/bpy/bin/pip install bpy
    ~/.venvs/bpy/bin/python scripts/models/build.py             # every model
    ~/.venvs/bpy/bin/python scripts/models/build.py bench       # just one

Models are written in the engine's coordinates: Y is up, one unit is one tile
and the ground is at y = 0. All of them share the colors in palette.png. A new
prop also has to be listed in catedu/resources/resources.cpp and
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
    "lamp": 0xFFFBD6FF,
}
CELLS = 8  # The palette is a grid of CELLS x CELLS colors...
CELL_PX = 8  # ...each a square this wide, so filtering doesn't mix them.

# Turns the engine's Y-up axes into Blender's Z-up ones. The exporter undoes it.
TO_BLENDER = Matrix(((1, 0, 0), (0, 0, -1), (0, 1, 0))).to_4x4()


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

    def _add(self, part, color, matrix):
        cell = list(PALETTE).index(color)
        u = (cell % CELLS + 0.5) / CELLS
        v = 1 - (cell // CELLS + 0.5) / CELLS  # Blender's v points up.
        part.transform(matrix)
        verts = {vert: self.bm.verts.new(vert.co) for vert in part.verts}
        for face in part.faces:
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
        texture.image = bpy.data.images.load(str(OUT / "palette.png"))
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
            export_keep_originals=True,  # Refer to palette.png, don't copy it.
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
    require(gltf["images"][0].get("uri") == "palette.png", "must use palette.png")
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
    require(abs(low[1]) < 0.001, f"doesn't rest on the ground: y starts at {low[1]}")
    print(f"{path.stem}: {len(indices) // 3} triangles, from {low} to {high}")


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
    b.tube((0.4, 1.23, 0), (0.4, 1.31, 0), 0.075, "lamp", end_radius=0.085)


MODELS = {"bench": bench, "street_light": street_light}


def main(names):
    unknown = [name for name in names if name not in MODELS]
    if unknown:
        sys.exit(f"Unknown models: {', '.join(unknown)}. Known: {', '.join(MODELS)}")
    write_palette(OUT / "palette.png")
    for name in names or MODELS:
        builder = Builder()
        MODELS[name](builder)
        check(builder.export(name))


if __name__ == "__main__":
    main(sys.argv[1:])
