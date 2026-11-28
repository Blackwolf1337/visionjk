#!/usr/bin/env python3
"""Makes the lights of issue #21 (cgame/toys/cg_campfire.c) into assets/japlus_client/models/vision/toys/<name>/, each
model facing +x with +z up, turned and painted here without a modelling program:

  campfire/campfire.md3        a ring of eleven stones round five logs leaning into a cone, 40 units across, the
                               logs charred where they meet over the fire. The origin is the middle of the ground,
                               the fire itself is drawn by the cgame. stone.png, wood.png and their normal maps.
  lantern/lantern.md3          a camping lantern, 15 units tall: painted base and hood, a wire bail, the glass
                               between them lit from inside (LANTERN_LIGHT is the middle of the glass). The origin is
                               the middle of its foot. metal.png, metal_n.png, glass.png.
  candle/candle.md3            a wax candle on a brass dish with a finger ring, its top molten and uneven, the wick
                               ending at CANDLE_WICK (where the flame goes). The origin is the middle under the dish.
                               wax.png, dish.png and their normal maps.
  skylantern/skylantern.md3    a paper sky lantern, 18 tall, 12 across at the top and 9 at its open bottom, with the
                               wire ring and the cross of the fuel cell. The origin is the middle of the opening.
                               paper.png (lit from inside, so it is the colour it is drawn in), wire.png.
  glowstick/glowstick.md3      a glow stick of 6 units along x with an eyelet at +x, the origin its middle. glow.png
                               is white, the game tints it (rgbGen entity), cap.png the plastic of the eyelet.

Their shaders are in assets/japlus_client/shaders/vision_toys.shader.

usage: tools/toys/props.py
"""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "boombox"))
sys.path.insert(0, HERE)
from build import Surface, cross, norm, sub, write_md3  # noqa: E402
from rccar import blur, normal_map, periodic_noise, to_image  # noqa: E402

OUT = os.path.join(HERE, "..", "..", "assets", "japlus_client", "models", "vision", "toys")
SHADERS = "models/vision/toys/"

LANTERN_LIGHT = (0.0, 0.0, 6.75)		# the middle of the glass, where cg_campfire.c puts its light
CANDLE_WICK = (0.12, 0.0, 6.62)			# the end of the wick, where the flame sprite goes


# ---------------------------------------------------------------------------------------------------------------
# geometry
# ---------------------------------------------------------------------------------------------------------------

def add(a, b):
	return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def scale(a, s):
	return (a[0] * s, a[1] * s, a[2] * s)


def grid(surface, points, uvs):
	"""A band of quads over rows of points whose last column repeats the first, smooth. The normals come from the
	points: cross(along a row, from row to row), so the rows must go round counter clockwise seen from where the
	next row lies on the left (a lathe profile from the bottom up on the outside). A row of one point (a pole)
	takes the normals of the row next to it."""
	rows, cols = len(points), len(points[0])
	normals = []
	for i in range(rows):
		row = []
		for j in range(cols):
			jl = j - 1 if j > 0 else cols - 2
			jr = j + 1 if j < cols - 1 else 1
			across = sub(points[i][jr], points[i][jl])
			up = sub(points[min(i + 1, rows - 1)][j], points[max(i - 1, 0)][j])
			n = cross(across, up)
			row.append(n)
		normals.append(row)
	for i in range(rows):
		for j in range(cols):
			n = normals[i][j]
			if n[0] * n[0] + n[1] * n[1] + n[2] * n[2] < 1e-10:
				k = i + 1 if i + 1 < rows else i - 1
				total = (0.0, 0.0, 0.0)
				for m in normals[k]:
					total = add(total, norm(m))
				normals[i][j] = total
	surface.smooth([[(points[i][j], norm(normals[i][j]), uvs[i][j]) for j in range(cols)] for i in range(rows)])


