// Ray-traced sun shadows (modern_rt.c): does a ray from o toward the sun hit a triangle of the hierarchy in s_rt?
SAMPLER2D(s_rt, 2);
uniform vec4 u_shadow;   // x 1: sun shadows fall on this draw; y texel of the first triangle; z root node of its group;
                         // w 1: it is terrain, lit by the sun here (game_fs.sh)
uniform vec4 u_sun;      // xyz toward the sun, view space; w the terrain's mean brightness, < 0: how much shadows take
// The level's heights (modern_exec.c's RtHeights), 0.5 units apart from the level box's corner: terrain shadows.
SAMPLER2D(s_heights, 3);
uniform vec4 u_world[3];    // view -> world: rows of rotation and translation
uniform vec4 u_heightMap;   // x, y the corner (x, z); z 1: the heights shadow this draw; w 1 up is +y, -1 -y
uniform vec4 u_heightSize;  // x, y samples; z samples per unit; w > 0: the sun's shadows only from what is nearer
uniform vec4 u_heightTop;   // x the greatest height, y the least

vec4 rtTexel(int i)
{
	int row = i / 2048;
	return texelFetch(s_rt, ivec2(i - row * 2048, row), 0);
}

// Does the ray meet the box before tMax? (The ambient occlusion's rays are short: without it they would open every box
// on their line.)
bool rtBox(vec3 o, vec3 invD, vec3 lo, vec3 hi, float tMax)
{
	vec3 t0 = (lo - o) * invD;
	vec3 t1 = (hi - o) * invD;
	vec3 tn = min(t0, t1);
	vec3 tf = max(t0, t1);
	float a = max(max(tn.x, tn.y), max(tn.z, 0.0));
	float b = min(min(min(tf.x, tf.y), tf.z), tMax);
	return a <= b;
}

// front: the side of e1 x e2 (1) or the other (-1) that alone casts, 0 both. Hits between tMin and tMax count.
bool rtTri(vec3 o, vec3 d, vec3 a, vec3 b, vec3 c, float front, float tMin, float tMax)
{
	vec3 e1 = b - a;
	vec3 e2 = c - a;
	if (front * dot(cross(e1, e2), d) > 0.0)
		return false;            // the ray meets its back
	vec3 p = cross(d, e2);
	float det = dot(e1, p);
	if (abs(det) < 1e-12)
		return false;
	float inv = 1.0 / det;
	vec3 s = o - a;
	float u = dot(s, p) * inv;
	if (u < 0.0 || u > 1.0)
		return false;
	vec3 q = cross(s, e1);
	float v = dot(d, q) * inv;
	if (v < 0.0 || u + v > 1.0)
		return false;
	float t = dot(e2, q) * inv;
	return t > tMin && t < tMax;
}

float rtSample(ivec2 i)
{
	return texelFetch(s_heights, clamp(i, ivec2(0, 0), ivec2(u_heightSize.xy) - 1), 0).x;
}

// The ground's height as World_GetHeight has it, which the terrain drawn is: the two triangles of the quad, split where
// fx == fz. Filtered between the samples it would bulge over them on a curved slope, and shadow it in blotches.
float rtHeight(vec2 xz)
{
	vec2 g = (xz - u_heightMap.xy) * u_heightSize.z;
	vec2 c = floor(g);
	vec2 f = g - c;
	ivec2 i = ivec2(c);
	if (f.x - f.y >= 0.0) {
		float base = rtSample(i + ivec2(1, 0));
		return base + (1.0 - f.x) * (rtSample(i) - base) + f.y * (rtSample(i + ivec2(1, 1)) - base);
	}
	float base = rtSample(i + ivec2(0, 1));
	return base + f.x * (rtSample(i + ivec2(1, 1)) - base) + (1.0 - f.y) * (rtSample(i) - base);
}

vec3 rtWorld(vec3 o)
{
	return vec3(dot(u_world[0].xyz, o) + u_world[0].w, dot(u_world[1].xyz, o) + u_world[1].w, dot(u_world[2].xyz, o) + u_world[2].w);
}

