$input a_position, a_color0, a_color1, a_texcoord0
$output v_color0, v_fog, v_texcoord0

// The game's vertices as the Direct3D 6 backend makes them (D3DTLVERTEX): already projected, x,y in pixels,
// z 0..1, w = 1/w, colour, fog in the alpha of the second colour (1 = none), texture coordinates.
#include <bgfx_shader.sh>

uniform vec4 u_screen; // 2/width, 2/height; z,w: depth = z * u_screen.z + u_screen.w (OpenGL's is -1..1)

void main()
{
	float w = 1.0 / a_position.w;
	vec3 p = vec3(a_position.x * u_screen.x - 1.0, 1.0 - a_position.y * u_screen.y,
	              a_position.z * u_screen.z + u_screen.w);
	gl_Position = vec4(p * w, w);   // back to clip space, so that the texture stays perspective-correct
	v_color0 = a_color0.zyxw;       // stored B,G,R,A
	v_fog = a_color1.w;
	v_texcoord0 = a_texcoord0;
}