def lathe(surface, segments, sides, u=(0.0, 1.0), v=(1.0, 0.0), place=None, shape=None, phase=math.pi):
	"""Turns a profile of (r, z) round z. The profile goes along the outside with the solid on its right: up the
	outside, inwards over a top, down an inner wall. Each segment is smooth, between them the edge is hard (a segment
	starts where the last one ended). v runs along the profile by its length; the seam lies at phase (the back of a
	model facing +x). shape(angle, r, z) gives (r, z) moved; place(p) puts the point into the model."""
	lengths = []
	for seg in segments:
		lengths.append([0.0] + [math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(seg, seg[1:])])
	total = sum(sum(ls) for ls in lengths)
	done = 0.0
	for seg, ls in zip(segments, lengths):
		points, uvs = [], []
		for (r, z), step in zip(seg, ls):
			done += step
			row, row_uv = [], []
			for k in range(sides + 1):
				a = phase + 2.0 * math.pi * k / sides
				rr, zz = shape(a, r, z) if shape else (r, z)
				p = (rr * math.cos(a), rr * math.sin(a), zz)
				row.append(place(p) if place else p)
				row_uv.append((u[0] + (u[1] - u[0]) * k / sides, v[0] + (v[1] - v[0]) * done / total))
			points.append(row)
			uvs.append(row_uv)
		grid(surface, points, uvs)


def frame(tangent, ref):
	"""two axes across a tangent, n1 x n2 = tangent"""
	n1 = cross(tangent, ref)
	if n1[0] * n1[0] + n1[1] * n1[1] + n1[2] * n1[2] < 1e-8:
		n1 = cross(tangent, (ref[1], ref[2], ref[0]))
	n1 = norm(n1)
	return n1, cross(tangent, n1)


def tube(surface, path, radius, sides, ref, u=(0.0, 1.0), v=(0.0, 1.0), closed=False, caps=False, cap_uv=None):
	"""A tube round a path of points. radius is a number or radius(t, angle) with t 0 to 1 along the path. The axes
	across it are taken against ref, which must never lie along the path (the normal of the plane of a ring)."""
	count = len(path)
	rows, uvs, frames = [], [], []
	for i, p in enumerate(path):
		if closed:
			ahead, behind = path[(i + 1) % count], path[(i - 1) % count]
		else:
			ahead, behind = path[min(i + 1, count - 1)], path[max(i - 1, 0)]
		t = norm(sub(ahead, behind))
		n1, n2 = frame(t, ref)
		frames.append(t)
		row, row_uv = [], []
		f = i / (count - 1) if not closed else i / count
		for k in range(sides + 1):
			a = 2.0 * math.pi * k / sides
			r = radius(f, a) if callable(radius) else radius
			d = add(scale(n1, math.cos(a)), scale(n2, math.sin(a)))
			row.append(add(p, scale(d, r)))
			row_uv.append((u[0] + (u[1] - u[0]) * k / sides, v[0] + (v[1] - v[0]) * f))
		rows.append(row)
		uvs.append(row_uv)
	if closed:
		rows.append(rows[0])
		uvs.append([(c[0], v[1]) for c in uvs[0]])
	grid(surface, rows, uvs)
	if caps:
		for end, sign in ((0, -1.0), (count - 1, 1.0)):
			ring = rows[end][:sides]
			t = frames[end]
			if cap_uv:
				cu, cv, cr = cap_uv[0 if end == 0 else 1]
				fit = [(cu + cr * math.cos(2.0 * math.pi * k / sides), cv + cr * math.sin(2.0 * math.pi * k / sides)) for k in range(sides)]
			else:
				fit = uvs[end][:sides]
			surface.poly(ring, scale(t, sign), fit)


def circle(centre, radius, a_axis, b_axis, count, start=0.0, end=2.0 * math.pi, closed=True):
	"""points round a circle (or an arc from start to end) in the plane of two axes"""
	n = count if closed else count + 1
	out = []
	for k in range(n):
		a = start + (end - start) * k / count
		out.append(add(centre, add(scale(a_axis, radius * math.cos(a)), scale(b_axis, radius * math.sin(a)))))
	return out


