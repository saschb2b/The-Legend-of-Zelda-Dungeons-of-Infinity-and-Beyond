ds_list_destroy(CollidedObjList);
ds_list_destroy(CollidedWallList);
instance_destroy(HitBox);

if(!NovaParty_IsOn() && sprite_exists(global.LinkSpr_Stand_Down)) LinkSprites_Destroy(); //whoever steps back leaves them to his friend
