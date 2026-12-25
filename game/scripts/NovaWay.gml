// Where a page is asked to go, by the cross, a stick, the keys or the cross on the glass: {x, y}, of which at least one is 0. Every page asks this
// once in each step instead of the four directions, because a thumb often touches two of them and means only one (library/page_way.h).
//
// In a list y is another row, and x changes what stands in the row: up and down win. In a grid the direction that was pressed last wins.

function NovaWay(grid = false) {
    static ways = [{x: 0, y: 0}, {x: 1, y: 0}, {x: 0, y: -1}, {x: -1, y: 0}, {x: 0, y: 1}];
    static buttons = ["menu_input", "nova_confirm", "nova_back", "sword", "action", "item"];
    var thumb = input_xy("left", "right", "up", "down", 0, true);
    return ways[NovaWay_To(thumb.x, thumb.y, input_check_pressed(["left", "right"]), input_check_pressed(["up", "down"]), input_check_pressed(buttons), grid)];
}