def lump(seed, octaves=3):
	"""a smooth random function of a direction, about -1 to 1: the shape of a stone"""
	rng = np.random.default_rng(seed)
	waves = [(norm(tuple(rng.normal(size=3))), rng.random() * 6.3, 1.2 + k * 1.3, 0.6 ** k) for k in range(octaves) for _ in range(3)]
	total = sum(w[3] for w in waves)

	def at(d):
		return sum(amp * math.sin(freq * (d[0] * axis[0] + d[1] * axis[1] + d[2] * axis[2]) * 2.0 + ph)
			for axis, ph, freq, amp in waves) / total
	return at


# ---------------------------------------------------------------------------------------------------------------
# the models
# ---------------------------------------------------------------------------------------------------------------

def build_campfire():
	rng = np.random.default_rng(2101)
	stones = Surface("stones", SHADERS + "campfire/stone")
	count, ring = 11, 17.0
	for s in range(count):
		yaw = 2.0 * math.pi * (s + rng.uniform(-0.15, 0.15)) / count
		dist = ring + rng.uniform(-0.5, 0.5)
		at = dist * math.cos(yaw), dist * math.sin(yaw)
		# long along the ring, a little sunk into the ground
		half = (rng.uniform(2.5, 3.0), rng.uniform(4.2, 4.8), rng.uniform(1.7, 2.3))
		turn = yaw + rng.uniform(-0.25, 0.25)
		c, sn = math.cos(turn), math.sin(turn)
		shape = lump(3000 + s)
		lift = half[2] * rng.uniform(0.3, 0.45)
		du, dv = rng.random(), rng.random()
		rows, cols = 5, 8
		points, uvs = [], []
		for i in range(rows + 1):
			el = -math.pi / 2 + math.pi * i / rows
			row, row_uv = [], []
			for k in range(cols + 1):
				az = 2.0 * math.pi * k / cols
				d = (math.cos(el) * math.cos(az), math.cos(el) * math.sin(az), math.sin(el))
				r = 1.0 + 0.16 * shape(d)
				# flatter underneath, as a stone lies
				z = d[2] * half[2] * r * (0.6 if d[2] < 0 else 1.0)
				x, y = d[0] * half[0] * r, d[1] * half[1] * r
				row.append((at[0] + x * c - y * sn, at[1] + x * sn + y * c, z + lift))
				row_uv.append((du + 0.5 * k / cols, dv + 0.5 * (1.0 - i / rows)))
			points.append(row)
			uvs.append(row_uv)
		grid(stones, points, uvs)

	wood = Surface("logs", SHADERS + "campfire/wood")
	for g in range(5):
		yaw = 2.0 * math.pi * (g + rng.uniform(-0.12, 0.12)) / 5 + 0.3
		length = rng.uniform(20.5, 22.5)
		# (logs as thick as an arm, 2.3 to 2.7: at 1.3 they looked like sticks in the game)
		radius = rng.uniform(2.3, 2.7)
		bottom_r = rng.uniform(14.4, 15.2)
		top_z = rng.uniform(11.0, 11.8)
		rise = top_z - radius
		run = math.sqrt(length * length - rise * rise)
		side = rng.uniform(-0.9, 0.9)
		c, sn = math.cos(yaw), math.sin(yaw)
		b = (bottom_r * c - side * sn, bottom_r * sn + side * c, radius)
		t = ((bottom_r - run) * c - side * sn, (bottom_r - run) * sn + side * c, top_z)
		path = [add(b, scale(sub(t, b), f / 4)) for f in range(5)]
		knots = lump(4000 + g, 2)

		def bark(f, a, knots=knots, radius=radius):
			return radius * (1.0 + 0.06 * knots((math.cos(a), math.sin(a), f * 3.0)))
		# the bark along the upper three quarters of wood.png, the ends in its lowest quarter (the top end charred)
		tube(wood, path, bark, 7, (0.0, 0.0, 1.0), u=(0.0, 1.0), v=(0.74, 0.0), caps=True,
			cap_uv=((0.375, 0.875, 0.11), (0.125, 0.875, 0.11)))
	return [stones, wood]


