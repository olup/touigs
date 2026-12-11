"""Pack the Kenney panda GLB into geometry, a texture and 10 Hz poses for Jet."""
import bisect
import io
import json
import math
from pathlib import Path
import struct
import sys

from PIL import Image

UNITS = 256
FIXED = 4096
FPS = 10
ATLAS = 128
CLIPS = {
    "idle": ("idle", 2),
    "eat": ("eat", 1),
    "dance": ("dance", 1),
    "sleepy": ("idle", 3),
    "grumpy": ("gesture-negative", 4),
}


class Panda:
    def __init__(self, path):
        data = Path(path).read_bytes()
        json_size, = struct.unpack_from("<I", data, 12)
        self.doc = json.loads(data[20:20 + json_size])
        self.binary = data[28 + json_size:]
        self.nodes = self.doc["nodes"]

    def view(self, index):
        view = self.doc["bufferViews"][index]
        start = view.get("byteOffset", 0)
        return self.binary[start:start + view["byteLength"]]

    def read(self, index):
        accessor = self.doc["accessors"][index]
        count = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[accessor["type"]]
        kind = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}[accessor["componentType"]]
        fields = struct.Struct("<" + kind * count)
        view = self.doc["bufferViews"][accessor["bufferView"]]
        start = accessor.get("byteOffset", 0)
        stride = view.get("byteStride", fields.size)
        data = self.view(accessor["bufferView"])
        return [fields.unpack_from(data, start + i * stride) for i in range(accessor["count"])]

    def geometry(self):
        for node in self.nodes:
            if "mesh" not in node:
                continue
            primitive, = self.doc["meshes"][node["mesh"]]["primitives"]
            attributes = primitive["attributes"]
            positions = self.read(attributes["POSITION"])
            uv = self.read(attributes["TEXCOORD_0"])
            yield positions, uv, self.read(primitive["indices"])

    def poses(self, name):
        source, duration_scale = CLIPS[name]
        animation = next(a for a in self.doc["animations"] if a["name"] == source)
        tracks = {}
        for channel in animation["channels"]:
            target = channel["target"]
            sampler = animation["samplers"][channel["sampler"]]
            assert sampler.get("interpolation", "LINEAR") == "LINEAR"
            times = [value for value, in self.read(sampler["input"])]
            tracks[target["node"], target["path"]] = times, self.read(sampler["output"])

        seconds = max(times[-1] for times, _ in tracks.values())
        frame_count = math.ceil(round(seconds * duration_scale * FPS, 5))
        for frame in range(frame_count):
            time = frame / (duration_scale * FPS)
            matrices = {}
            def visit(index, parent):
                node = self.nodes[index]
                components = {}
                for prop, default in DEFAULTS.items():
                    track = tracks.get((index, prop))
                    components[prop] = sample(track, time, prop == "rotation") if track else node.get(prop, default)
                local = transform(**components)
                if node["name"] == "body":
                    local = multiply(local, posture(name, frame / frame_count))
                world = multiply(parent, local)
                if "mesh" in node:
                    matrices[index] = world
                for child in node.get("children", ()):
                    visit(child, world)

            for root in self.doc["scenes"][self.doc.get("scene", 0)]["nodes"]:
                visit(root, IDENTITY)
            yield [matrices[index] for index in sorted(matrices)]


DEFAULTS = {"translation": (0, 0, 0), "rotation": (0, 0, 0, 1), "scale": (1, 1, 1)}
IDENTITY = ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))


def sample(track, time, rotation):
    times, values = track
    past = bisect.bisect_right(times, time)
    if past == 0:
        return values[0]
    if past == len(times):
        return values[-1]
    a, b = values[past - 1:past + 1]
    t = (time - times[past - 1]) / (times[past] - times[past - 1])
    if not rotation:
        return tuple((1 - t) * x + t * y for x, y in zip(a, b))
    dot = sum(x * y for x, y in zip(a, b))
    if dot < 0:
        b = tuple(-x for x in b)
        dot = -dot
    if dot < 0.9995:
        theta = math.acos(dot)
        first = math.sin((1 - t) * theta) / math.sin(theta)
        second = math.sin(t * theta) / math.sin(theta)
    else:
        first, second = 1 - t, t
    quaternion = tuple(first * x + second * y for x, y in zip(a, b))
    length = math.hypot(*quaternion)
    return tuple(value / length for value in quaternion)


