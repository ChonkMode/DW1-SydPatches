"""Bake the four KARRING profiles and three finishes from the local US disc."""
from math import floor, ceil, hypot
from pathlib import Path
from struct import unpack_from, pack

game = Path("work/DIGIMON")
mesh = (game / "ETCDAT/KARRING.TMD").read_bytes()
rink = (game / "MAP/MAP10/FRZL17.MAP").read_bytes()
assert unpack_from("<3I", mesh) == (0x41, 0, 12)
camera, _, tim = unpack_from("<3I", rink)
_, eye_y, eye_z, _, target_y, target_z = unpack_from("<6i", rink, camera)
dy, dz = target_y - eye_y, target_z - eye_z
sine, cosine = dy / hypot(dy, dz), dz / hypot(dy, dz)
assert unpack_from("<II", rink, tim) == (0x10, 8)
assert unpack_from("<4H", rink, tim+12) == (0, 486, 16, 16)
assert unpack_from("<4H", rink, tim+536) == (640, 0, 64, 88)

# One shared indexed silhouette per weight. Model order is neutral, red,
# blue. KAR row order is blue, red, neutral. Positions are in model units.
width, height, samples = 48, 12, 4
w, h = width * samples, height * samples


def project(index):
    verts, count, _, _, faces, num_faces, scale = unpack_from("<7I", mesh, 12+28*index)
    assert scale == 0
    points = []
    for i in range(count):
        x, y, z = unpack_from("<3h", mesh, 12+verts+i*8)
        # Reflect through y=0 BEFORE projecting. At a grazing angle the
        # underside hides most of the handle and the upper bevel.
        points.append(((x+120)*w/240, (-y*cosine-z*sine)*h/120, -y*sine+z*cosine))
    offset = faces+12
    for _ in range(num_faces):
        _, words, _, op = unpack_from("<4B", mesh, offset)
        assert op in (0x34, 0x38, 0x3c)
        n = 3 if op == 0x34 else 4
        corners = []
        uv = offset + 4
        for i in range(n):
            vertex = unpack_from("<H", mesh, uv+4*(words-n+i)+2)[0]
            corners.append((*points[vertex], *mesh[uv+4*i:uv+4*i+2]))
        clut = unpack_from("<H", mesh, uv+2)[0]-0x7980 if op != 0x38 else -1
        assert -1 <= clut <= 6
        yield corners[:3], clut
        if n == 4:
            yield corners[1:], clut
        offset += (1+words)*4


def render(index):
    # Shade the mirrored underside from the actual stone texture, resolving
    # the nearest triangle at each subpixel, including the deployed spikes.
    depth = [float("inf")] * (w*h)
    pixels = [None] * (w*h)
    for (a, b, c), clut in project(index):
        bx, by = b[0]-a[0], b[1]-a[1]
        cx, cy = c[0]-a[0], c[1]-a[1]
        det = bx*cy-by*cx
        if abs(det) < 1e-6:
            continue
        def bounds(axis, limit):
            vals = [p[axis] for p in (a, b, c)]
            return range(max(0, floor(min(vals))), min(limit, ceil(max(vals))))
        for j in bounds(1, h):
            for i in bounds(0, w):
                x, y = i+0.5-a[0], j+0.5-a[1]
                u, v = (x*cy-y*cx)/det, (y*bx-x*by)/det
                if min(u, v, 1-u-v) < -1e-6:
                    continue
                def at(k):
                    return a[k]*(1-u-v) + b[k]*u + c[k]*v
                p = j*w+i
                if depth[p] <= at(2):
                    continue
                tone = 24
                if clut >= 0:
                    tx, ty = round(at(3)), round(at(4))
                    assert 0 <= tx < 256 and 0 <= ty < 88
                    texel = rink[tim+544+128*ty+tx//2] >> (4*(tx%2)) & 15
                    color = unpack_from("<H", rink, tim+20+32*clut+2*texel)[0]
                    tone = sum((color >> shift) & 31 for shift in (0,5,10))/3
                depth[p] = at(2)
                pixels[p] = (tone, clut >= 3)
    return pixels


def bake(shape):
    models = [render(shape*3+i) for i in range(3)]
    # The team meshes must share geometry before they can share a UV cell.
    for neutral, red, blue in zip(*models):
        assert (neutral is None) == (red is None) == (blue is None)
    out = []
    for row in range(height):
        for col in range(width):
            strength = tint = 0
            for j in range(row*samples, (row+1)*samples):
                for i in range(col*samples, (col+1)*samples):
                    hit = models[2][j*w+i]
                    if hit is None:
                        continue
                    tone, colored = hit
                    # Fade through cloudy ice. The lower bevel is darker
                    # than the granite rim. A little cap color scatters into it.
                    y = (j+0.5)/h
                    strength += (1.3-tone/38) * min(1, (1-y)*1.65)**1.55
                    tint += colored or (y > .53 and abs(i-w/2) < w*.17)
            level = min(7, round(7*strength/(samples*samples)))
            out.append(level + (8 if level and tint >= samples*samples/2 else 0))
    assert any(out)
    return out


# ABR 2 subtracts this small color difference from the live ice, retaining
# the scoring rings and grain. No framebuffer copy or baked background.
atlas = bytearray()
for tint in [(1, .73, .20), (.20, .84, 1), (.87, .91, 1)]:
    for i in range(16):
        color = tint if i >= 8 else (1, .87, .72)
        rgb = sum(round(c*(i%8)*2) << (5*k) for k,c in enumerate(color))
        atlas.extend(pack("<H", 0x8000 | rgb if rgb else 0))
shapes = [bake(i) for i in range(4)]
for y in range(height):
    for shape in shapes:
        for x in range(y*width, (y+1)*width, 2):
            atlas.append(shape[x] | (shape[x+1] << 4))
assert len(atlas) == 48*13*2
Path("compiled/curling-reflections.bin").write_bytes(atlas)