def build_lantern():
	metal = Surface("metal", SHADERS + "lantern/metal")
	paint = (0.0, 0.875)
	lathe(metal, [
		[(0.0, 0.0), (3.3, 0.0)],
		[(3.3, 0.0), (3.5, 0.3), (3.5, 1.3), (3.5, 2.3), (3.3, 2.75)],
		[(3.3, 2.75), (2.65, 2.8)],
		[(2.65, 2.8), (2.65, 3.5)],
		[(2.65, 3.5), (2.3, 3.5)]], 20, u=paint, v=(1.0, 0.55))
	lathe(metal, [
		[(2.3, 10.0), (2.65, 10.0)],
		[(2.65, 10.0), (2.65, 10.6)],
		[(2.65, 10.6), (3.4, 10.75)],
		[(3.4, 10.75), (3.45, 10.95), (3.2, 11.2)],
		[(3.2, 11.2), (2.0, 11.95), (1.0, 12.45)],
		[(1.0, 12.45), (0.55, 12.5)],
		[(0.55, 12.5), (0.55, 12.9)],
		[(0.55, 12.9), (0.3, 13.05), (0.0, 13.1)]], 20, u=paint, v=(0.5, 0.0))
	steel = (0.885, 0.99)
	for k in range(3):
		a = math.radians(90.0 + 120.0 * k)
		x, y = 2.62 * math.cos(a), 2.62 * math.sin(a)
		tube(metal, [(x, y, 3.4), (x, y, 10.1)], 0.13, 5, (1.0, 0.0, 0.0), u=steel, v=(0.0, 1.0))
	# the bail: from a pivot on each side of the hood over the top, 15 units over the floor
	arch = [(0.0, 3.35 * math.cos(math.pi * k / 16), 10.95 + 4.05 * math.sin(math.pi * k / 16)) for k in range(17)]
	tube(metal, arch, 0.13, 6, (1.0, 0.0, 0.0), u=steel, v=(0.0, 1.0))
	for y in (3.35, -3.35):
		tube(metal, [(0.0, y * 0.93, 10.95), (0.0, y * 1.04, 10.95)], 0.28, 8, (0.0, 0.0, 1.0), u=steel, v=(0.0, 0.1), caps=True)

	glass = Surface("glass", SHADERS + "lantern/glass")
	lathe(glass, [[(2.4, 3.3), (2.4, 5.0), (2.4, 6.75), (2.4, 8.5), (2.4, 10.2)]], 20)
	return [metal, glass]


def build_candle():
	dish = Surface("dish", SHADERS + "candle/dish")
	lathe(dish, [
		[(0.0, 0.0), (1.9, 0.0)],
		[(1.9, 0.0), (2.2, 0.12), (2.42, 0.35), (2.5, 0.55), (2.47, 0.65), (2.38, 0.66), (2.3, 0.56), (2.1, 0.4), (1.6, 0.32), (0.8, 0.3), (0.0, 0.3)]], 20)
	ring = circle((0.0, 2.85, 0.5), 0.45, (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), 10)
	tube(dish, ring, 0.09, 5, (1.0, 0.0, 0.0), closed=True)

	wax = Surface("wax", SHADERS + "candle/wax")
	drips = ((0.6, 0.12, 3.9), (2.4, 0.09, 4.8), (4.3, 0.14, 3.2), (5.4, 0.07, 5.2))

	def molten(a, r, z):
		top = min(max((z - 5.5) / 0.7, 0.0), 1.0)
		z += top * (r / 1.1) * (0.16 * math.sin(2.0 * a + 1.0) + 0.08 * math.sin(3.0 * a + 2.0))
		if r > 1.0:
			for at, amount, start in drips:
				da = math.atan2(math.sin(a - at), math.cos(a - at))
				down = min(max((z - start) / 0.8, 0.0), 1.0)
				r += amount * math.exp(-(da / 0.22) ** 2) * down
		return r, z
	lathe(wax, [[(1.1, 0.3), (1.1, 1.6), (1.1, 3.0), (1.1, 3.9), (1.1, 4.6), (1.1, 5.2), (1.1, 5.6), (1.1, 5.95),
		(1.07, 6.18), (0.96, 6.27), (0.82, 6.2), (0.55, 6.08), (0.25, 6.03), (0.0, 6.02)]], 20, u=(0.0, 0.875), shape=molten)
	wick = [(0.0, 0.0, 5.95), (0.0, 0.0, 6.25), (0.04, 0.0, 6.45), CANDLE_WICK]
	tube(wax, wick, 0.055, 5, (0.0, 1.0, 0.0), u=(0.9, 0.99), v=(0.98, 0.02), caps=True)
	return [dish, wax]