def transform(translation, rotation, scale):
    x, y, z, w = rotation
    basis = (
        (1 - 2 * (y*y + z*z), 2 * (x*y - z*w), 2 * (x*z + y*w)),
        (2 * (x*y + z*w), 1 - 2 * (x*x + z*z), 2 * (y*z - x*w)),
        (2 * (x*z - y*w), 2 * (y*z + x*w), 1 - 2 * (x*x + y*y)),
    )
    return tuple(tuple(value * amount for value, amount in zip(row, scale)) + (offset,)
                 for row, offset in zip(basis, translation)) + (IDENTITY[3],)


def multiply(a, b):
    return tuple(tuple(sum(x * y for x, y in zip(row, column)) for column in zip(*b))
                 for row in a)


def posture(name, phase):
    if name == "sleepy":
        # A long nod, followed by a shorter lift back to the resting pose.
        droop = math.sin(math.pi * phase) ** 4
        x = math.radians(7 + 18 * droop) / 2
        return transform((0, -0.04 - 0.045 * droop, 0), (math.sin(x), 0, 0, math.cos(x)), (1, 1, 1))
    if name == "grumpy":
        y = math.radians(8) / 2
        return transform((0, -0.025, 0), (0, math.sin(y), 0, math.cos(y)), (1, 1, 1))
    return IDENTITY


def rows(values, width):
    for i in range(0, len(values), width):
        yield ", ".join(str(value) for value in values[i:i + width]) + ","


def pack(panda, output):
    print("namespace asset {", file=output)
    print(f"constexpr int units = {UNITS}, fixed = {FIXED}, fps = {FPS}, atlas = {ATLAS};", file=output)
    vertices, triangles, ends = [], [], []
    for positions, uv, indices in panda.geometry():
        base = len(vertices)
        for position, coords in zip(positions, uv):
            vertices.append([round(x * UNITS) for x in position] + [round(x * FIXED) for x in coords])
        for start in range(0, len(indices), 3):
            triangles.append([base + index for index, in indices[start:start + 3]])
        ends.append(len(vertices))

    for name, array in (("vertices", vertices), ("triangles", triangles)):
        print(f"constexpr int16_t {name}[][{len(array[0])}] = {{", file=output)
        for row in array:
            print("    {" + ", ".join(map(str, row)) + "},", file=output)
        print("};", file=output)
    print(f"constexpr int ends[] = {{{', '.join(map(str, ends))}}};", file=output)

    for name in CLIPS:
        print(f"constexpr int16_t {name}[][{len(ends)}][12] = {{", file=output)
        for pose in panda.poses(name):
            print("    {", file=output)
            for matrix in pose:
                values = [round(x * FIXED) for row in matrix[:3] for x in row]
                assert all(-32768 <= x <= 32767 for x in values)
                print("        {" + ", ".join(map(str, values)) + "},", file=output)
            print("    },", file=output)
        print("};", file=output)

    image = panda.doc["images"][0]
    with Image.open(io.BytesIO(panda.view(image["bufferView"]))) as atlas:
        bitmap = atlas.convert("RGB").resize((ATLAS, ATLAS), Image.Resampling.NEAREST)
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) for r, g, b in bitmap.getdata()]
    print("inline uint16_t pixels[] = {", file=output)
    print("\n".join(rows(colors, 16)), file=output)
    print("};\n} // namespace asset", file=output)


if __name__ == "__main__":
    with Path(sys.argv[2]).open("w") as output:
        pack(Panda(sys.argv[1]), output)
