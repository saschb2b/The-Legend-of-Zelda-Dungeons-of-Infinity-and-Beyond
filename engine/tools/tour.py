#!/usr/bin/env python3
"""Goes through every page of the menus like a player with a gamepad, checks where it arrives, and takes pictures of the pages.

tour.py                         all walks. It ends with "0 mistakes" when every page was reached and no script failed
tour.py players pause           only these walks, and those whose saves they begin with
tour.py --pictures              also pictures: BUILD/tour/WALK/NAME.png, and sheet.png of each walk
tour.py items --film            also a film: BUILD/tour/WALK/film.mp4
tour.py --size 640x480          at this size. --quality 0 for the flat view
tour.py --list                  the walks and their pictures

A walk is a line of words, one after the other:
  A B X Y L R START SELECT STATUS up down left right   presses a button. down*3 presses it three times, down~40 holds it for 40 steps,
                                                       A&down presses both at once
  +40           waits so many steps
  @name         takes a picture, when everything has come to rest
  =text_here    the stage has to answer with this text (see State in stage/Create_0.gml). An underscore stands for a space
  < and >       a film begins and ends here, otherwise it shows the whole walk
  [give Bow 1]  a command for the stage, see scene.py"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'engine/tools'))
from scene import film, options, sheet  # noqa: E402

BUTTONS = {'B': 0, 'A': 1, 'X': 2, 'Y': 3, 'L': 4, 'R': 5, 'SELECT': 8, 'START': 9, 'STATUS': 11, 'up': 12, 'down': 13, 'left': 14, 'right': 15}
MENU = ('2 menu', 60)  # the first command, and when the player begins to press buttons


def play(character, floor):
    return f'2 play {character}\n16 floor {floor}', 260


FLAT = {'items': 'items-flat'}  # walks that are another one in the flat view
THINGS = '[give Sword 2] [give Shield 1] [give Tunic 1] [give Gloves 1] [give Lamp 1] [give HeartPiece 0 3] [give Heart 0 2] [give Rupee 0 347] '
MANY_THINGS = THINGS + '''[call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [give BombBag] [give Bombs 0 12] [give ArrowQuiver] [give Arrows 0 24]
    [give GemBag] [give FoodBag] [give PendantBag] [give Bow 1] [give Hookshot] [give Potion 2] [give Rod 2] [give Boomerang] [give Gem 3 4] [give Gem 5 2] [give Kinstone 1 2] [give Food 3 2] [give Food 1]
    [give Pendant 3] [give Pendant 5] [give Map] [give Compass] [give MoonPearl] [room 3] [clear] +20'''

# name: (whose saves it begins with, 'damaged' for a broken file, how it begins, the walk)
WALKS = {
    # Somebody starts the game for the first time
    'first': (None, MENU, '''
        =menu_home_row_0 @home down =row_1 down down @quit =row_3 up up up
        A =menu_setup_row_3 @begin up =row_2 @challenges right @second-quest right @master-quest up @bonus-none right*4 @bonus
        up =row_0 @hero right right @hero-monkey right*3 @hero-penguin left*7 X @hero-random down down
        A =menu_challenges_row_0 @survival right down right right @survival-changed R =row_0 @dungeon down right R @restrictions left
        X =asks_row_0 @defaults B =challenges_row_0 X down =asks_row_1 A @restored B =menu_setup B =menu_home
        down down A =options_Game_row_0 B =menu_home X =menu_updates @updates B =menu_home'''),
    # Five players with runs of every kind
    'book': (None, play(1, 5), THINGS + '''[set global Users.0.Name Mira] [set oHUD BossesDefeated 1] [set global Time_PlayingTotalSaved 6120000000] [set global StartingGear 4]
        [set global ChallengeOptions.0 1] [set global ChallengeOptions.1 1] [set global ChallengeOptions.3 1] [set global ChallengeOptions.6 1] [set global ChallengeOptions.7 1] [set global ChallengeOptions.8 1]
        [set global StatsToAdd.0 14] [set global StatsToAdd.1 1] [set global StatsToAdd.2 12] [set global StatsToAdd.3 1289] [set global StatsToAdd.4 5120] [set global StatsToAdd.5 164] [set global Time_PlayingTotalEnd 5820000000]
        [call User_SaveGame] [room 4] +40 [call NovaPostcard_Keep] [set global Time_PlayingTotalEnd 0]
        [set global UserIndex 1] [call DungeonSeq_Init 1] [set global Users.1.Name Wanderer] [set global StatsToAdd.0 3] [set global StatsToAdd.2 3] [call User_SaveStats]
        [set global UserIndex 2] [call DungeonSeq_Init 2] [set global Users.2.Name Bo] [set global LinkCharacterIndex 5] [floor 12] +200 [set oHUD BossesDefeated 2] [set global Time_PlayingTotalSaved 12400000000]
        [set global ChallengeOptions.0 2] [set global ChallengeOptions.1 2] [set global ChallengeOptions.2 1] [set global ChallengeOptions.3 2] [set global ChallengeOptions.4 1] [set global ChallengeOptions.5 1]
        [set global ChallengeOptions.6 2] [set global ChallengeOptions.7 2] [set global ChallengeOptions.8 2] [set global Challenges.2 1] [give HeartPiece 0 9] [call User_SaveGame] [room 3] [clear] +60 [call NovaPostcard_Keep]
        [set global UserIndex 3] [call DungeonSeq_Init 3] [set global Users.3.Name Old_fox] [set global LinkCharacterIndex 4] [call User_SaveGame] [set global Users.3.SaveData.Inventory 0] [call User_Save] [set global UserIndex 0] +20'''),
    # The home page of somebody who has played, and all that can be done with players
    'players': ('book', MENU, '''
        =menu_home_row_0 @home down =row_1 A =menu_setup B down A =menu_players @players down down @players-third A =menu_home_row_0 @home-bo
        down A A =menu_replace_row_0 @replace down @replace-begin B =menu_setup B =menu_home down A =menu_players
        X =menu_player_row_0 @player right =row_1 A =menu_rename =typed_Bo @rename L L A right right A =typed_AC @rename-typed down*3 @rename-letters R B =menu_player
        right right =row_0 left =row_2 @player-delete A =asks_row_0 @delete A =row_2 B =menu_players
        down down =row_4 @players-new A =menu_setup B =menu_players up A =menu_home @home-old A =menu_save-error @save-error B =menu_home'''),
    # From the title into the menu and back, faster than the camera, by somebody who doesn't look at it
    'title': ('book', ('1 state', 100), '''
        =Room A =menu_home_row_0 down down A =menu_players @quick B =menu_home_row_2 @home +60 B +4 =Room +20 A&down +4 =menu_home A&down +20 X +10 =menu +60 @again'''),
    # Deletes one, renames one
    'names': ('book', MENU, '''
        down down A X right right A down =asks_row_1 A =menu_players_row_0 @deleted down A down down A X right A L*8 =typed @empty-name
        up*7 down*5 right right A @no-name up*7 A R A =typed_A_A down*6 A =menu_player_row_1 @renamed B =menu_players'''),
    'options': ('book', MENU, '''
        up up A =options_Game_row_0 @game down @game-title R =options_Display @display-view up @display-window A @display-full A down =Display_row_0 down @display-quality right @display-quality-low left
        down @display-blur left left right right down @display-pixels down @display-integer down @display-gore
        R =options_Audio @music left*3 @music-quiet right*3 down @sound down @vibration R =options_Controls @gamepad down @keyboard
        R =options_Assist @hearts A @hearts-on A down @rupees R =options_About @updates down @credits-row L L L L =options_Display X =asks_row_0 @defaults B =options_Display
        R R R R =options_About_row_1 A =menu_credits @credits R @credits-2 R*3 @credits-5 R*9 @credits-last B =menu_options up A =menu_updates_checking @updates-checking B
        =menu_options B =menu_home'''),
    'buttons': ('book', MENU, '''
        up up A R R R =options_Controls_row_0 A =buttons_row_1 @gamepad down @gamepad-item A =waits @waiting +30 Y +10 @swapped down*3 @gamepad-map down*5 @gamepad-reset A =asks_row_0 @restore down A @restored
        B =Controls_row_0 down A =buttons_row_1 @keyboard down*6 @keyboard-middle down*7 @keyboard-end A SELECT B B =menu_home'''),
    # The pause menu over a game
    'pause': (None, play(1, 6), THINGS + '''[give Bow] [set oHUD BossesDefeated 2] [set global Time_PlayingTotalSaved 2520000000] [set global StartingGear 4] [room 3] [clear] +20
        SELECT +8 =pause_row_0 @pause down @options-row down @controls-row down @start-over-row down @title-row down @desktop-row
        up up A =asks_row_0 @start-over A down A @quit-title B down A @quit-desktop B up*4 A =pause_options_Game @options R @display right @display-flat right @display-hd B =pause_row_1
        down A =options_Controls_buttons @buttons B =pause_row_2 B +10 =playing @playing'''),
    # The two ways out of a game that end it
    'leave': (None, play(1, 2), THINGS + '''SELECT +8 =pause_row_0 down*3 A down =asks_row_1 A +200 =playing @again SELECT +8 up up =row_4 A down A +80 =Room @title'''),
    # A file with the players that nobody can read
    'broken': ('damaged', MENU, '''@told A +30 =menu_home @home'''),
    'cursed': (None, play(0, 2), '''[set global Cursed 1] [set global CurseEffectStr Slippery_ice] [set global CurseTaskStr Defeat_enemies] [set global CurseTaskCount 12] SELECT +8 @pause B +10
        START +8 =inventory @items [call MsgBox You_are_now_uncursed!] +30 @message A +20 =inventory B +10 =playing'''),
    # Everything one can carry, on the page of the HD-2D view. The arrows lead from one part of it to the next
    'items': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 @items right =cell_1 @items-second X @items-equipped A =action_0 @items-actions right =action_2 @items-drop B =page_1_cell_1
        right A right =action_1 A +12 @used down =cell_7 @items-empty right right =cell_9 right =cell_9
        down =page_2_cell_3 @bag-pendants left =cell_2 @bag-food left =cell_1 @bag-treasure up =page_3_cell_3 up right A =action_0 @treasure-gem right =action_1 B down down =page_2_cell_2 left left left =page_0_cell_5 @gear-quiver
        up up left =page_0_cell_0 @gear-sword A =page_0_cell_0 down @gear-tunic right right =page_1_cell_5 L =page_0 L =page_5 @pendants A =action_2 @pendant-drop B R =page_0 R =page_1 B +10 =playing'''),
    # The same in the window of the flat view
    'items-flat': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 @items right =cell_1 @items-second X @items-equipped A =action_0 @items-actions right =action_2 @items-drop right =action_3 @items-info A @info B +10 =page_1_cell_1
        down @items-row right A =action B L =page_0 @gear right right @gear-tunic A @gear-actions B L @pendants L @food L =page_3 @treasure right @treasure-gem L =page_2 @bags right A =page_3 START +10 =playing'''),
    # The save of an older version had more than there is room for
    'items-overflow': (None, play(0, 6), '''[give Bow 1] [give Hookshot] [give Potion 2] [give Rod 2] [give Boomerang] [call NovaInventory_AddSlot] [call NovaInventory_AddSlot] [call NovaInventory_AddSlot]
        [set global Inventory.Bags.5.Slots.15.ItemClass 9] [set global Inventory.Bags.5.Slots.15.ItemIndex 0] [set global Inventory.Bags.5.Slots.15.Amount 1]
        [set global Inventory.Bags.5.Slots.16.ItemClass 36] [set global Inventory.Bags.5.Slots.16.ItemIndex 1] [set global Inventory.Bags.5.Slots.16.Amount 1]
        [set global Inventory.Bags.5.Slots.17.ItemClass 37] [set global Inventory.Bags.5.Slots.17.ItemIndex 0] [set global Inventory.Bags.5.Slots.17.Amount 1] [room 3] [clear] +20
        START +8 =page_1 L =page_0 L =page_6_cell_0 @overflow right =cell_1 A @overflow-actions right A +8 @overflow-used R R =page_1 B +10 =playing'''),
    'items-empty': (None, play(3, 1), '''START +8 =inventory_page_1 @items A L @gear L @bags right right A B +10 =playing'''),
    'items-drop': (None, play(0, 6), '''[give Bombs 0 5] [give Potion 1] [give Cape] [room 3] [clear] +20 START +8 A right right =action_2 A =cell_0 @dropped right A right A +12 @used START +8 B +10 @after'''),
    'map': (None, play(0, 7), '''[room 3] [clear] Y +10 =map @nothing B +10 [give Map] Y +10 @map B +10 [give Compass] Y +10 @compass B +10 [room boss] [clear] Y +10 @boss B +10
        [set global MapHidden 1] Y +10 @hidden B +10 =playing'''),
    'map-large': (None, play(4, 9), '''[give Map] [give Compass] [room 12] [clear] +20 Y +10 =map @map B +10 =playing'''),
    'map-village': (None, play(0, 6), '''[give Map] [give Compass] Y +10 =map @map B +10 =playing'''),
    # On the first floor, that has no number, and in the mines, that are half above the ground
    'map-forest': (None, ('2 play 6', 420), '''Y +10 =map @map B +10 =playing'''),
    'map-mines': (None, play(2, 10), '''[give Map] [give Compass] Y +10 =map @map B +10 =playing'''),
    # Nobody in the game offers this any more
    'chess': (None, play(0, 6), '''[room 3] [clear] +20 [spawn oChessBoard] +20 @board A +8 @chosen up up A +8 @moved X +30 @resign'''),
    'saved': (None, ('2 play 2\n16 save 4', 320), THINGS + '''@tent [spawn oSave] +10 =saved_row_0 @saved down =row_1 @saved-desktop up A +60 =Room'''),
    # The run that was saved there, with the picture of the tent
    'continue': ('saved', MENU, '''=menu_home_row_0 @home down down A =menu_players @players X =menu_player @player B B up up A +300 =playing @playing'''),
}
PRESS = 3  # steps that a button is held
PACE = 8   # steps from one press to the next
REST = 26  # steps until a picture


def read(text, at):
    """The presses, stage commands, pictures and answers of a walk, the first and last step of a film, and how long it is."""
    presses, commands, pictures, answers = [], [], {}, []
    first, last = at, 0
    for word in re.findall(r'\[[^\]]*\]|\S+', text):
        if word[0] == '[':
            commands.append(f'{at} {" ".join(word[1:-1].split())}')
            at += 1
        elif word[0] == '+':
            at += int(word[1:])
        elif word[0] == '@':
            at += REST
            pictures[word[1:]] = at
            at += 2
        elif word[0] == '=':
            commands.append(f'{at + 2} state')
            answers.append((at + 2, word[1:].replace('_', ' ')))
            at += 3
        elif word == '<':
            first = at
        elif word == '>':
            last = at
        else:
            names, times, held = re.fullmatch(r'([^*~]+)(?:\*(\d+))?(?:~(\d+))?', word).groups()
            for _ in range(int(times or 1)):
                down = int(held or PRESS)
                presses += [f'{at}:{BUTTONS[name]}:{at + down}' for name in names.split('&')]
                at += max(PACE, down + 2)
    return presses, commands, pictures, answers, (first, last or at), at + 10


def walk(given, name, folder):
    saves_of, (begin, at), text = WALKS[name]
    presses, commands, pictures, answers, seen, steps = read(text, at)
    shutil.rmtree(folder, ignore_errors=True)
    saves = folder / 'saves'
    if saves_of and saves_of != 'damaged':
        shutil.copytree(folder.parent / saves_of / 'saves', saves)
    saves.mkdir(parents=True, exist_ok=True)
    if saves_of == 'damaged':
        (saves / 'Users').write_bytes(bytes(range(64)))
    (saves / 'nova-stage.txt').write_text('\n'.join([*begin.split('\n'), *commands]) + '\n')
    (saves / 'options.ini').write_text(options(given.quality, 5))
    call = [str(given.program), '--additions', str(given.build / 'stage/beyond.pack'), '--saves', str(saves), '--hidden', '--fast', '--strict',
            '--seed', '6', '--screen', given.size, '--steps', str(steps), '--input', ','.join(presses), *given.more]
    if given.pictures:
        call += ['--shots', ','.join(map(str, pictures.values())), '--shots-to', str(folder)]
    call = ['timeout', '900', 'nice', *call]
    if given.film:
        code, told = film([*call, '--film', f'{seen[0]}:{seen[1]}', '-', str(given.data)], given.size, 1, folder)
    else:
        done = subprocess.run([*call, str(given.data)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        code, told = done.returncode, done.stdout
    (folder / 'log.txt').write_text(told)
    mistakes = [line for line in told.splitlines() if re.match(r'\[stage\] \d+ error', line)]
    if code:
        mistakes += [f'the program ended with {code}', *[line for line in told.splitlines() if not line.startswith(('Input:', '[st'))][-12:]]
    said = {int(step): line for step, line in re.findall(r'\[state\] (\d+) (.*)', told)}
    mistakes += [f'step {step}: "{text}" expected, but it is "{said.get(step, "not reached")}"' for step, text in answers if text not in said.get(step, '')]
    if given.pictures:
        made = []
        for picture, step in pictures.items():
            shot = folder / f'shot_{step}.png'
            if shot.exists():
                made.append(shot.rename(folder / f'{picture}.png'))
        if made:
            sheet(made, given.across, given.width, folder / 'sheet.png')
    return mistakes, steps


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('walks', nargs='*', help='all if left out')
    parser.add_argument('--build', default=ROOT / 'build', type=Path)
    parser.add_argument('--out', type=Path, help='BUILD/tour if left out')
    parser.add_argument('--program', type=Path)
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'), help='the folder with the original game')
    parser.add_argument('--size', default='640x480')
    parser.add_argument('--quality', type=int, default=3)
    parser.add_argument('--pictures', action='store_true')
    parser.add_argument('--film', action='store_true')
    parser.add_argument('--across', type=int, default=3)
    parser.add_argument('--width', type=int, default=640, help='of a picture on the sheet')
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--more', nargs=argparse.REMAINDER, default=[], help='options for the program, at the end')
    given = parser.parse_args()
    if given.list:
        for name, (_, _, text) in WALKS.items():
            print(name + ':', *re.findall(r'@(\S+)', text))
        return 0
    if not given.data:
        parser.error('--data or BEYOND_ORIGINAL has to name the folder with the original game')
    given.build = given.build.resolve()
    given.program = given.program or given.build / 'beyond'
    out = given.out or given.build / 'tour'
    others = set(FLAT) if given.quality == 0 else set(FLAT.values())
    wanted = given.walks or [name for name in WALKS if name not in others]
    needed = {WALKS[name][0] for name in wanted}
    count, steps, start = 0, 0, time.monotonic()
    for name in [name for name in WALKS if name in wanted or name in needed]:
        mistakes, length = walk(given, name, out / name)
        count += len(mistakes)
        steps += length
        print(f'{name}: {"good" if not mistakes else ""}', *mistakes, sep='\n  ' if mistakes else '', flush=True)
    print(f'{count} mistakes in {steps} steps, {time.monotonic() - start:.1f} s')
    return 1 if count else 0


if __name__ == '__main__':
    sys.exit(main())