def build_skylantern():
	paper = Surface("paper", SHADERS + "skylantern/paper")
	shell = [(4.5, 0.0)]
	for k in range(1, 9):
		t = k / 8
		shell.append((4.5 + 1.5 * t ** 0.85 + 0.12 * math.sin(t * math.pi), 16.8 * t))
	shell += [(5.85, 17.45), (5.2, 17.85), (3.6, 18.0), (1.8, 18.05), (0.0, 18.05)]
	lathe(paper, [shell], 24)

	wire = Surface("wire", SHADERS + "skylantern/wire")
	tube(wire, circle((0.0, 0.0, 0.15), 4.45, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), 24), 0.07, 5, (0.0, 0.0, 1.0), closed=True)
	for axis in ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0)):
		tube(wire, [scale(axis, -4.45), scale(axis, 4.45)], 0.05, 4, (0.0, 0.0, 1.0))
	# the fuel cell in the middle of the cross, under the flame
	lathe(wire, [[(0.0, -0.05), (0.9, -0.05)], [(0.9, -0.05), (0.9, 0.3)], [(0.9, 0.3), (0.0, 0.3)]], 10)
	return [paper, wire]


def build_glowstick():
	glow = Surface("glow", SHADERS + "glowstick/glow")
	r, half = 0.3, 3.0
	body = []
	for k in range(5):
		a = -math.pi / 2 + math.pi / 2 * k / 4
		body.append((r * math.cos(a), -(half - r) + r * math.sin(a)))
	body += [(r, -1.0), (r, 1.0)]
	for k in range(5):
		a = math.pi / 2 * k / 4
		body.append((r * math.cos(a), (half - r) + r * math.sin(a)))
	# turned round z, laid along x: (x, y, z) to (z, y, -x)
	lathe(glow, [body], 10, place=lambda p: (p[2], p[1], -p[0]))

	cap = Surface("cap", SHADERS + "glowstick/cap")
	tube(cap, [(2.55, 0.0, 0.0), (2.9, 0.0, 0.0)], 0.33, 10, (0.0, 0.0, 1.0), caps=True)
	tube(cap, circle((3.28, 0.0, 0.0), 0.3, (1.0, 0.0, 0.0), (0.0, 0.0, 1.0), 12), 0.07, 5, (0.0, 1.0, 0.0), closed=True)
	return [glow, cap]


# ---------------------------------------------------------------------------------------------------------------
# pictures
# ---------------------------------------------------------------------------------------------------------------

def grid_uv(h, w):
	v = np.linspace(0.0, 1.0, h, endpoint=False)[:, None] * np.ones((1, w))
	u = np.ones((h, 1)) * np.linspace(0.0, 1.0, w, endpoint=False)[None, :]
	return u, v


