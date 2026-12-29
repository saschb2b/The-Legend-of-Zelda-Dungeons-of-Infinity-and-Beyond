// What a text of the game holds besides its words (docs/TEXT.md), and how the box of the game gets its lines out of it.
//
//   {magic mushroom}   stands out in gold. In the files of the translators it is *magic mushroom*
//   {@action}          a button: its picture over the HD-2D view, "action button" in the flat one, and "Action button" for {@Action}
//   {the @action}      the same with an article, which only the flat view has: nobody reads "press the Ⓐ"
//   a line end         ends the line, wherever that is. All other lines are broken where the box ends
//   an empty line      begins the next page. So does every fourth line
//   |                  so much of it is said to somebody who only passes by (NovaPassing.gml)

// The words alone
function NovaWords_Plain(text) {
    if (string_pos("|", text) > 0) text = string_replace_all(text, "|", "");
    if (string_pos("{", text) == 0) return text;
    var parts = string_split(text, "{"), plain = parts[0];
    for (var i = 1; i < array_length(parts); i++) {
        var close = string_pos("}", parts[i]), word = string_copy(parts[i], 1, close - 1);
        plain += (string_pos("@", word) > 0 ? NovaWords_Button(word) : word) + string_delete(parts[i], 1, close);
    }
    return plain;
}

// Two texts, one behind the other. A plus between them would forget where they come from, and then they stay as they are when the language changes
function NovaWords_Then(first, second) { return second == "" ? first : Say("system.form.then", {first: first, second: second}); }

// The words for "@action" or "the @action"
function NovaWords_Button(mark) {
    // The tags are ASCII identifiers. Only the name a player sees takes the capitals of the chosen language.
    var at = string_pos("@", mark), verb = string_delete(mark, 1, at), small = string_lower(verb), name = small == "action" ? Say("play.action_button") : Say("play.sword_button");
    return string_copy(mark, 1, at - 1) + (verb == small ? name : beyond_capitals(string_char_at(name, 1)) + string_delete(name, 1, 1));
}

// Only a real space disappears at the start of a line. Keep marks until the box has measured their whole words.
function NovaWords_Wrap(words, width, size, message) {
    var lines = [];
    for (var first = 0; first < array_length(words);) {
        var line = "", past = first, half = array_length(words);
        while (past < array_length(words)) {
            var word = words[past];
            if (past == first && first > 0 && string_pos(string_char_at(word, 1), " 　") > 0) word = string_delete(word, 1, 1);
            var longer = line + (message ? NovaWords_Plain(word) : word);
            var used = message ? string_width(longer) : NovaUI_RunsWidth(NovaUI_SplitRuns(longer), size);
            if (past > first && (message ? used >= width : used > width)) break;
            line = longer;
            past++;
            if (used * 2 >= width) half = min(past, half);
        }
        if (past < array_length(words)) {
            var chosen = beyond_line_end(words, first, half, past);
            if (chosen < past) {
                past = chosen;
                line = string_join_ext("", words, first, past - first);
                if (first > 0 && string_pos(string_char_at(line, 1), " 　") > 0) line = string_delete(line, 1, 1);
                if (message) line = NovaWords_Plain(line);
            }
        }
        array_push(lines, line);
        first = past;
    }
    return lines;
}

// Keep the author's line breaks inside a sentence. A list can turn after its heading or between entries.
function NovaWords_Thoughts(text) {
    var parts = string_split(text, "\n"), thoughts = [], thought = "";
    for (var i = 0; i < array_length(parts); i++) {
        if (i > 0) thought += "\n";
        var words = NovaPassing_Words(parts[i]);
        for (var j = 0; j < array_length(words); j++) {
            thought += words[j];
            var last = j + 1 == array_length(words);
            if (last ? (NovaWords_EndsSentence(thought) || string_pos(string_char_at(thought, string_length(thought)), ":)：）") > 0) : NovaPassing_Ends(words, j + 1)) {
                array_push(thoughts, thought);
                thought = "";
            }
        }
    }
    if (thought != "") array_push(thoughts, thought);
    return thoughts;
}

// Measure the whole page again when another sentence joins its last line. An author's own line has two pixels more, as in Pezo's letter.
function NovaWords_Rows(text, font, width, most) {
    var parts = string_split(text, "\n"), lines = [];
    for (var i = 0; i < array_length(parts); i++) {
        var plain = NovaWords_Plain(parts[i]);
        if (string_width(plain) <= most) array_push(lines, plain);
        else {
            var words = beyond_line_words(parts[i]);
            if (words == undefined) lines = array_concat(lines, SplitSentenceToArray(plain, font, width));
            else lines = array_concat(lines, NovaWords_Wrap(words, width, 1, true));
        }
    }
    return lines;
}

