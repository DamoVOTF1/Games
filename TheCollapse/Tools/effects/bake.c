// Fire and smoke, worked out as real clouds and looked at from where the game's camera is. make_effects.py builds and runs this.
//   bake blast|flame|smoke|ember cells pixels out.raw     cells x cells pictures of pixels x pixels, as 32-bit floats: red, green, blue
//   (already multiplied by how solid it is) and how solid it is.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x, y, z; } V;
static V v(float x, float y, float z) { V a = {x, y, z}; return a; }
static V add(V a, V b) { return v(a.x + b.x, a.y + b.y, a.z + b.z); }
static V mul(V a, float s) { return v(a.x * s, a.y * s, a.z * s); }
static float len(V a) { return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); }
static float clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ease(float a, float b, float x) { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

static float hash(int x, int y, int z) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (float)(h & 0xFFFFFF) / 16777215.f; }
static _Thread_local int wrap = 0; // noise comes round again after this many steps upwards, or never
static float noise(V p)
{
	const float fx = floorf(p.x), fy = floorf(p.y), fz = floorf(p.z);
	const int x = (int)fx, y = (int)fy; int z = (int)fz;
	float a = p.x - fx, b = p.y - fy, c = p.z - fz;
	a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b); c = c * c * (3 - 2 * c);
	int z1 = z + 1;
	if (wrap) { z = ((z % wrap) + wrap) % wrap; z1 = ((z1 % wrap) + wrap) % wrap; }
#define L(p, q, t) ((p) + ((q) - (p)) * (t))
	return L(L(L(hash(x, y, z), hash(x + 1, y, z), a), L(hash(x, y + 1, z), hash(x + 1, y + 1, z), a), b),
		L(L(hash(x, y, z1), hash(x + 1, y, z1), a), L(hash(x, y + 1, z1), hash(x + 1, y + 1, z1), a), b), c);
}
static float fbm(V p, int octaves)
{
	const int was = wrap;
	float out = 0, strong = 0.5f;
	for (int i = 0; i < octaves; ++i) { out += strong * noise(p); p = mul(p, 2.f); wrap *= 2; strong *= 0.5f; p.x += 17.3f; p.y += 5.1f; }
	wrap = was;
	return out;
}

enum { Balls = 34 };
static V way[Balls]; static float far_[Balls], fat[Balls], late[Balls];
static int kind; static float T; static int variant;

// How thick it is at a spot, and how hot.
static float cloud(V p, float* hot)
{
	if (kind == 0)
	{
		// A burst: lumps thrown outwards that swell, slow down, cool and come apart.
		const float out = 1.f - expf(-9.f * (T + 0.03f));
		const float rise = 0.34f * T * T + 0.10f * T;
		float best = -9.f, core = 0.f;
		const float r = len(p);
		if (r > 1.25f) { *hot = 0; return 0; }
		const V q = v(p.x * 3.4f, p.y * 3.4f, p.z * 3.4f - 2.6f * T);
		const float n = fbm(q, 5) - 0.47f;
		const float billow = fabsf(fbm(v(q.x * 1.7f + 9, q.y * 1.7f, q.z * 1.7f), 3) - 0.44f);
		for (int k = 0; k < Balls; ++k)
		{
			const V at = add(mul(way[k], far_[k] * out), v(0, 0, rise * (0.6f + late[k])));
			const float s = fat[k] * (0.45f + 0.55f * ease(0.f, 0.22f, T)) * (1.f + 0.35f * T);
			const V off = add(p, mul(at, -1));
			const float d = 1.f - len(off) / s;
			// Runs one lump into the next.
			const float w = clamp(0.5f + (d - best) * 1.8f, 0, 1);
			best = best + (d - best) * w + 0.28f * w * (1 - w); core = core + (late[k] - core) * w;
		}
		const float gone = ease(0.34f, 0.97f, T);
		const float thick = best * 0.9f + n * (1.35f + 0.5f * T) - billow * 0.5f - 0.05f - gone * (0.55f + 1.0f * core);
		*hot = clamp(1.42f - 3.1f * T + 0.55f * best + 2.6f * n - 1.1f * billow - 0.4f * core, 0, 1.6f);
		return clamp(thick * 9.f, 0, 1);
	}
	if (kind == 1)
	{
		// A tongue of flame, standing on z = -1. It comes round again after a whole number of steps of the noise.
		const float h = (p.z + 1.f) * 0.5f;
		if (h < 0 || h > 1) { *hot = 0; return 0; }
		const float up = T * 6.f;
		wrap = 6;
		const float sway = (noise(v(3.1f, 0.5f, h * 2.f - up * 0.5f + 40)) - 0.5f) * 0.7f * h;
		wrap = 6;
		const float n = fbm(v(p.x * 3.2f + 5, p.y * 3.2f, h * 3.f - up + 60), 4) - 0.47f;
		wrap = 0;
		const float x = p.x - sway, r = sqrtf(x * x + p.y * p.y);
		const float wide = 0.56f * powf(1.f - h, 0.85f) * sqrtf(clamp(h * 3.2f + 0.02f, 0, 1)) * 1.25f + 0.01f;
		const float d = 1.f - r / wide;
		const float thick = d + n * (1.3f + 3.4f * h) - h * 0.42f;
		*hot = clamp(0.30f + 1.15f * d + 2.3f * n - 0.80f * h + 0.35f * (1 - h) * d, 0, 1.5f);
		return clamp(thick * 6.f, 0, 1);
	}
	// A puff of smoke, in a few shapes.
	const float r = len(p);
	if (r > 1.05f) { *hot = 0; return 0; }
	const V q = add(mul(p, 2.3f), v(variant * 7.7f, variant * 3.1f, variant * 11.9f));
	float best = -9;
	for (int k = variant * 7; k < variant * 7 + 7; ++k)
	{
		const V off = add(p, mul(way[k % Balls], -0.42f));
		best = fmaxf(best, 1.f - len(off) / (0.42f + 0.2f * late[k % Balls]));
	}
	*hot = 0;
	return clamp((best + (fbm(q, 5) - 0.47f) * 1.5f - 0.05f) * 2.2f, 0, 1) * (1.f - ease(0.75f, 1.02f, r));
}

