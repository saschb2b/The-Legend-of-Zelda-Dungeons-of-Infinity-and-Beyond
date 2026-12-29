// Coarse blocks, wide as a part of the picture. In hot rooms all of it goes through here, with HDR also what is brighter than white.

varying vec2 v_vTexcoord;

uniform float mosaic_size;  // blocks from left to right
uniform float mosaic_first; // the picture begins there. A block that begins before that has nothing to show

void main()
{
	vec2 Block = vec2(1.0, 1.7777777) / mosaic_size;
	vec2 place = v_vTexcoord - mod(v_vTexcoord, Block);
	gl_FragColor = texture2D(gm_BaseTexture, place.x < mosaic_first ? v_vTexcoord : place);
}
