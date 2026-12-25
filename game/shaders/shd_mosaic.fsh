// Coarse blocks, wide as a part of the picture. In hot rooms all of it goes through here, with HDR also what is brighter than white.

varying vec2 v_vTexcoord;

uniform float mosaic_size;  // blocks from left to right

void main()
{
	vec2 Block = vec2(1.0, 1.7777777) / mosaic_size;
	gl_FragColor = texture2D(gm_BaseTexture, v_vTexcoord - mod(v_vTexcoord, Block));
}
