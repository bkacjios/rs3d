// The body of fs_game.sc and fs_scene.sc: the texture stage, alpha test and fog of the Direct3D 6 backend (d3d_exec.c);
// lighting per pixel (lighting.sh) when the vertex shader left it to us (v_lrow >= 0); ray-traced sun shadows
// (raytrace.sh); fog by the depth (v_fog) or by the distance from the eye.
//
// With MODERN_MRT (fs_scene.sc, the 3D picture) the shadows are not drawn here: a second picture gets how much darker the
// pixel is in them, for modern_dev.c to blur and multiply the picture with. A blended polygon takes its share of what is
// under it out of that picture (modern_dev.c's blend), so that the HUD and smoke are not darkened.
#include <bgfx_shader.sh>
#include "lighting.sh"
#include "raytrace.sh"

SAMPLER2D(s_texture, 0);
uniform vec4 u_env;      // x colour, y alpha: 0 vertex, 1 texture, 2 both multiplied; z 1 = drop alpha 0; w 1 = fog
uniform vec4 u_fogColor;
uniform vec4 u_fogZ;     // z, w: fog "distance" (ModernDraw.fogZ): where it starts from the eye, 1 / its length; w 0: by
                         // the depth, as the vertex shader worked it out (v_fog)

#ifdef MODERN_MRT
// Reflections (ModernOptions.reflections): highlights of the lights and the level's sky and ground on a lit polygon. The
// game has no maps of what is metal, so the texture says it: grey and not too dark is, colours are paint, black is rubber.
// modern_maps.c works that out for a whole texture, with its relief and how smooth it is; where there is no such map (yet),
// metalOf does for the pixel alone.
uniform vec4 u_surround[5];   // ModernRt.surround
SAMPLER2D(s_maps, 7);

struct Skin {
	vec3 lean;     // what the relief adds to the normal that points out of the surface
	float metal;
	float gloss;   // 0 dull .. 1 glass
};

vec3 surround(float up, float gloss)   // the colour of the sky or the ground that way, up -1..1; a dull surface blurs the horizon
{
	float h = clamp(up, 0.0, 1.0) * 3.0;
	vec3 sky = mix(u_surround[1].xyz, u_surround[2].xyz, clamp(h, 0.0, 1.0));
	sky = mix(sky, u_surround[3].xyz, clamp(h - 1.0, 0.0, 1.0));
	sky = mix(sky, u_surround[4].xyz, clamp(h - 2.0, 0.0, 1.0));
	float soft = 0.5 * (1.0 - gloss);
	return mix(u_surround[0].xyz, sky, smoothstep(-0.1 - soft, 0.05 + soft, up));
}

// How much of it is metal.
float metalOf(vec3 surface)
{
	float most = max(surface.x, max(surface.y, surface.z));
	float least = min(surface.x, min(surface.y, surface.z));
	return (1.0 - smoothstep(0.2, 0.5, (most - least) / max(most, 0.01))) * smoothstep(0.08, 0.3, most);
}

// pos: the place, in the space the normal is in. Where u and v grow on the surface comes from the pixels beside this one.
Skin skinOf(vec3 pos, vec3 eye, vec2 uv, vec3 surface)
{
	Skin s;
	s.lean = vec3_splat(0.0);
	s.metal = metalOf(surface);
	s.gloss = 0.5;
	vec3 px = dFdx(pos);
	vec3 py = dFdy(pos);
	vec2 ux = dFdx(uv);
	vec2 uy = dFdy(uv);
	if (u_lightMode.w < 0.5)
		return s;
	vec4 map = texture2D(s_maps, uv);
	s.metal = map.z;
	s.gloss = map.w;
	vec3 N = cross(px, py);
	float size = length(N);
	N /= max(size, 1e-20);
	N = dot(N, eye - pos) < 0.0 ? -N : N;
	float side = dot(N, cross(px, py)) < 0.0 ? -1.0 : 1.0;
	vec3 a = cross(py, N) * side;
	vec3 b = cross(N, px) * side;
	vec3 T = a * ux.x + b * uy.x;
	vec3 B = a * ux.y + b * uy.y;
	float most = max(dot(T, T), dot(B, B));
	if (size <= 1e-20 || most <= 1e-30)
		return s;
	most = inversesqrt(most);
	vec2 n = (map.xy * 255.0 - 127.5) / 127.0;
	n *= step(0.012, abs(n));   // 127 and 128 are flat
	vec3 bent = T * (n.x * most) + B * (n.y * most) + N * sqrt(max(1.0 - dot(n, n), 0.0));
	s.lean = normalize(bent) - N;
	return s;
}