def stretched_noise(h, w, k, falloff, seed, low=1.0):
	"""tiling noise k times longer down the picture than across it (grain, grooves)"""
	n = periodic_noise(h // k, w, falloff, seed, low)
	pos = np.arange(h) / k
	i0 = np.floor(pos).astype(int)
	f = (pos - i0)[:, None]
	return n[i0 % n.shape[0]] * (1.0 - f) + n[(i0 + 1) % n.shape[0]] * f


def colour(c):
	return np.array(c)[None, None, :]


def paint_stone(size=256):
	"""Grey granite: blotches, light and dark grains, and the bumps of a rough stone"""
	big = periodic_noise(size, size, 1.6, 101, low=2.0)
	grain = periodic_noise(size, size, 0.3, 102, low=40.0)
	tone = 0.46 + 0.08 * big + 0.07 * grain + 0.06 * np.where(grain > 0.55, 1.0, 0.0) - 0.08 * np.where(grain < -0.6, 1.0, 0.0)
	rgb = colour((1.0, 0.98, 0.94)) * tone[..., None]
	bumps = periodic_noise(size, size, 1.3, 103, low=3.0) + grain * 0.15
	return to_image(rgb), normal_map(bumps, 4.0)


def paint_wood(size=512):
	"""Bark in grooves along the log over the upper three quarters (v 0 the end in the fire, 0.74 the outer end), black
	char with cracks towards the fire end, and in the lowest quarter the two ends: charred rings, raw rings"""
	u, v = grid_uv(size, size)
	grooves = stretched_noise(size, size, 6, 1.1, 201, low=6.0)
	fine = periodic_noise(size, size, 0.6, 202, low=30.0)
	bark = colour((0.30, 0.22, 0.15)) * (0.85 + 0.35 * grooves + 0.1 * fine)[..., None]
	height = grooves * 1.0 + fine * 0.2

	# the char: from the fire end to about 40% of the log, ragged
	along = v / 0.74
	edge = 0.38 + 0.06 * periodic_noise(size, size, 1.4, 203, low=2.0)
	char = np.clip((edge - along) / 0.08, 0.0, 1.0)
	cells = np.abs(periodic_noise(size, size, 1.2, 204, low=10.0))
	cracks = np.clip(1.0 - cells / 0.06, 0.0, 1.0)
	ash = np.clip((periodic_noise(size, size, 1.0, 205, low=4.0) - 0.35) * 2.0, 0.0, 1.0) * np.clip((edge - along) / 0.2, 0.0, 1.0)
	burnt = colour((0.05, 0.045, 0.04)) * (1.0 + 0.4 * fine)[..., None]
	burnt = burnt * (1.0 - cracks[..., None] * 0.6) + colour((0.42, 0.40, 0.38)) * ash[..., None] * 0.6
	rgb = bark * (1.0 - char[..., None]) + burnt * char[..., None]
	height = height * (1.0 - char) + (1.0 - cracks) * 0.8 * char

	# the two ends: (0.125, 0.875) charred, (0.375, 0.875) the raw outer end
	ends = v >= 0.75
	rgb[ends] = colour((0.12, 0.10, 0.08))[0, 0]
	height[ends] = 0.0
	for cu, burnt_end in ((0.125, True), (0.375, False)):
		d = np.hypot(u - cu, v - 0.875) / 0.11
		rings = 0.5 + 0.5 * np.sin(d * 40.0 + periodic_noise(size, size, 1.5, 206, low=3.0) * 2.0)
		inside = d < 1.0
		if burnt_end:
			face = colour((0.06, 0.05, 0.045)) * (1.0 + 0.5 * rings)[..., None]
			face = face * (1.0 - cracks[..., None] * 0.5)
		else:
			face = colour((0.62, 0.48, 0.32)) * (0.8 + 0.25 * rings)[..., None]
		rgb[inside] = face[inside]
		height[inside] = rings[inside] * 0.3
	return to_image(rgb), normal_map(height, 3.0)


def paint_metal(size=256):
	"""Dark green paint over steel, a little mottled, worn through in patches and scratched; the strip at the right
	(u 0.875 to 1) is the bare steel of the bail and the rods"""
	u, v = grid_uv(size, size)
	mottle = periodic_noise(size, size, 1.5, 301, low=2.0)
	wear = periodic_noise(size, size, 1.1, 302, low=3.0) + 0.35 * periodic_noise(size, size, 0.5, 303, low=20.0)
	worn = np.clip((wear - 0.62) / 0.06, 0.0, 1.0)
	scratches = np.clip((np.abs(stretched_noise(size, size, 16, 0.4, 304, low=12.0).T) < 0.012) * 1.0, 0.0, 1.0) * 0.4
	painted = colour((0.10, 0.25, 0.15)) * (1.0 + 0.12 * mottle)[..., None]
	steel = colour((0.48, 0.48, 0.47)) * (1.0 + 0.06 * periodic_noise(size, size, 0.6, 305, low=20.0))[..., None]
	bare = np.maximum(worn, scratches)
	rgb = painted * (1.0 - bare[..., None]) + steel * bare[..., None]
	strip = u >= 0.875
	rgb[strip] = steel[strip]
	peel = periodic_noise(size, size, 1.2, 306, low=20.0) * 0.15
	height = peel * (1.0 - bare) - bare * 0.6
	height[strip] = 0.0
	return to_image(rgb), normal_map(blur(height, 1), 3.0)


def paint_glass(size=256):
	"""The glass lit from inside: warm, brightest round the mantle in the middle (v 0 the top), a whiter core, the
	edges darker where the glass sits in the collars, a faint frost"""
	u, v = grid_uv(size, size)
	mid = np.exp(-((v - 0.5) / 0.22) ** 2)
	core = np.exp(-((v - 0.5) / 0.09) ** 2)
	frost = periodic_noise(size, size, 0.8, 401, low=8.0) * 0.04
	light = 0.42 + 0.48 * mid + frost
	rgb = colour((1.0, 0.70, 0.36)) * light[..., None] + colour((0.15, 0.2, 0.25)) * core[..., None] * 0.8
	rim = np.clip(1.0 - np.minimum(v, 1.0 - v) / 0.05, 0.0, 1.0)
	rgb *= (1.0 - 0.6 * rim)[..., None]
	return to_image(rgb)


def paint_wax(size=256):
	"""Creamy wax, smooth with faint runs down the side; the strip at the right (u 0.875 to 1) is the wick, black at
	its end (v 0)"""
	u, v = grid_uv(size, size)
	runs = stretched_noise(size, size, 8, 1.3, 501, low=4.0)
	soft = periodic_noise(size, size, 1.6, 502, low=2.0)
	rgb = colour((0.96, 0.92, 0.82)) * (0.96 + 0.03 * runs + 0.02 * soft)[..., None]
	height = runs * 0.5 + soft * 0.3
	strip = u >= 0.875
	wick = colour((0.04, 0.035, 0.03)) * (1.0 - v[..., None]) + colour((0.32, 0.28, 0.22)) * v[..., None]
	rgb[strip] = wick[strip]
	height[strip] = 0.0
	return to_image(rgb), normal_map(blur(height, 2), 2.0)


def paint_dish(size=256):
	"""Brass with darker tarnish, the rings of the lathe across the profile (v) and small dents of the hammer"""
	u, v = grid_uv(size, size)
	tone = periodic_noise(size, size, 1.4, 601, low=2.0)
	tarnish = np.clip((periodic_noise(size, size, 1.2, 602, low=3.0) - 0.3) * 2.5, 0.0, 1.0)
	rgb = colour((0.78, 0.60, 0.28)) * (1.0 + 0.08 * tone)[..., None]
	rgb = rgb * (1.0 - tarnish[..., None] * 0.45) + colour((0.25, 0.22, 0.14)) * tarnish[..., None] * 0.2
	lines = np.sin(v * 2.0 * np.pi * 60.0) * 0.15
	dents = np.clip(periodic_noise(size, size, 0.9, 603, low=14.0), -0.2, 1.0)
	return to_image(rgb), normal_map(lines + dents * 0.5, 2.0)


def paint_paper(w=256, h=512):
	"""Thin paper lit by the flame under it: warm orange yellow, brightest in the lower middle (v 0 the closed top, 1
	the opening), the fibres of the paper, faint creases, and the seams of its six sheets with the ribs between them
	a little darker where the paper lies double or is held"""
	u, v = grid_uv(h, w)
	glow = np.exp(-((v - 0.68) / 0.3) ** 2)
	hot = np.exp(-((v - 0.72) / 0.12) ** 2)
	fibres = stretched_noise(h, w, 4, 0.5, 701, low=20.0) * 0.05 + periodic_noise(h, w, 0.8, 702, low=10.0) * 0.04
	creases = np.clip(np.abs(periodic_noise(h, w, 1.3, 703, low=4.0)) < 0.03, 0.0, 1.0) * 0.06
	light = 0.36 + 0.5 * glow + fibres - creases
	# (the distance to the next seam and to the next rib, in pixels)
	seams = np.exp(-(np.abs(((u * 6.0 + 0.5) % 1.0) - 0.5) * w / 6.0 / 1.6) ** 2)
	ribs = np.exp(-(np.abs(((u * 6.0) % 1.0) - 0.5) * w / 6.0 / 0.8) ** 2)
	light *= 1.0 - 0.28 * seams - 0.12 * ribs
	# the top is darker, far from the flame, and the bottom edge folded over the wire
	light *= 1.0 - 0.25 * np.clip((0.12 - v) / 0.12, 0.0, 1.0)
	light *= 1.0 - 0.35 * np.clip((v - 0.97) / 0.03, 0.0, 1.0)
	rgb = colour((1.0, 0.66, 0.26)) * light[..., None] + colour((0.0, 0.22, 0.28)) * hot[..., None] * 0.45
	return to_image(rgb)


def paint_dark_metal(size=128):
	"""dark thin wire, a little rusty"""
	rust = np.clip(periodic_noise(size, size, 1.0, 801, low=4.0), 0.0, 1.0)
	rgb = colour((0.12, 0.12, 0.12)) * (1.0 - rust[..., None]) + colour((0.22, 0.13, 0.08)) * rust[..., None]
	return to_image(rgb)


def paint_glow(size=128):
	"""White, tinted by the game; the last 0.9 units at each end (v under 0.14 and over 0.86 along the profile of
	build_glowstick) darker, as the plastic is thicker there"""
	u, v = grid_uv(size, size)
	ends = np.clip((np.abs(v - 0.5) - 0.36) / 0.08, 0.0, 1.0)
	light = 1.0 - 0.55 * ends
	return to_image(np.stack([light, light, light], axis=-1))


def paint_cap(size=128):
	"""pale plastic, tinted by the game"""
	tone = 0.62 + 0.03 * periodic_noise(size, size, 1.0, 901, low=4.0)
	return to_image(np.stack([tone, tone, tone], axis=-1))


def main():
	models = (
		("campfire", build_campfire, (("stone", paint_stone), ("wood", paint_wood))),
		("lantern", build_lantern, (("metal", paint_metal), ("glass", paint_glass))),
		("candle", build_candle, (("wax", paint_wax), ("dish", paint_dish))),
		("skylantern", build_skylantern, (("paper", paint_paper), ("wire", paint_dark_metal))),
		("glowstick", build_glowstick, (("glow", paint_glow), ("cap", paint_cap))),
	)
	for name, build, pictures in models:
		folder = os.path.join(OUT, name)
		os.makedirs(folder, exist_ok=True)
		surfaces = build()
		nv, nt = write_md3(os.path.join(folder, name + ".md3"), SHADERS + "%s/%s" % (name, name), surfaces)
		print("%s: %d vertices, %d triangles in %s" % (name, nv, nt, ", ".join(s.name for s in surfaces)))
		for picture, paint in pictures:
			result = paint()
			albedo, normals = result if isinstance(result, tuple) else (result, None)
			albedo.save(os.path.join(folder, picture + ".png"), optimize=True)
			if normals:
				normals.save(os.path.join(folder, picture + "_n.png"), optimize=True)
	print("lantern light %.2f %.2f %.2f, candle wick %.2f %.2f %.2f" % (*LANTERN_LIGHT, *CANDLE_WICK))


if __name__ == "__main__":
	main()
