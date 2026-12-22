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
uniform vec4 u_surround[5];   // ModernRt.surround

vec3 surround(float up)   // the colour of the sky or the ground that way, up -1..1
{
	float h = clamp(up, 0.0, 1.0) * 3.0;
	vec3 sky = mix(u_surround[1].xyz, u_surround[2].xyz, clamp(h, 0.0, 1.0));
	sky = mix(sky, u_surround[3].xyz, clamp(h - 1.0, 0.0, 1.0));
	sky = mix(sky, u_surround[4].xyz, clamp(h - 2.0, 0.0, 1.0));
	return mix(u_surround[0].xyz, sky, smoothstep(-0.2, 0.1, up));
}

// How much of it is metal.
float metalOf(vec3 surface)
{
	float most = max(surface.x, max(surface.y, surface.z));
	float least = min(surface.x, min(surface.y, surface.z));
	return (1.0 - smoothstep(0.2, 0.5, (most - least) / max(most, 0.01))) * smoothstep(0.08, 0.3, most);
}

// A light's highlight: a small bright one, and on metal a wide one that makes a flat panel flash as it turns.
float glintOf(vec3 L, vec3 V, vec3 N, float metal)
{
	float NL = dot(N, L);
	if (NL <= 0.0)
		return 0.0;
	float NH = max(dot(N, normalize(L + V)), 0.0);
	return smoothstep(0.0, 0.2, NL) * (mix(0.15, 0.7, metal) * pow(NH, mix(20.0, 50.0, metal)) + 0.3 * metal * pow(NH, 8.0));
}

// What is mirrored: xyz its colour, w how much of it, instead of the surface's own. up: the way the reflection goes, -1..1.
vec4 mirrorOf(vec3 surface, float metal, float up, float NV)
{
	float most = max(surface.x, max(surface.y, surface.z));
	float edge = pow(1.0 - clamp(NV, 0.0, 1.0), 5.0);
	vec3 tint = mix(vec3_splat(1.0), surface / max(most, 0.01) * (0.55 + 0.6 * most), metal);   // the panel lines stay
	return vec4(surround(up) * tint, mix(0.04 + 0.25 * edge, 0.35 + 0.4 * edge, metal));
}

// sunGlint: the highlights of the directional lights, which a shadow takes; other: those of the other lights.
void shine(float lrow, vec3 pos, vec3 normal, vec3 surface, out vec3 sunGlint, out vec3 other, out vec4 mirror)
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
	N = normalize(N - min(dot(N, V), 0.0) * V);
	float metal = metalOf(surface);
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
		vec3 glint = min(lightTexel(row, 5 + i * 4).xyz * scale, vec3_splat(1.0)) * (att * glintOf(L, V, N, metal));
		if (t.x < 1.5)
			sunGlint += glint;
		else
			other += glint;
	}
	vec3 R = reflect(-V, N);
	vec3 W = vec3(dot(r0.xyz, R), dot(r1.xyz, R), dot(r2.xyz, R));   // y is down in the world
	mirror = mirrorOf(surface, metal, -W.y / max(length(W), 0.0001), dot(N, V));
}

uniform vec4 u_up;   // ModernDraw.up

// The same for a model with its light painted in: it has no normals, so each face is flat, and only the sun glints.
void shinePainted(vec3 pos, vec3 surface, out vec3 sunGlint, out vec4 mirror)
{
	vec3 V = -normalize(pos);
	vec3 N = seenNormal(pos);
	float metal = metalOf(surface);
	sunGlint = u_shadow.x > 0.5 ? vec3_splat(0.5 * glintOf(u_sun.xyz, V, N, metal)) : vec3_splat(0.0);
	mirror = mirrorOf(surface, metal, dot(reflect(-V, N), u_up.xyz), dot(N, V));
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
	if (v_lrow > -0.5) {
		vec3 base = floor(v_color0.xyz * 255.0 + 0.5);
#ifdef MODERN_MRT
		vec3 lit = floor(shadeLights(base, v_lpos, v_lnormal, v_lrow, 1.0));
		if (sun > -0.5 && sun < 1.0) {
			vec3 unlit = floor(shadeLights(base, v_lpos, v_lnormal, v_lrow, sun));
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
	vec4 texel = texture2D(s_texture, v_texcoord0);
	vec3 color = u_env.x < 0.5 ? vertex.xyz : (u_env.x < 1.5 ? texel.xyz : texel.xyz * vertex.xyz);
	float alpha = u_env.y < 0.5 ? vertex.w : (u_env.y < 1.5 ? texel.w : texel.w * vertex.w);
	if (u_env.z > 0.5 && alpha <= 0.0)
		discard;
#ifdef MODERN_MRT
	if (u_lightMode.z > 0.5) {
		vec3 surface = u_env.x < 0.5 ? v_color0.xyz : texel.xyz;
		vec3 sunGlint;
		vec3 other = vec3_splat(0.0);
		vec4 mirror;
		if (v_lrow > -0.5)
			shine(v_lrow, v_lpos, v_lnormal, surface, sunGlint, other, mirror);
		else
			shinePainted(v_vpos.xyz, surface, sunGlint, mirror);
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
