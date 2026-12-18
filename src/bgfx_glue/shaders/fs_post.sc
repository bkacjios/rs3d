$input v_color0, v_fog, v_texcoord0, v_lpos, v_lnormal, v_lrow, v_vpos

// The sun shadows' second picture (game_fs.sh), after the 3D picture: u_post.x 1 blurs it along u_post.yz (a texel),
// 2 gives what to multiply the 3D picture with.
#include <bgfx_shader.sh>

SAMPLER2D(s_texture, 0);
uniform vec4 u_post;

void main()
{
	if (u_post.x < 1.5) {
		// Only the pixels about as far away as this one (g, game_fs.sh) count: a droid in front of a shadow does not
		// light a ring of it, nor the shadow darken the droid's edge.
		vec2 step = u_post.yz;
		vec4 c = texture2D(s_texture, v_texcoord0);
		float d = c.x * 0.227027;
		float sum = 0.227027;
		float w[4];
		w[0] = 0.1945946; w[1] = 0.1216216; w[2] = 0.054054; w[3] = 0.016216;
		for (int i = 0; i < 4; i++) {
			vec2 s = step * float(i + 1);
			vec2 a = texture2D(s_texture, v_texcoord0 + s).xy;
			vec2 b = texture2D(s_texture, v_texcoord0 - s).xy;
			float wa = w[i] * clamp(1.0 - abs(a.y - c.y) * 50.0, 0.0, 1.0);
			float wb = w[i] * clamp(1.0 - abs(b.y - c.y) * 50.0, 0.0, 1.0);
			d += a.x * wa + b.x * wb;
			sum += wa + wb;
		}
		gl_FragColor = vec4(d / sum, c.y, 0.0, 1.0);
	} else {
		float d = texture2D(s_texture, v_texcoord0).x;
		gl_FragColor = vec4(1.0 - d, 1.0 - d, 1.0 - d, 1.0);
	}
}
