$input v_color0, v_fog, v_texcoord0, v_lpos, v_lnormal, v_lrow, v_vpos

// The sun shadows' second picture (game_fs.sh), after the 3D picture: u_post.x 1 blurs it along u_post.yz (a texel),
// 2 gives what to multiply the 3D picture with, 3 copies it.
#include <bgfx_shader.sh>

SAMPLER2D(s_texture, 0);
SAMPLER2D(s_mask, 4);   // u_post.x 2: the unblurred picture at the full size (a copy: u_post.x 3 makes it)
uniform vec4 u_post;

// How far away a pixel of the picture is (game_fs.sh: g and its next 8 bits in b).
float farOf(vec4 c)
{
	return c.y + c.z / 255.0;
}

void main()
{
	if (u_post.x < 1.5) {
		// Only the pixels about as far away as this one (g, game_fs.sh) count: a droid in front of a shadow does not
		// light a ring of it, nor the shadow darken the droid's edge.
		vec2 step = u_post.yz;
		vec4 c = texture2D(s_texture, v_texcoord0);
		float far = farOf(c);
		float d = c.x * 0.227027;
		float sum = 0.227027;
		float w[4];
		w[0] = 0.1945946; w[1] = 0.1216216; w[2] = 0.054054; w[3] = 0.016216;
		for (int i = 0; i < 4; i++) {
			vec2 s = step * float(i + 1);
			vec4 a = texture2D(s_texture, v_texcoord0 + s);
			vec4 b = texture2D(s_texture, v_texcoord0 - s);
			float wa = w[i] * clamp(1.0 - abs(farOf(a) - far) * 200.0, 0.0, 1.0);
			float wb = w[i] * clamp(1.0 - abs(farOf(b) - far) * 200.0, 0.0, 1.0);
			d += a.x * wa + b.x * wb;
			sum += wa + wb;
		}
		gl_FragColor = vec4(d / sum, c.y, c.z, 1.0);
	} else if (u_post.x > 2.5) {
		gl_FragColor = texture2D(s_texture, v_texcoord0);
	} else {
		// The blurred picture is half the size: of its four texels around this pixel, only those about as far away count
		// (as in the blur), else a model's edge took the darkness or the light of the ground behind it, a ring a pixel
		// wide. u_post.yz: a texel of the blurred picture. None as far: the pixel's own darkness, unblurred.
		vec4 own = texture2D(s_mask, v_texcoord0);
		float far = farOf(own);
		vec2 at = v_texcoord0 / u_post.yz - 0.5;
		vec2 f = fract(at);
		vec2 base = (floor(at) + 0.5) * u_post.yz;
		float d = 0.0;
		float sum = 0.0;
		for (int i = 0; i < 4; i++) {
			vec2 o = vec2(float(i - (i / 2) * 2), float(i / 2));
			vec4 s = texture2D(s_texture, base + o * u_post.yz);
			float w = mix(1.0 - f.x, f.x, o.x) * mix(1.0 - f.y, f.y, o.y);
			w *= clamp(1.0 - abs(farOf(s) - far) * 200.0, 0.0, 1.0);   // stricter than the blur: within about 7%
			d += s.x * w;
			sum += w;
		}
		d = sum > 0.001 ? d / sum : own.x;
		gl_FragColor = vec4(1.0 - d, 1.0 - d, 1.0 - d, 1.0);
	}
}
