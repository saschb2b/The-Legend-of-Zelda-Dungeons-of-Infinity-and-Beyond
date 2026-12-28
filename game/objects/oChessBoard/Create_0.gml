with(oLink){
	UpdateState(LinkState.VideoGame);
}

StockfishProcess = 0;
StockfishStr_Win = Say("arcade.chess.won")
StockfishStr_Lose = Say("arcade.chess.lost")
StockfishStr_Draw = Say("arcade.chess.draw")
StockfishStr_Start = Say("arcade.chess.begins")

AllowAIMove = true;

DB_Started = false;

Board_Reset("");


AIWindowW = sprite_width + 26;
AIWindowX = x + ((sprite_width - AIWindowW) / 2);
AIWindowY = y - 36;