vec3 rtWorldDir(vec3 d)
{
	return vec3(dot(u_world[0].xyz, d), dot(u_world[1].xyz, d), dot(u_world[2].xyz, d));
}

// Does the ground rise above the ray from o along d (view space)? By more than 0.05 units and half a percent of the way:
// the steps lengthen (to about 930 units in all), and one between two samples would slip past a ridge.
bool rtTerrain(vec3 o, vec3 d)
{
	if (u_heightMap.z < 0.5)
		return false;
	vec3 ow = rtWorld(o);
	vec3 dw = rtWorldDir(d);
	// Terrain starts 1.5 units out (3 samples): nearer, its triangles turned from the sun would shadow themselves, where
	// the light over its smooth normals has them lit. Its slope's own light darkens those.
	float t = u_shadow.w > 0.5 ? 1.5 : 0.25;
	float dt = 0.25;
	// The ground only counts once the ray has been above it: models of hills and rocks lie on the heights, and where they
	// dip under them a ray from them starts below. Not for terrain, which is on them: one 1.5 units out under the ground
	// is at the foot of a slope rising to the sun, in its shadow (it came out lit, a light seam along the slope's foot).
	bool above = u_shadow.w > 0.5;
	// Above the highest ground and not falling: nothing more to meet (most rays to the sun, after a few steps).
	float top = u_heightMap.w > 0.0 ? u_heightTop.x : -u_heightTop.y;   // the highest, up as u_heightMap.w has it
	bool rising = dw.y * u_heightMap.w >= 0.0;
	for (int i = 0; i < 128; i++) {
		vec3 q = ow + dw * t;
		if (rising && q.y * u_heightMap.w > top)
			break;
		float under = (rtHeight(q.xz) - q.y) * u_heightMap.w;
		if (above && under > 0.005 * t + 0.05)
			return true;
		if (under < 0.0)
			above = true;
		t += dt;
		dt *= 1.04;
	}
	return false;
}

// The same over the ray from t0 to t1 in 8 even steps: the ambient occlusion's short rays (rtAmbient).
bool rtTerrainNear(vec3 o, vec3 d, float t0, float t1)
{
	if (u_heightMap.z < 0.5)
		return false;
	vec3 ow = rtWorld(o);
	vec3 dw = rtWorldDir(d);
	bool above = false;
	for (int i = 0; i <= 8; i++) {
		float t = mix(t0, t1, float(i) / 8.0);
		vec3 q = ow + dw * t;
		float under = (rtHeight(q.xz) - q.y) * u_heightMap.w;
		if (above && under > 0.02 + 0.02 * t)
			return true;
		if (under < 0.0)
			above = true;
	}
	return false;
}

// tMin: hits nearer do not count; tTerrain the same for terrain on terrain; none beyond tMax.
bool rtOccluded(vec3 o, vec3 d, float tMin, float tTerrain, float object, float tMax)
{
	vec3 safe = vec3(abs(d.x) < 1e-8 ? 1e-8 : d.x, abs(d.y) < 1e-8 ? 1e-8 : d.y, abs(d.z) < 1e-8 ? 1e-8 : d.z);
	vec3 invD = vec3_splat(1.0) / safe;
	int tris = int(u_shadow.y + 0.5);
	int stack[32];
	if (u_shadow.z < -0.5)
		return false;            // no triangles: the heights alone (rtTerrain)
	int sp = 1;
	stack[0] = int(u_shadow.z + 0.5);
	for (int step = 0; step < 4096; step++) {
		if (sp == 0)
			break;
		sp--;
		int n = stack[sp];
		vec4 lo = rtTexel(n * 3);
		vec4 hi = rtTexel(n * 3 + 1);
		if (!rtBox(o, invD, lo.xyz, hi.xyz, tMax))
			continue;
		// All of one object, which casts no shadow on itself: skipped whole (terrain shadows itself; its nodes are -1).
		if (u_shadow.w < 0.5 && abs(rtTexel(n * 3 + 2).x - object) < 0.5)
			continue;
		int first = int(lo.w + 0.5);
		int count = int(hi.w + 0.5);
		if (count > 0) {
			for (int i = 0; i < 64; i++) {
				if (i >= count)
					break;
				int t = tris + (first + i) * 3;
				vec4 a = rtTexel(t);
				vec4 b = rtTexel(t + 1);
				vec4 c = rtTexel(t + 2);
				// No object shadows itself, its shading being its artist's; terrain, lit here, does.
				if ((u_shadow.w > 0.5 || abs(c.w - object) > 0.5) &&
				    rtTri(o, d, a.xyz, b.xyz, c.xyz, b.w, a.w > 0.5 ? tTerrain : tMin, tMax))
					return true;
			}
		} else if (sp < 31) {
			stack[sp] = first + 1;
			stack[sp + 1] = first;
			sp += 2;
		}
	}
	return false;
}

