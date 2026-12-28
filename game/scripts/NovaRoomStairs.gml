// The stairs inside of a room. While something throws him back they are closed, or he would land in the middle of them (LinkBounceBack). His clock opens them
// again (oLink, Alarm 2). But it stops when he falls, and where a page or a star has come over him it used to do nothing.
// Of two each closes and opens those of his room only. If his friend is thrown back there as well, right now, they open with him.
function NovaRoomStairs_Open() {
    var friend = NovaParty_Other();
    if (friend != noone && friend.BounceBack && friend.alarm[2] > 0 && NovaParty_IsHere(friend)) return;
    with (oWall) if (IsStairs && NovaParty_IsHere(id)) BlockLink = false;
}
