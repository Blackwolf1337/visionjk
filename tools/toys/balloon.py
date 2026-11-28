#!/usr/bin/env python3
"""Makes the balloon of issue #21 (cgame/toys/cg_fireworks.c) into assets/japlus_client/models/vision/toys/balloon:
balloon.md3, a round balloon a little taller than wide that narrows to its neck and the knot at the bottom, and
balloon.png, white rubber, which the game tints in the colour of each balloon (rgbGen lightingDiffuseEntity of
models/vision/toys/balloon/rubber in vision_toys.shader), and balloon_n.png, its bumps: the rubber is a little uneven,
and stretched less towards the neck it gathers in fine folds there. The origin is the knot, +z up, 14 units across.

usage: tools/toys/balloon.py
"""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "boombox"))
sys.path.insert(0, HERE)
from build import Surface, norm, write_md3  # noqa: E402
from rccar import normal_map, periodic_noise, to_image  # noqa: E402

OUT = os.path.join(HERE, "..", "..", "assets", "japlus_client", "models", "vision", "toys", "balloon")
SHADER = "models/vision/toys/balloon/rubber"
RADIUS = 7.0
RINGS, SIDES = 18, 24


def profile(t):
	"""The radius and the height of the balloon at t, 0 the knot, 1 the top: a ball that narrows to a neck"""
	a = t * math.pi
	r = math.sin(a) * RADIUS * (0.78 + 0.22 * t)
	# the neck: thin over the lowest part
	r *= 1.0 - 0.65 * math.exp(-t * 9.0)
	z = (1.0 - math.cos(a)) * 0.5 * RADIUS * 2.35
	return max(r, 0.35), z


def build():
	s = Surface("balloon", SHADER)
	rows = []
	for i in range(RINGS + 1):
		t = i / RINGS
		r, z = profile(t)
		r2, z2 = profile(min(1.0, t + 0.01))
		r1, z1 = profile(max(0.0, t - 0.01))
		# the normal of the profile turned out of it
		dr, dz = r2 - r1, z2 - z1
		row = []
		for j in range(SIDES + 1):
			a = j / SIDES * 2.0 * math.pi
			c, sn = math.cos(a), math.sin(a)
			n = norm((dz * c, dz * sn, -dr)) if (dr or dz) else (0.0, 0.0, 1.0)
			if i == RINGS:
				n = (0.0, 0.0, 1.0)
			row.append(((r * c, r * sn, z), n, (j / SIDES, 1.0 - t)))
		rows.append(row)
	s.smooth(rows)
	# the knot under the neck: a small ring of rubber
	knot = []
	for i in range(5):
		t = i / 4
		zz = -1.2 + t * 1.4
		rr = 0.55 + 0.35 * math.sin(t * math.pi)
		knot.append([((rr * math.cos(j / 10 * 2 * math.pi), rr * math.sin(j / 10 * 2 * math.pi), zz),
			norm((math.cos(j / 10 * 2 * math.pi), math.sin(j / 10 * 2 * math.pi), 0.2)), (j / 10, 0.98)) for j in range(11)])
	s.smooth(knot)
	return s


def paint(size=256):
	"""White rubber, a little darker towards the knot where it is thicker (v 1 is the knot, see the uv of build()),
	and its bumps: soft unevenness all over and folds along the neck"""
	v = np.linspace(0.0, 1.0, size)[:, None] * np.ones((1, size))
	u = np.ones((size, 1)) * np.linspace(0.0, 1.0, size)[None, :]
	neck = np.clip((v - 0.78) / 0.22, 0.0, 1.0)
	light = 0.95 - 0.2 * neck ** 1.5
	rgb = np.stack([light, light, light], axis=-1)
	uneven = periodic_noise(size, size, 2.2, 301, low=2.0) * 0.6
	folds = np.sin(u * 2.0 * np.pi * 18.0 + periodic_noise(size, size, 1.0, 302, low=3.0) * 2.0) * neck ** 2
	return to_image(rgb), normal_map(uneven * 0.4 + folds * 0.8, 2.0)


def main():
	os.makedirs(OUT, exist_ok=True)
	nv, nt = write_md3(os.path.join(OUT, "balloon.md3"), "models/vision/toys/balloon/balloon", [build()])
	print("balloon: %d vertices, %d triangles" % (nv, nt))
	albedo, normals = paint()
	albedo.save(os.path.join(OUT, "balloon.png"), optimize=True)
	normals.save(os.path.join(OUT, "balloon_n.png"), optimize=True)


if __name__ == "__main__":
	main()
