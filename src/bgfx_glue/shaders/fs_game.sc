$input v_color0, v_fog, v_texcoord0, v_lpos, v_lnormal, v_lrow

// The texture stage, alpha test and fog of the Direct3D 6 backend (d3d_exec.c); lighting per pixel (lighting.sh) when the
// vertex shader left it to us (v_lrow >= 0).
#include <bgfx_shader.sh>
#include "lighting.sh"

SAMPLER2D(s_texture, 0);
uniform vec4 u_env;      // x colour, y alpha: 0 vertex, 1 texture, 2 both multiplied; z 1 = drop alpha 0; w 1 = fog
uniform vec4 u_fogColor;

void main()
{
	vec4 vertex = v_color0;
	if (v_lrow > -0.5)
		vertex.xyz = floor(shadeLights(floor(v_color0.xyz * 255.0 + 0.5), v_lpos, v_lnormal, v_lrow)) / 255.0;
	vec4 texel = texture2D(s_texture, v_texcoord0);
	vec3 color = u_env.x < 0.5 ? vertex.xyz : (u_env.x < 1.5 ? texel.xyz : texel.xyz * vertex.xyz);
	float alpha = u_env.y < 0.5 ? vertex.w : (u_env.y < 1.5 ? texel.w : texel.w * vertex.w);
	if (u_env.z > 0.5 && alpha <= 0.0)
		discard;
	if (u_env.w > 0.5)
		color = mix(u_fogColor.xyz, color, v_fog);
	gl_FragColor = vec4(color, alpha);
}
