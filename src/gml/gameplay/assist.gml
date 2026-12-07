// Assists from the Options screen's Assist tab. Each player keeps their own under [Assist] in nova-menu.ini.
// Reading the ini once per player keeps HealthAdd and the HUD step cheap.
global.NovaAssistCache = {player: -1, hearts: false, rupees: false};
global.NovaAssistKey = function(kind, player) {
    return "Player" + string(player) + (kind == "hearts" ? "Hearts" : "Rupees");
};
global.NovaAssistOn = function(kind) {
    var cache = global.NovaAssistCache;
    if (cache.player != global.UserIndex) {
        ini_open("nova-menu.ini");
        cache.hearts = ini_read_real("Assist", global.NovaAssistKey("hearts", global.UserIndex), 0) == 1;
        cache.rupees = ini_read_real("Assist", global.NovaAssistKey("rupees", global.UserIndex), 0) == 1;
        ini_close();
        cache.player = global.UserIndex;
    }
    return kind == "hearts" ? cache.hearts : cache.rupees;
};
global.NovaAssistSet = function(kind, value) {
    global.NovaAssistOn(kind);
    ini_open("nova-menu.ini");
    ini_write_real("Assist", global.NovaAssistKey(kind, global.UserIndex), value ? 1 : 0);
    ini_close();
    if (kind == "hearts") global.NovaAssistCache.hearts = value;
    else global.NovaAssistCache.rupees = value;
};
global.NovaAssistForget = function(player) {
    ini_open("nova-menu.ini");
    ini_key_delete("Assist", global.NovaAssistKey("hearts", player));
    ini_key_delete("Assist", global.NovaAssistKey("rupees", player));
    ini_close();
    global.NovaAssistCache.player = -1;
};
// A full wallet: the HUD's four digits, or the Max rupees challenge.
global.NovaRupeeMax = function() {
    var cap = global.NovaChallengeRupees[global.NovaOption(5)];
    return cap < 0 ? 9999 : cap;
};
