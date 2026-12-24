/// @description flash delay
if(NovaHD_On()){
	//The HD-2D view lets her fade
	visible = true;
	image_alpha = max(image_alpha - FlashDelay / DestroyDelay, 0);
}else{
	visible = !visible
	image_alpha = 1;
}
alarm[2] = FlashDelay;