static void fire(float h, float* c)
{
	// From a dull red to nearly white.
	const float stops[6][4] = {{0, 0.02f, 0.004f, 0.002f}, {0.22f, 0.30f, 0.022f, 0.004f}, {0.45f, 0.95f, 0.13f, 0.010f}, {0.75f, 1.0f, 0.38f, 0.045f}, {1.05f, 1.0f, 0.74f, 0.25f}, {1.5f, 1.0f, 0.95f, 0.72f}};
	int i = 0; while (i < 4 && h > stops[i + 1][0]) ++i;
	const float t = clamp((h - stops[i][0]) / (stops[i + 1][0] - stops[i][0]), 0, 1);
	for (int k = 0; k < 3; ++k) c[k] = stops[i][k + 1] + (stops[i + 1][k + 1] - stops[i][k + 1]) * t;
}

int main(int argc, char** argv)
{
	kind = !strcmp(argv[1], "blast") ? 0 : !strcmp(argv[1], "flame") ? 1 : 2;
	const int cells = atoi(argv[2]), px = atoi(argv[3]), wide = cells * px;
	srand(11);
	for (int k = 0; k < Balls; ++k)
	{
		// Evenly over a ball, a little flattened underneath.
		const float z = 1.f - 2.f * ((float)k + 0.5f) / Balls, a = 2.39996f * (float)k, s = sqrtf(1 - z * z);
#define R ((float)rand() / (float)RAND_MAX)
		way[k] = v(s * cosf(a), s * sinf(a), z < 0 ? z * 0.6f : z);
		far_[k] = k % 5 == 0 ? 0.72f + 0.12f * R : 0.30f + 0.34f * R;
		fat[k] = k % 5 == 0 ? 0.20f + 0.08f * R : 0.30f + 0.12f * R;
		late[k] = R;
	}
	float* out = calloc((size_t)wide * wide * 4, sizeof(float));
	// Looking down at the slant the camera has, except for a flame, which is always stood up to face it.
	const float tilt = kind == 1 ? 0.f : 54.f * 3.14159f / 180.f;
	const V look = v(0, cosf(tilt), -sinf(tilt)), up = v(0, sinf(tilt), cosf(tilt));
	const V sun = v(-0.45f, -0.35f, 0.82f);
	for (int c = 0; c < cells * cells; ++c)
	{
		T = (float)c / (float)(cells * cells - (kind == 1 ? 0 : 1)); variant = c;
		#pragma omp parallel for schedule(dynamic, 4)
		for (int j = 0; j < px; ++j)
		{
			for (int i = 0; i < px; ++i)
			{
				const float x = (((float)i + 0.5f) / (float)px * 2 - 1) * 1.12f, y = (1 - ((float)j + 0.5f) / (float)px * 2) * 1.12f;
				if (kind != 1 && x * x + y * y > 1.24f) continue;
				float col[3] = {0, 0, 0}, left = 1.f;
				const int steps = kind == 1 ? 34 : 60; const float step = 2.4f / (float)steps;
				for (int s = 0; s < steps && left > 0.02f; ++s)
				{
					const V p = add(add(v(x, 0, 0), mul(up, y)), mul(look, -1.2f + step * ((float)s + 0.5f)));
					float hot = 0;
					const float d = cloud(p, &hot);
					if (d <= 0.003f) continue;
					const float solid = 1.f - expf(-d * step * (kind == 2 ? 4.5f : kind == 0 ? 15.f : 7.f));
					float glow[3]; fire(hot, glow);
					float body[3] = {0, 0, 0};
					if (kind != 1)
					{
						float other = 0;
						const float shade = cloud(add(p, mul(sun, 0.16f)), &other) + 0.7f * cloud(add(p, mul(sun, 0.34f)), &other);
						const float light = 0.20f + 0.80f * expf(-1.5f * shade);
						const float grey = kind == 2 ? 0.95f : 0.13f;
						body[0] = grey * light; body[1] = grey * light * (kind == 2 ? 1.f : 0.88f); body[2] = grey * light * (kind == 2 ? 1.f : 0.80f);
					}
					const float shine = kind == 1 ? 1.f : clamp(hot * 1.25f - 0.12f, 0, 1.15f);
					for (int k = 0; k < 3; ++k) col[k] += left * solid * (body[k] * (1 - clamp(shine, 0, 1)) + glow[k] * shine);
					left *= 1.f - solid;
				}
				float* q = out + 4 * (((size_t)(c / cells) * px + j) * wide + (size_t)(c % cells) * px + i);
				q[0] = col[0]; q[1] = col[1]; q[2] = col[2]; q[3] = 1.f - left;
			}
		}
	}
	FILE* f = fopen(argv[4], "wb"); fwrite(out, sizeof(float), (size_t)wide * wide * 4, f); fclose(f);
	return 0;
}
