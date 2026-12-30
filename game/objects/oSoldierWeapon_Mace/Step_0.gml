if(global.Paused) exit;
// A soldier asleep in the next room still has an id. Only let go of a mace that outlived him.
if(!instance_exists(SoldierInst) && is_undefined(variable_instance_get(SoldierInst, "id"))){
	instance_destroy();
	exit;
}

if(SoldierInst.State == EnemyState.OnFire || SoldierInst.State == EnemyState.Frozen || SoldierInst.State == EnemyState.Stone || SoldierInst.StopWatch){
	CanHurtLinkWhenSoldierHurt = false;
	exit;
}

if(SpinContract){
	SpinDist -= SpinExtendSpeed;
	if(SpinDist <= 0){
		SpinDist = 0;
		SpinContract = false;
		with(SoldierInst){
			alarm[3] = IdleDelay;
		}
	}
}

if(SpinExtend){
	SpinDist += SpinExtendSpeed;
	if(SpinDist >= SpinDistEnd){
		SpinDist = SpinDistEnd;
		SpinExtend = false;
		SpinContract = true;
	}
}

Spin = SpinDist != 0;
SpinAngle = (SpinAngle + SpinSpeed) mod 360;

layer = (Spin ? global.LayerID_ObjsHighest : IdleLayer);