// How much of the sun reaches p, 0 or 1, or -1: no shadows here. One ray (modern_dev.c blurs the shadows). A side turned
// away from the sun is tested too: the small slopes of a dune do not darken it, and a shadow across them had holes. Its
// own object, or terrain on terrain, cannot shadow it from behind (rtOccluded). Hits nearer than a hundredth of the distance from the
// camera are not counted: else a polygon is shadowed by its neighbours (terrain) where they meet at a small angle.
// The side of p the camera sees, from the polygon's slope on the screen.
vec3 seenNormal(vec3 p)
{
	vec3 n = normalize(cross(dFdx(p), dFdy(p)));
	return dot(n, p) > 0.0 ? -n : n;
}

// How much a shadow darkens a polygon lit by its artist: all where it faces the sun, fading out as it turns away (it is
// in its own shadow, which terrain does not cast on terrain: a shadow across it stood out).
float sunFacing(vec3 p)
{
	return smoothstep(-0.25, 0.1, dot(seenNormal(p), u_sun.xyz));
}

float sunVisible(vec3 p, float object)
{
	if (u_shadow.x < 0.5)
		return -1.0;
	vec3 n = seenNormal(p);
	vec3 s = u_sun.xyz;
	float dist = length(p);
	// No object shadows itself and terrain is not among the triangles (the heights are, rtTerrain): a hair's breadth is
	// all a hit must be away.
	vec3 o = p + n * (0.002 * dist + 0.002);
	float tMin = 0.0005 * dist;
	float reach = u_heightSize.w > 0.0 ? u_heightSize.w : 1e30;
	return rtOccluded(o, s, tMin, tMin, object, reach) || rtTerrain(o, s) ? 0.0 : 1.0;
}

// Ambient occlusion (lighting "ray traced + AO"): how open the half space over p is, 0..1, from 4 short rays around the
// normal n, turned by spin (a noise of the pixel: the blur of the shadows, modern_dev.c, smooths it). Other objects within
// 1.5 units close it, and the ground: around terrain, from 0.75 to 4 units out (nearer its own triangles would, as with the
// sun, rtTerrain).
float rtAmbient(vec3 p, vec3 n, float object, float spin)
{
	vec3 t = normalize(abs(n.y) < 0.9 ? cross(n, vec3(0.0, 1.0, 0.0)) : cross(n, vec3(1.0, 0.0, 0.0)));
	vec3 b = cross(n, t);
	float dist = length(p);
	bool terrain = u_shadow.w > 0.5;
	float reach = terrain ? 4.0 : 1.5;
	vec3 o = p + n * (0.002 * dist + 0.002);
	float tMin = 0.0005 * dist;
	float open = 0.0;
	for (int i = 0; i < 4; i++) {
		float a = spin + float(i) * 1.5707963;
		float r = (i == 0 || i == 2) ? 0.5 : 0.85;   // how far from the normal it leans: sine of its angle
		vec3 d = normalize(n * sqrt(1.0 - r * r) + (t * cos(a) + b * sin(a)) * r);
		bool hit = rtOccluded(o, d, tMin, tMin, object, reach) || rtTerrainNear(o, d, terrain ? 0.75 : 0.05, reach);
		open += hit ? 0.0 : 0.25;
	}
	return open;
}
