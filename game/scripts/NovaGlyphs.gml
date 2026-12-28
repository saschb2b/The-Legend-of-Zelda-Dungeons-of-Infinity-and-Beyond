// The pictures of a controller's buttons, as they stand on the one in the player's hands. The program knows what that is and where its letters lie
// (system/controller_kinds.h). `Handheld` is what a handheld has around its screen, and the buttons on a touch screen, with Nintendo's letters.
enum NovaPadKind { Nintendo, Xbox, Xbox360, PlayStation3, PlayStation4, PlayStation5, Steam2015, Steam2026, SteamDeck, Handheld, JoyCons, Switch }

// Whose letters they are, in the order of the choices in the options
enum NovaPadFamily { Automatic, Nintendo, Xbox, PlayStation, Steam }

function NovaPad_Family() {
    static families = [NovaPadFamily.Nintendo, NovaPadFamily.Xbox, NovaPadFamily.Xbox, NovaPadFamily.PlayStation, NovaPadFamily.PlayStation, NovaPadFamily.PlayStation,
        NovaPadFamily.Steam, NovaPadFamily.Steam, NovaPadFamily.Steam, NovaPadFamily.Nintendo, NovaPadFamily.Nintendo, NovaPadFamily.Nintendo];
    return families[NovaPad_Kind()];
}

// What a picture stands for. The first four are the letters of the game, the arms of the cross and of the sticks have the order of the directions
enum NovaGlyphPart { A, B, X, Y, L, R, ZL, ZR, Select, StickL, StickR, Cross, StickLWay = 15, StickRWay = 19, Start = 23 }

// For each kind of controller the pictures of sNovaButtons for all of that
global.NovaGlyphs = NovaGlyphs_Make();

function NovaGlyphs_Make() {
    var sticks = [15, 16, 17, 18, 19, 20, 21, 22];  // many pictures are the same for all of them
    var glyphs = [];
    glyphs[NovaPadKind.Nintendo] = array_concat([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14], sticks, [23]);
    glyphs[NovaPadKind.Xbox] = array_concat([0, 1, 2, 3, 24, 25, 26, 27, 28, 30, 31, 32, 33, 34, 35], sticks, [29]);
    glyphs[NovaPadKind.Xbox360] = array_concat([0, 1, 2, 3, 24, 25, 26, 27, 36, 30, 31, 32, 33, 34, 35], sticks, [37]);
    glyphs[NovaPadKind.PlayStation3] = array_concat([38, 39, 40, 41, 42, 43, 44, 45, 56, 46, 47, 48, 49, 50, 51], sticks, [57]);
    glyphs[NovaPadKind.PlayStation4] = array_concat([38, 39, 40, 41, 42, 43, 44, 45, 54, 46, 47, 48, 49, 50, 51], sticks, [55]);
    glyphs[NovaPadKind.PlayStation5] = array_concat([38, 39, 40, 41, 42, 43, 44, 45, 52, 46, 47, 48, 49, 50, 51], sticks, [53]);
    // Two round pads instead of the cross and the right stick
    glyphs[NovaPadKind.Steam2015] = [0, 1, 2, 3, 66, 67, 68, 69, 70, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 71];
    // Their other buttons are L1 and L2, or who plays on them says so: a click on a stick is L3 and R3 for them
    glyphs[NovaPadKind.Steam2026] = array_concat([0, 1, 2, 3, 58, 59, 64, 65, 62, 46, 47, 32, 33, 34, 35], sticks, [63]);
    glyphs[NovaPadKind.SteamDeck] = array_concat([0, 1, 2, 3, 58, 59, 60, 61, 62, 46, 47, 32, 33, 34, 35], sticks, [63]);
    glyphs[NovaPadKind.Handheld] = array_concat([0, 1, 2, 3, 4, 5, 6, 7, 8, 46, 47, 11, 12, 13, 14], sticks, [23]);
    glyphs[NovaPadKind.JoyCons] = glyphs[NovaPadKind.Nintendo];
    glyphs[NovaPadKind.Switch] = glyphs[NovaPadKind.Nintendo];
    return glyphs;
}

// The four buttons as lines, for the drawing of a controller
function NovaGlyph_Line(place) { return (NovaPad_Family() == NovaPadFamily.PlayStation ? 90 : 86) + NovaGlyph_Letter(place); }

// The picture of a button or a direction of a stick, -1 for a key. The glass of a touch screen has no stick: the button in its place has a word on it, like
// a key (NovaKeyLabel)
function NovaGlyph(binding) {
    var part = NovaGlyph_Part(binding);
    if (part == NovaGlyphPart.Start && binding[$ "nova_join"] != undefined) return global.NovaGlyphs[NovaPad_Kind(binding.nova_join)][part];
    if (part == NovaGlyphPart.StickR && NovaTouch_There()) return -1;
    return part < 0 ? -1 : global.NovaGlyphs[NovaPad_Kind()][part];
}

function NovaGlyph_Part(binding) {
    if (binding.__type != "gamepad button" && binding.__type != "gamepad axis") return -1;
    var value = binding.__value;
    if (value >= gp_face1 && value <= gp_face4) return NovaGlyph_Letter(NovaPad_Place(value));
    if (value >= gp_shoulderl && value <= gp_shoulderrb) return NovaGlyphPart.L + value - gp_shoulderl;
    if (value == gp_select) return NovaGlyphPart.Select;
    if (value == gp_start) return NovaGlyphPart.Start;
    if (value == gp_stickl) return NovaGlyphPart.StickL;
    if (value == gp_stickr) return NovaGlyphPart.StickR;
    if (value >= gp_padu && value <= gp_padr) return NovaGlyphPart.Cross + value - gp_padu;
    if (value >= gp_axislh && value <= gp_axisrv) return NovaGlyphPart.StickLWay + (value - gp_axislh) * 2 + (binding.__axis_negative ? 0 : 1);
    return -1;
}

// What stands on the lower, the right, the left and the upper one of the four buttons. A cross, a circle, a square and a triangle count as A, B, X and Y
function NovaGlyph_Letter(place) {
    static nintendo = [NovaGlyphPart.B, NovaGlyphPart.A, NovaGlyphPart.Y, NovaGlyphPart.X];
    static others = [NovaGlyphPart.A, NovaGlyphPart.B, NovaGlyphPart.X, NovaGlyphPart.Y];
    return NovaPad_Family() == NovaPadFamily.Nintendo ? nintendo[place] : others[place];
}
