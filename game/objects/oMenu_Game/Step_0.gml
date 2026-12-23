Link_PauseHitFlashingTimer();

if(Quitting){
	exit;
}

if(Open){
	Alpha += AlphaSpeed;
	if(Alpha >= 1){
		Alpha = 1;
		Open = false;
	}
	exit;
}

if(Close){
	Alpha -= AlphaSpeed;
	if(Alpha <= 0){
		instance_destroy(id);
	}
	exit;
}

NovaPause_Step();