// A light's highlight: a small bright one, and on metal a wide one that makes a flat panel flash as it turns.
float glintOf(vec3 L, vec3 V, vec3 N, float metal, float gloss)
{
	float NL = dot(N, L);
	if (NL <= 0.0)
		return 0.0;
	float NH = max(dot(N, normalize(L + V)), 0.0);
	float sharp = exp2(3.0 * gloss - 1.5);   // 1 at a half
	float bright = mix(0.15, 0.7, metal) * mix(0.35, 1.65, gloss) + 0.5 * smoothstep(0.8, 1.0, gloss) * (1.0 - metal);
	return smoothstep(0.0, 0.2, NL) * (bright * pow(NH, mix(20.0, 50.0, metal) * sharp) + 0.3 * metal * pow(NH, 8.0));
}

// What is mirrored: xyz its colour, w how much of it, instead of the surface's own. up: the way the reflection goes, -1..1.
vec4 mirrorOf(vec3 surface, float metal, float gloss, float up, float NV)
{
	float most = max(surface.x, max(surface.y, surface.z));
	float edge = pow(1.0 - clamp(NV, 0.0, 1.0), 5.0);
	vec3 tint = mix(vec3_splat(1.0), surface / max(most, 0.01) * (0.55 + 0.6 * most), metal);   // the panel lines stay
	float glass = smoothstep(0.8, 1.0, gloss) * (1.0 - metal);
	float much = mix(0.04 + 0.25 * edge, 0.35 + 0.4 * edge, metal) * mix(0.5, 1.5, gloss) + glass * (0.08 + 0.4 * edge);
	return vec4(surround(up, gloss) * tint, min(much, 0.9));
}

// sunGlint: the highlights of the directional lights, which a shadow takes; other: those of the other lights.
void shine(float lrow, vec3 pos, vec3 normal, vec3 surface, Skin skin, out vec3 sunGlint, out vec3 other, out vec4 mirror)
{
	int row = int(lrow + 0.5);
	vec4 head = lightTexel(row, 1);
	sunGlint = vec3_splat(0.0);
	other = vec3_splat(0.0);
	mirror = vec4_splat(0.0);
	if (head.y < 0.5)
		return;
	vec4 r0 = lightTexel(row, 130);   // LIGHT_GPU_EYE
	vec4 r1 = lightTexel(row, 131);
	vec4 r2 = lightTexel(row, 132);
	vec3 V = normalize(vec3(r0.w, r1.w, r2.w) - pos);
	vec3 N = -normalize(normal);   // the game's normals point inward
	// Many of the crafts' normals (falcon, xwing, awing...) are not their faces' at all, up to 90 degrees off: a panel on
	// top mirrored the ground, a dark wedge beside bright ones. Where they are that far off, the face's own.
	vec3 face = cross(dFdx(pos), dFdy(pos));
	face /= max(length(face), 1e-20);
	face = dot(face, V) < 0.0 ? -face : face;
	N = normalize(mix(face, N, smoothstep(0.5, 0.8, dot(N, face))));
	N = normalize(N + skin.lean);
	N = normalize(N - min(dot(N, V), 0.0) * V);
	float metal = skin.metal;
	float scale = min(lightTexel(row, 0).y, 1.0);
	int count = int(head.x);
	for (int i = 0; i < 32; i++) {
		if (i >= count)
			break;
		vec4 t = lightTexel(row, 2 + i * 4);
		if (t.x < 0.5)
			continue;
		vec3 L;
		float att = 1.0;
		if (t.x < 1.5) {
			L = -normalize(lightTexel(row, 4 + i * 4).xyz);
		} else {
			vec3 diff = pos - lightTexel(row, 3 + i * 4).xyz;
			float len = max(length(diff), 0.0001);
			L = -diff / len;
			if ((t.w > 0.5 && len >= t.y) || (t.x > 2.5 && dot(diff / len, lightTexel(row, 4 + i * 4).xyz) < t.z))
				continue;
			if (t.w > 0.5)
				att = (t.y - len) / t.y;
		}
		vec3 glint = min(lightTexel(row, 5 + i * 4).xyz * scale, vec3_splat(1.0)) * (att * glintOf(L, V, N, metal, skin.gloss));
		if (t.x < 1.5)
			sunGlint += glint;
		else
			other += glint;
	}
	vec3 R = reflect(-V, N);
	vec3 W = vec3(dot(r0.xyz, R), dot(r1.xyz, R), dot(r2.xyz, R));   // y is down in the world
	mirror = mirrorOf(surface, metal, skin.gloss, -W.y / max(length(W), 0.0001), dot(N, V));
}

