// light_ShadeVertices (hal/light.c) for one place: the sums of the lights in the row of s_lights that light_PackForGpu
// filled, applied to a colour of 0..255. Without the original's cache per normal (see modern_exec.c).
SAMPLER2D(s_lights, 1);
uniform vec4 u_lightMode;   // y RE_RT_DEBUG, z ModernDraw.shiny: shine (game_fs.sh), w 1 its texture has maps; x: MODERN_LIGHT_* (1 per vertex, 2 per pixel, 3 per pixel with sun shadows)

vec4 lightTexel(int row, int x)
{
	return texelFetch(s_lights, ivec2(x, row), 0);
}

// sun: how much of the directional lights reaches the place (ray-traced shadows), 1 without them.
vec3 shadeLights(vec3 color, vec3 pos, vec3 n, float rowF, float sun)
{
	int row = int(rowF + 0.5);
	vec4 sh = lightTexel(row, 0);   // ambient, diffuse and glow scale, the glow's curve
	int count = int(lightTexel(row, 1).x);
	vec3 A = vec3_splat(0.0);
	vec3 B = vec3_splat(0.0);
	vec3 C = vec3_splat(0.0);
	for (int i = 0; i < 32; i++) {
		if (i >= count)
			break;
		vec4 t = lightTexel(row, 2 + i * 4);   // type, rangeXf, cosHalfCone, has a range
		vec3 col = lightTexel(row, 5 + i * 4).xyz;
		if (t.x < 0.5) {
			A += col;
			continue;
		}
		float att = 1.0;
		float d;
		if (t.x < 1.5) {
			d = dot(lightTexel(row, 4 + i * 4).xyz, n) * sun;
			if (!(d > 0.0))
				continue;
		} else {
			vec3 diff = pos - lightTexel(row, 3 + i * 4).xyz;
			float len = length(diff);
			if (!(len > 0.0))
				continue;
			diff = diff / len;
			if (t.w > 0.5 && !(len < t.y))
				continue;
			d = dot(diff, n);
			if (!(d > 0.0))
				continue;
			if (t.x > 2.5 && dot(diff, lightTexel(row, 4 + i * 4).xyz) < t.z)
				continue;
			if (t.w > 0.5)
				att = (t.y - len) / t.y;
		}
		B += (att * d) * col;
		float e = d / ((sh.w - d * sh.w) + d);
		C += (att * e) * col;
	}
	vec3 k = A * sh.x + B * sh.y;
	vec3 o = color * mix(k, vec3_splat(1.0), step(vec3_splat(1.0), k));
	if (sh.z != 0.0)
		o = min(o + C * (sh.z * 255.0), vec3_splat(255.0));
	return o;
}
