EnterHouse();
RunDue();
NovaNet_Step(Frame);
if (global.NovaOpenGame != undefined) NovaOpen_Watch();
GoThrough();
NovaBench_Tell();
NovaStatue_Watch(Frame);
NovaFloorTold_Watch();
ShowAct();
Trace();

// In the workshop the same room can hold a key chest or a wrapped gift.
if (Frame >= 242 && variable_global_exists("NovaWorkshop") && instance_exists(oLink)) {
    if (variable_global_exists("NovaWorkshopSprite")) {
        with (oItem_Treasure) sprite_index = global.NovaWorkshopSprite;
    }
    if (variable_global_exists("NovaWorkshopMove") && global.NovaWorkshopMove != 0) {
        var want = oLink.y + 32 * global.NovaWorkshopMove;
        var before = { x: oLink.x, y: oLink.y, level: oLink.FloorLevel };
        if (!StandNear(global.CurrentRoom, oLink.x, want, 0)) {
            with (oLink) { x = before.x; y = before.y; FloorLevel = before.level; }
        }
        global.NovaWorkshopMove = 0;
    }
}