// A page takes whole sentences. In the flat view the answers need the third line of the last page.
function NovaWords_Lines(text, font, width, centred = false, answers = false) {
    var lines = [], pages = string_split(text, "\n\n");
    draw_set_font(font);
    for (var i = 0; i < array_length(pages); i++) {
        var thoughts = NovaWords_Thoughts(pages[i]), most = string_pos("\n", pages[i]) > 0 ? width + 2 : width;
        var here = "", rows = [];
        for (var j = 0; j < array_length(thoughts); j++) {
            var longer = here + thoughts[j];
            var together = NovaWords_Rows(longer, font, width, most);
            var last = i + 1 == array_length(pages) && j + 1 == array_length(thoughts);
            if (here != "" && array_length(together) > (answers && last ? 2 : 3)) {
                lines = array_concat(lines, rows);
                while (array_length(lines) mod 3 != 0) array_push(lines, "");
                longer = string_trim(thoughts[j]);
                if (string_char_at(longer, 1) == "　") longer = string_delete(longer, 1, 1);
                together = NovaWords_Rows(longer, font, width, most);
            }
            here = longer;
            rows = together;
        }
        lines = array_concat(lines, rows);
        if (centred && array_length(lines) == 1) array_insert(lines, 0, "");
        if (i + 1 < array_length(pages)) while (array_length(lines) mod 3 != 0) array_push(lines, "");
    }
    return lines;
}

// Whether a sentence is over with the last sign. « Vraiment ? » and „Wirklich?“ end with their quotes
function NovaWords_EndsSentence(text) {
    var last = string_length(text);
    while (last > 1 && string_pos(string_char_at(text, last), "»“”」』）】〉》'" + chr(34) + chr($A0) + chr($202F)) > 0) last--;
    return string_pos(string_char_at(text, last), ".!?…。！？") > 0;
}

function NovaWords_Letters(text) { return string_length(string_replace_all(string_replace_all(text, " ", ""), "　", "")); }

// What the author has written for somebody, a sentence in each line. A "?" in front of one makes a question of it, to which one can say yes or no
function NovaWords_Authors(text) {
    var sentences = SplitStrToArray(text, "\n");
    for (var i = 0; i < array_length(sentences); i++) {
        if (string_char_at(sentences[i], 1) != "?") sentences[i] = beyond_authors(sentences[i]);
        else sentences[i] = Say("system.form.question", {text: beyond_authors(string_delete(sentences[i], 1, 1))});
    }
    return sentences;
}

// Those lines with the marks of their text again. A line may end where the text has a space, so only letters are counted. The picture of a button stands for all
// of its name: where a line ends in the middle of that the next one begins with the picture
function NovaWords_Mark(lines, text) {
    // For each letter: 0, 1 if it stands out, or the button that it belongs to
    var kinds = [], buttons = [], lengths = [], out = 0;
    for (var i = 1; i <= string_length(text); i++) {
        var sign = string_char_at(text, i), mark = sign == "{" ? string_copy(text, i + 1, string_pos_ext("}", text, i) - i - 1) : "";
        if (string_pos("@", mark) > 0) {
            var length = NovaWords_Letters(NovaWords_Button(mark));
            array_push(buttons, "{" + string_lower(string_delete(mark, 1, string_pos("@", mark) - 1)) + "}");
            array_push(lengths, length);
            repeat (length) array_push(kinds, array_length(buttons) + 1);
            i += string_length(mark) + 1;
        } else if (sign == "{" || sign == "}") out = sign == "{" ? 1 : 0;
        else if (string_pos(sign, " 　\n|^") == 0) array_push(kinds, out);
    }
    var marked = [], letter = 0, last = 0, waits = "";
    for (var i = 0; i < array_length(lines); i++) {
        var line = lines[i] == "" ? "" : waits, spaces = "", ends = letter + NovaWords_Letters(lines[i]);
        if (lines[i] != "") waits = "";
        out = 0;
        for (var j = 1; j <= string_length(lines[i]); j++) {
            var sign = string_char_at(lines[i], j);
            if (sign == " " || sign == "　") {
                spaces += sign;
                continue;
            }
            var kind = letter < array_length(kinds) ? kinds[letter] : 0;
            letter++;
            if (kind > 1 && kind == last) { // more of the name of a button, of which one sees the picture
                spaces = "";
                continue;
            }
            last = kind;
            line += (out == 1 && kind != 1 ? "}" : "");
            if (kind > 1 && letter - 1 + lengths[kind - 2] > ends) waits = buttons[kind - 2];
            else line += spaces + (out == 0 && kind == 1 ? "{" : "") + (kind > 1 ? buttons[kind - 2] : sign);
            out = kind == 1 ? 1 : 0;
            spaces = "";
        }
        marked[i] = line + (out == 1 ? "}" : "") + spaces;
    }
    return marked;
}

// A number with one digit behind its sign, for places where it stands without a sentence: 4.0 is 4,0 in most languages
function NovaWords_Decimal(number) { return string_replace(string_format(number, 1, 1), ".", Say("system.decimal_sign")); }
