// The game of chess over the HD-2D picture: the board as large as the page, the pieces as small bodies on it, and beside it who plays
// against Link and what is said, or below it in a high window, where the board is larger. The rules and the buttons are the author's, in
// oChessBoard and __Chess.gml. The flat view has his board.

#macro NovaChessBoard 136  // its picture: a rim of 4 pixels and squares of 16
#macro NovaChessHigher 150 // so much higher the page may be in a high window. With less than 70 the board would not get larger

function NovaChess_Square(view, column, row) { return {x: view.x + (4 + column * 16) * view.scale, y: view.y + (4 + (7 - row) * 16) * view.scale, size: 16 * view.scale}; }

function NovaChess_DrawSquare(view, square, colour, alpha) {
    var place = NovaChess_Square(view, square[0], square[1]);
    NovaUI_Fill(place.x, place.y, place.size, place.size, colour, alpha);
}

// His picture of the board as inlaid work
function NovaChess_DrawWood(view) {
    shader_set(shd_NovaBoard);
    shader_set_uniform_f(shader_get_uniform(shd_NovaBoard, "u_Place"), view.x, view.y, view.scale);
    shader_set_uniform_f(shader_get_uniform(shd_NovaBoard, "u_Pixels"), view.scale * global.NovaUI.pixels);
    draw_sprite_ext(sprite_index, 0, view.x + sprite_get_xoffset(sprite_index) * view.scale, view.y + sprite_get_yoffset(sprite_index) * view.scale, view.scale, view.scale, 0, c_white, global.NovaUI.alpha);
    shader_reset();
}

function NovaChess_DrawBoard(view) {
    var size = NovaChessBoard * view.scale;
    NovaUI_Panel(view.x - 4, view.y - 4, size + 8, size + 8);
    NovaChess_DrawWood(view);
    if (FromSquare[0] >= 0) NovaChess_DrawSquare(view, FromSquare, NovaGold, 0.28);
    if (ToSquare[0] >= 0) NovaChess_DrawSquare(view, ToSquare, NovaGold, 0.42);
    var plays = Status == ChessStatus.Playing && global.Chess_Player == Player.Human;
    if (plays && array_length(piece_selected) > 0) {
        NovaChess_DrawSquare(view, piece_selected, #60E0A0, 0.45);
        for (var i = 0; i < array_length(array_can_capture); i++) NovaChess_DrawSquare(view, array_can_capture[i], #E05050, 0.45);
        for (var i = 0; i < array_length(array_can_move); i++) {
            var way = NovaChess_Square(view, array_can_move[i][0], array_can_move[i][1]);
            NovaUI_Fill(way.x + way.size * 0.34, way.y + way.size * 0.34, way.size * 0.32, way.size * 0.32, #10583C, 0.8, 2.5);
            NovaUI_DrawLight(way.x + way.size / 2 - 3, way.y + way.size / 2 - 3, 6, 6, 0, 0, #80F0B8, #60E0A0, 0.5, 1);
        }
    }
    for (var row = 7; row >= 0; row--) {
        for (var column = 0; column < 8; column++) {
            var piece = global.Board[column][row];
            if (piece == 0) continue;
            var place = NovaChess_Square(view, column, row);
            NovaStage_Shade(place.x + place.size / 2, place.y + place.size * 0.86, place.size * 0.9, 0.5, 0.32);
            NovaUI_Sprite(sChessPiece, 6 + piece, place.x + view.scale, place.y + view.scale, view.scale, 1, c_white, 0.5);
        }
    }
    if (!plays) return;
    for (var i = 0; i < 8; i++) {
        var first = NovaChess_Square(view, 0, 7 - i);
        NovaTap_Squares(i, NovaTap_At(first.x, first.y, first.size * 8, first.size));
    }
    var chosen = NovaChess_Square(view, SelectionX, 7 - SelectionY);
    NovaMenu_Cursor(chosen.x, chosen.y, chosen.size, chosen.size);
}

// Whole pixels of the screen for one of the board, in the middle of its room
function NovaChess_View(more) {
    var pixels = global.NovaUI.pixels, room = more > 0 ? 210 + more : 258, scale = max(1, floor(room * pixels / NovaChessBoard)) / pixels, free = room - NovaChessBoard * scale;
    if (more > 0) return {x: NovaUI_SnapX(200 - NovaChessBoard * scale / 2), y: NovaUI_SnapY(-26 + free / 2), scale: scale};
    return {x: 16 + free / 2, y: -28 + free / 2, scale: scale};
}

// Who plays against Link, and one sentence below the other
function NovaChess_DrawOpponent(top, more) {
    var sentences = string_split(StockfishStr, "\n"), count = array_length(sentences), below = top + 64;
    if (more > 0) {
        NovaUI_Panel(25, more + 196, 212, 54);
        NovaStage_Shade(57, more + 244, 46, 0.7, 0.3);
        NovaUI_Icon(sChess_AI_Icon, 0, 57 - 24, more + 198, 48);
        for (var i = 0; i < count; i++) NovaUI_Text(92, more + 215 + (i - (count - 1) / 2) * 16, sentences[i], NovaUI_Fitting(sentences[i], 138, 0.95), NovaCream);
        return;
    }
    NovaUI_Panel(288, top - 4, 98, 118);
    NovaStage_Shade(337, top + 52, 46, 0.7, 0.3);
    NovaUI_Icon(sChess_AI_Icon, 0, 337 - 24, top + 6, 48);
    for (var i = 0; i < count; i++) below += max(16, NovaUI_Paragraph(296, below, sentences[i], 82, 0.95, NovaCream, 0.5));
}

function NovaChess_DrawOver() {
    NovaMenu_Backdrop(oRender.NovaFrame, 1);
    NovaUI_BeginOver();
    NovaTouch_Need(["action", "sword", "item"]);
    NovaMenu_Fit();
    var more = NovaMenu_Grow(NovaChessHigher, 70);
    NovaMenu_Appear("chess");
    var pixels = global.NovaUI.pixels, view = NovaChess_View(more);
    NovaChess_DrawBoard(view);
    // On a long phone the hints stand above him
    NovaChess_DrawOpponent(NovaMenu_Layout().crowded ? max(view.y, 1) : view.y, more);
    if (instance_exists(oDialogueBox)) NovaMenu_Dim(0.5);
    else {
        var over = Status == ChessStatus.GameOver;
        var prompts = [{binding: NovaBinding("item"), label: over ? Say("arcade.chess.do.again") : Say("arcade.chess.do.resign")}];
        if (!over) array_push(prompts, {binding: NovaBinding("action"), label: array_length(piece_selected) > 0 ? Say("arcade.chess.do.move") : Say("arcade.chess.do.select"), reserve: Say("arcade.chess.do.select"), verb: "action"});
        // Beside the board there is only room for one in a row
        var place = NovaMenu_Layout(), apart = max((NovaHintHeight + 4) * NovaHint_Pixels() / pixels, NovaMenu_Finger());
        if (more > 0) NovaHint_DrawStrip(prompts, place.hints_right, place.hints_y, 130, 1, true);
        else if (place.crowded) NovaMenu_Hints(prompts, "");
        else for (var i = 0; i < array_length(prompts); i++) {
            NovaHint_DrawStrip([prompts[i]], place.hints_right, place.hints_y - (array_length(prompts) - 1 - i) * apart, place.hints_w, 1, true, apart);
        }
    }
    NovaUI_End();
}