uniform vec4 u_up;   // ModernDraw.up

// The same for a model with its light painted in: it has no normals, so each face is flat, and only the sun glints.
// relief: how much lighter or darker its leaning to the light makes the painted one; without a sun, light from above.
void shinePainted(vec3 pos, vec3 surface, Skin skin, out vec3 sunGlint, out vec4 mirror, out float relief)
{
	vec3 V = -normalize(pos);
	vec3 N = normalize(seenNormal(pos) + skin.lean);
	float metal = skin.metal;
	vec3 to = normalize((u_shadow.x > 0.5 ? u_sun.xyz : u_up.xyz) + 0.4 * V);
	relief = clamp(1.0 + 1.2 * dot(skin.lean, to), 0.45, 1.6);
	sunGlint = u_shadow.x > 0.5 ? vec3_splat(0.5 * glintOf(u_sun.xyz, V, N, metal, skin.gloss)) : vec3_splat(0.0);
	mirror = mirrorOf(surface, metal, skin.gloss, dot(reflect(-V, N), u_up.xyz), dot(N, V));
}
#endif

void main()
{
	// In the shadow a lit polygon goes without its directional lights; one lit by its artist goes down to the shadow's
	// brightness, in a shadow or turned from the sun.
	float sun = sunVisible(v_vpos.xyz, v_vpos.w);
	vec4 vertex = v_color0;
	float turned = 0.0;   // RE_RT_DEBUG=3: how far it turns from the sun, 0..1
	float dark = 0.0;
	vec4 texel = texture2D(s_texture, v_texcoord0);
	vec3 normal = v_lnormal;
#ifdef MODERN_MRT
	vec3 surface = u_env.x < 0.5 ? v_color0.xyz : texel.xyz;
	Skin skin;
	skin.lean = vec3_splat(0.0);
	skin.metal = 0.0;
	skin.gloss = 0.5;
	if (u_lightMode.z > 0.5) {
		// The eye is in the object's space for a lit polygon (LIGHT_GPU_EYE), else at 0 in view space.
		vec3 eye = vec3_splat(0.0);
		vec3 at = v_vpos.xyz;
		if (u_lightMode.z < 1.5) {
			int row = int(max(v_lrow, 0.0) + 0.5);
			eye = vec3(lightTexel(row, 130).w, lightTexel(row, 131).w, lightTexel(row, 132).w);
			at = v_lpos;
		}
		skin = skinOf(at, eye, v_texcoord0, surface);
		float len = length(normal);   // the game's normals point inward
		if (v_lrow > -0.5 && len > 0.0)
			normal = normalize(normal / len - skin.lean) * len;
	}
#endif
	if (v_lrow > -0.5) {
		vec3 base = floor(v_color0.xyz * 255.0 + 0.5);
#ifdef MODERN_MRT
		vec3 lit = floor(shadeLights(base, v_lpos, normal, v_lrow, 1.0));
		if (sun > -0.5 && sun < 1.0) {
			vec3 unlit = floor(shadeLights(base, v_lpos, normal, v_lrow, sun));
			dark = 1.0 - (unlit.x + unlit.y + unlit.z) / max(lit.x + lit.y + lit.z, 1.0);
		}
		vertex.xyz = lit / 255.0;
#else
		vertex.xyz = floor(shadeLights(base, v_lpos, v_lnormal, v_lrow, max(sun, 0.0) + step(sun, -0.5))) / 255.0;
#endif
	} else if (u_shadow.w > 0.5 && sun > -0.5) {
		// Terrain: the brightness its artist painted in goes (the hue stays; kept in part, it stood out in the shadows as
		// bands), and the sun lights it, over smooth normals (modern_exec.c's DrawHeightmap), its shadows included.
		float lum = dot(vertex.xyz, vec3(0.299, 0.587, 0.114));
		vertex.xyz *= u_sun.w / max(lum, 0.02);
		vec3 n = normalize(v_lnormal);
		if (dot(n, seenNormal(v_vpos.xyz)) < 0.0)
			n = -n;
		// All of it in the shadows' picture (modern_dev.c blurs it): drawn in the full sun, darker by as much as the slope
		// turns from the sun and the shadows take. A slope turned away and a shadow at its foot are then the same there,
		// and the blur draws no edge between them (it did, when the slope's was in its colour).
		float direct = 0.7 * max(dot(n, u_sun.xyz), 0.0);
		turned = 1.0 - direct / 0.7;
		vertex.xyz *= 1.15;
		dark = 1.0 - (0.45 + direct * sun) / 1.15;
#ifndef MODERN_MRT
		vertex.xyz *= 1.0 - dark;
		dark = 0.0;
#endif
	} else if (sun > -0.5) {
		// Lit by its artist: in a shadow it comes down to the brightness of terrain in the shadow (its ambient, 0.45 of
		// the terrain's mean), no darker. What the artist painted as darker already stays as it is: the two meet without
		// an edge, as Source's shadows meet its lightmaps. Turned from the sun, it is in a shadow of its own, as dark: else
		// a cliff's face, painted lighter, stood out from the shadow it casts.
		float lum = max(dot(vertex.xyz, vec3(0.299, 0.587, 0.114)), 0.001);
		float away = 1.0 - smoothstep(-0.15, 0.15, dot(seenNormal(v_vpos.xyz), u_sun.xyz));
		turned = away;
		// u_sun.w < 0: a sun of our own (the hangar's) says how much its shadows take.
		float most = u_sun.w < 0.0 ? -u_sun.w : clamp(1.0 - 0.45 * u_sun.w / lum, 0.0, 0.6);
		dark = most * max(1.0 - sun, away);
#ifndef MODERN_MRT
		vertex.xyz *= 1.0 - dark;
		dark = 0.0;
#endif
	}
	vec3 color = u_env.x < 0.5 ? vertex.xyz : (u_env.x < 1.5 ? texel.xyz : texel.xyz * vertex.xyz);
	float alpha = u_env.y < 0.5 ? vertex.w : (u_env.y < 1.5 ? texel.w : texel.w * vertex.w);
	if (u_env.z > 0.5 && alpha <= 0.0)
		discard;
#ifdef MODERN_MRT
	if (u_lightMode.z > 0.5) {
		vec3 sunGlint;
		float relief = 1.0;
		vec3 other = vec3_splat(0.0);
		vec4 mirror;
		if (v_lrow > -0.5)
			shine(v_lrow, v_lpos, v_lnormal, surface, skin, sunGlint, other, mirror);
		else
			shinePainted(v_vpos.xyz, surface, skin, sunGlint, mirror, relief);
		color = min(color * relief, vec3_splat(1.0));
		color *= 1.0 - mirror.w;   // what it mirrors it does not scatter
		other += mirror.xyz * mirror.w;
		vec3 shaded = min(color * (1.0 - dark) + sunGlint * (sun > -0.5 ? sun : 1.0) + other, vec3_splat(1.0));
		color = min(color + sunGlint + other, vec3_splat(1.0));
		dark = clamp(1.0 - (shaded.x + shaded.y + shaded.z) / max(color.x + color.y + color.z, 0.004), 0.0, 1.0);
	}
#endif
#ifdef MODERN_MRT   // the 3D picture only: fs_game.sc draws it to the screen after
	if (u_lightMode.y > 1.5 && u_lightMode.y < 2.5 && u_shadow.w > 0.5)   // RE_RT_DEBUG=2: no terrain
		discard;
	if (u_lightMode.y > 0.5 && u_lightMode.y < 2.5) {   // RE_RT_DEBUG: red terrain lit here, green lit by its artist, blue by the game's lights
		vec3 tint = vec3(0.25, 1.0, 0.25);
		if (v_lrow > -0.5)
			tint = vec3(0.25, 0.25, 1.0);
		if (u_shadow.w > 0.5)
			tint = vec3(1.0, 0.25, 0.25);
		color = tint * dot(color, vec3(0.299, 0.587, 0.114));
	}
	if (u_lightMode.y > 2.5 && u_lightMode.y < 3.5) {   // RE_RT_DEBUG=3: blue cast shadow, yellow turned away
		float shade = sun > -0.5 ? 1.0 - sun : 0.0;
		color = vec3_splat(0.35 * dot(color, vec3(0.299, 0.587, 0.114)) + 0.15) + shade * vec3(0.0, 0.1, 0.8) +
		        turned * vec3(0.7, 0.55, 0.0);
		dark = 0.0;
	}
	if (u_lightMode.y > 3.5 && u_lightMode.y < 4.5)   // RE_RT_DEBUG=4: white, for the shadows' darkness alone
		color = vec3_splat(1.0);
#endif
	// Fog by the depth, as Direct3D 6 has it, is the same over a plane across the view: turning the eye, what was in
	// the fog straight ahead comes out of it at the edge of the picture. By the distance from the eye it stays.
	float fog = 1.0;
	if (u_env.w > 0.5) {
		fog = v_fog;
		if (u_fogZ.w > 0.0 && v_vpos.z != 0.0)
			fog = clamp(1.0 - (length(v_vpos.xyz) - u_fogZ.z) * u_fogZ.w, 0.0, 1.0);
		color = mix(u_fogColor.xyz, color, fog);
		dark *= fog;
	}
#ifdef MODERN_MRT
	gl_FragData[0] = vec4(color, alpha);
	// g: how far away, on a log scale (fs_post.sc's blur keeps to the pixels as far): 0 for what has no place; b: its
	// next 8 bits (in 8 bits alone a model far away and the ground behind it were as far)
	float far = clamp(log2(length(v_vpos.xyz) * 16.0 + 1.0) / 20.0, 0.0, 1.0) * 255.0;
	// Blended, it takes the darkness under it out as much as its alpha (modern_dev.c); a soft edge, mostly see-through,
	// keeps it: else the ground behind a model's edge lost its shadow, a light ring a pixel or two wide. Solid, the
	// ambient occlusion (fs_post.sc) takes as much of it as the fog leaves.
	gl_FragData[1] = vec4(dark, floor(far) / 255.0, fract(far), smoothstep(0.5, 1.0, alpha) * fog);
#else
	gl_FragColor = vec4(color, alpha);
#endif
}
