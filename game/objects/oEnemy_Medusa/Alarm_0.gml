if(global.Paused || StopWatch || State == EnemyState.Stone || State == EnemyState.Frozen){
	alarm[0] = 1; //stay armed, otherwise it never shoots again afterwards
	exit;
}

if(!oLink.Cape) Enemy_ShootRedBall(ShootX, ShootY);

alarm[0] = ShootDelay;
