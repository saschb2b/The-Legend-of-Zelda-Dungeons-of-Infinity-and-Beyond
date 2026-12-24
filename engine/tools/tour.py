#!/usr/bin/env python3
"""Goes through every page of the menus like a player with a gamepad, checks where it arrives, and takes pictures of the pages.

tour.py                         all walks. It ends with "0 mistakes" when every page was reached and no script failed
tour.py players pause           only these walks, and those whose saves they begin with
tour.py --pictures              also pictures: BUILD/tour/WALK/NAME.png, and sheet.png of each walk
tour.py items --film            also a film: BUILD/tour/WALK/film.mp4
tour.py --size 640x480          at this size. --quality 0 for the flat view
tour.py --touch 3               with a finger on the buttons of a phone instead of a gamepad, 2400x1080 if no size is given. 3 is how many
                                pixels one unit of its display has. --touch 2 --size 1280x720 is a shorter phone, and
                                --touch 3:0:141:0:102 --size 1170x2532 one that is held upright and has a notch
tour.py --list                  the walks and their pictures

A walk is a line of words, one after the other:
  A B X Y L R START SELECT STATUS up down left right   presses a button. down*3 presses it three times, down~40 holds it for 40 steps,
                                                       A&down presses both at once
  TAP           a finger on the picture, where no button is. A gamepad presses A
  +40           waits so many steps
  @name         takes a picture, when everything has come to rest
  =text_here    the stage has to answer with this text (see State in stage/Create_0.gml). An underscore stands for a space
  < and >       a film begins and ends here, otherwise it shows the whole walk
  [give Bow 1]  a command for the stage, see scene.py"""
import argparse
import io
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import zipfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'engine/tools'))
from scene import film, options, sheet  # noqa: E402

BUTTONS = {'B': 0, 'A': 1, 'TAP': 1, 'X': 2, 'Y': 3, 'L': 4, 'R': 5, 'SELECT': 8, 'START': 9, 'STATUS': 11, 'up': 12, 'down': 13, 'left': 14, 'right': 15}
MENU = ('2 menu', 60)  # the first command, and when the player begins to press buttons


def play(character, floor):
    return f'2 play {character}\n16 floor {floor}', 260


FLAT = {'items': 'items-flat', 'hurry': 'hurry-flat', 'evening': None}  # walks that are another one in the flat view, or none
HURRY = '''START&SELECT +12 =inventory_page_1_cell_0_in SELECT +2 B +2 START +12 =playing B +2 B +2 SELECT +12 =pause_row_0 down~50 =pause_row_1 B&A +12 =playing
        START +1 B +1 START +1 B +12 =playing Y +1 B +1 Y +12 =map B +20 =playing'''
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
    # The glass of a page goes away by itself, as it does on the way into the game. The buttons do nothing any more
    'dissolve': ('book', MENU, 'down A =menu_setup_row_3 [let oMenu NovaMenu_Dissolve 40] +20 up B +40 =menu_setup_row_3 @gone'),
    # From the title into the menu and back, faster than the camera, by somebody who doesn't look at it
    'title': ('book', ('1 state', 100), '''
        =Room A =menu_home_row_0 down down A =menu_players @quick B =menu_home_row_2 @home +60 B +4 =Room +20 A&down +4 =menu_home A&down +20 X +10 =menu +60 @again
        B +20 =menu_home B +4 =Room +20 TAP +4 =menu_home_row_0'''),
    # From the title into a new adventure, through its pages and back. For a film: tour.py way --film
    'way': (None, ('1 state', 100), '''
        < +90 A =menu_home_row_0 +150 A =menu_setup_row_3 +40 up +20 right +50 left +20 up up +20 right +40 right +60 down*3 +30 @ready A +240 =playing @storm
        up~40 +30 START +8 =inventory_page_1_cell_0 +50 @items B +24 Y +10 =map +60 @map B +24 SELECT +8 =pause_row_0 +50 @pause down +14 A =pause_options_Game +30 R =options_Display +50 @options B +20
        down*3 +20 A =asks_row_0 +24 down +24 @quit A +90 =Room +540 >'''),
    # Deletes one, renames one
    'names': ('book', MENU, '''
        down down A X right right A down =asks_row_1 A =menu_players_row_0 @deleted down A down down A X right A L*8 =typed @empty-name
        up*7 down*5 right right A @no-name up*7 A R A =typed_A_A down*6 A =menu_player_row_1 @renamed B =menu_players'''),
    'options': ('book', MENU, '''
        up up A =options_Game_row_0 @game down @game-title R =options_Display @display-view up @display-window A @display-full A down =Display_row_0 down @display-quality right @display-quality-low left
        down @display-blur left left right right down @display-pixels down @display-integer down @display-gore
        R =options_Audio @music left*3 @music-quiet right*3 down @sound down @vibration R =options_Controls @gamepad down @keyboard
        R =options_Assist @hearts A @hearts-on A down @rupees R =options_About @updates down @credits-row L L L L =options_Display X =asks_row_0 @defaults B =options_Display
        R R R R =options_About_row_1 A =menu_credits @credits R @credits-2 R @credits-3 R @credits-4 R*3 @credits-last B =menu_options up A =menu_updates_error @updates-nowhere B
        =menu_options B =menu_home'''),
    # Somebody who looks for a new version three times. Versions says what comes. The steps of this walk take as long as those of a player
    'updates': ('book', MENU, '''
        X =menu_updates_checking @checking +240 =updates_current @current A +60 =updates_available @available R @available-2
        A +60 =updates_downloading @downloading B =menu_home X +60 =updates_error @error B =menu_home'''),
    'buttons': ('book', MENU, '''
        up up A R R R =options_Controls_row_0 A =buttons_row_1 @gamepad down @gamepad-item A =waits @waiting +30 Y +10 @swapped down*3 @gamepad-map down*5 @gamepad-reset A =asks_row_0 @restore down A @restored
        B =Controls_row_0 down A =buttons_row_1 @keyboard down*6 @keyboard-middle down*7 @keyboard-end A SELECT B B =menu_home'''),
    # Somebody puts "Item" on Back, then on Confirm, and then "Previous bag" on Confirm. In every page X still does what the hint says, and L and R turn it
    'third': ('book', MENU, '''
        up up A R R R =options_Controls_row_0 A down A =waits +30 B +10 =says_Item_changed @on-b X =says_Item_restored A =waits +30 B +10 =says_Item_changed
        B =Controls_row_0 X =asks_row_0 B =Controls_row_0 B =menu_home_row_3 @home-b X =menu_updates B =menu_home up A =menu_players @players-b X =menu_player_row_0 B =menu_players B =menu_home_row_2
        up A =menu_setup_row_3 up A =menu_challenges_row_0 @challenges-b X =asks_row_0 B =challenges_row_0 B =menu_setup_row_2 up up @setup-b X =menu_setup_row_0 @random B =menu_home_row_1
        down down A =options_Controls_row_0 A down A =waits +30 A +10 =says_Item_changed @on-a B =Controls_row_0 X =asks_row_0 B B =menu_home_row_3 @home-a X =menu_updates B =menu_home
        A =options_Controls_row_0 A =buttons_row_1 down X =says_Item_restored down*6 A =waits +30 A +10 =says_Previous_bag_changed @bag-on-a B =Controls_row_0 L =options_Audio @tabs R =options_Controls
        B =menu_home_row_3 up A =menu_players X =menu_player_row_0 right A =menu_rename =typed_Mira L =typed_Mir @letters A =typed_MirA B B B =menu_home'''),
    # The pause menu over a game
    'pause': (None, play(1, 6), THINGS + '''[give Bow] [set oHUD BossesDefeated 2] [set global Time_PlayingTotalSaved 2520000000] [set global StartingGear 4] [room 3] [clear] +20
        SELECT +8 =pause_row_0 @pause down @options-row down @controls-row down @start-over-row down @title-row down @desktop-row
        up up A =asks_row_0 @start-over A down A @quit-title B down A @quit-desktop B up*4 A =pause_options_Game @options R @display right @display-flat right @display-hd B =pause_row_1
        down A =options_Controls_buttons @buttons B =pause_row_2 B +10 =playing @playing'''),
    # The two ways out of a game that end it
    'leave': (None, play(1, 2), THINGS + '''SELECT +8 =pause_row_0 down*3 A down =asks_row_1 A +200 =playing @again SELECT +8 up up =row_4 A down A +80 =Room @title'''),
    # How fast the game was, for somebody who plays and then goes to the options of the first menu
    'device': (None, play(1, 6), '''[room 3] [clear] +620 SELECT +8 up up =row_4 A down A +80 =Room A =menu_home up up A =options_Game L =options_About_row_0 =60_a_second
        @device X =says_Copied @device-copied B =menu_home'''),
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
    # With "Item" on Back, and then with "Inventory" on Confirm
    'items-third': (None, play(0, 6), MANY_THINGS + '''
        SELECT +8 =pause_row_0 down down A =buttons_row_1 down A =waits +30 B +10 =says_Item_changed B =pause_row_2 B +10 =playing
        START +8 =inventory_page_1_cell_0 @items-b right =cell_1_in_hand_-1 X =cell_1_in_hand_6 A =action_0 B =cell_1_in_hand_6 B +10 =playing
        SELECT +8 =pause_row_0 down down A =buttons_row_1 up*4 =buttons_row_9 A =waits +30 A +10 =says_Inventory_changed B B +10 =playing
        A +8 =inventory_page_1 A =action_0 @actions B =page_1_cell_0 X =in_hand_5 R =page_2 START =page_2 B +10 =playing'''),
    # The same in the window of the flat view
    'items-flat': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 @items right =cell_1 @items-second X @items-equipped A =action_0 @items-actions right =action_2 @items-drop right =action_3 @items-info A @info B +10 =page_1_cell_1
        down @items-row right A =action B L =page_0 @gear right right @gear-tunic A @gear-actions B L @pendants L @food L =page_3 @treasure right @treasure-gem L =page_2 @bags right A =page_3 START +10 =playing'''),
    # Somebody who presses several buttons at once, holds them, and doesn't wait for anything
    'hurry': (None, play(0, 6), MANY_THINGS + '''
        START&Y =inventory_page_1_cell_0_in right~40 =cell_1_in down&right =cell_2_in A&right =cell_3_action_0 A&B =cell_3_in L&R =page_1_cell_3_in down&right~40 =cell_4_in X&A =cell_4_action_0 B&START +1 Y +12 =map B +1 ''' + HURRY),
    'hurry-flat': (None, play(0, 6), MANY_THINGS + '''
        START&Y =inventory_page_1_cell_0_in right~40 =cell_1_in down&right =cell_7_in A&right =cell_8_in A&B =playing L&R X&A ''' + HURRY),
    # The save of an older version had more than there is room for
    'items-overflow': (None, play(0, 6), '''[give Bow 1] [give Hookshot] [give Potion 2] [give Rod 2] [give Boomerang] [call NovaInventory_AddSlot] [call NovaInventory_AddSlot] [call NovaInventory_AddSlot]
        [set global Inventory.Bags.5.Slots.15.ItemClass 9] [set global Inventory.Bags.5.Slots.15.ItemIndex 0] [set global Inventory.Bags.5.Slots.15.Amount 1]
        [set global Inventory.Bags.5.Slots.16.ItemClass 36] [set global Inventory.Bags.5.Slots.16.ItemIndex 1] [set global Inventory.Bags.5.Slots.16.Amount 1]
        [set global Inventory.Bags.5.Slots.17.ItemClass 37] [set global Inventory.Bags.5.Slots.17.ItemIndex 0] [set global Inventory.Bags.5.Slots.17.Amount 1] [room 3] [clear] +20
        START +8 =page_1 L =page_0 L =page_6_cell_0 @overflow right =cell_1 A @overflow-actions right A +8 @overflow-used R R =page_1 B +10 =playing'''),
    # The wizard has taken everything, the bag too
    'items-taken': (None, play(0, 6), '''[give Bow 1] [give Potion 2] [give GemBag] [room 3] [clear] +20 [call Inventory_ClearAll] +10 START +8 =inventory_page_0_cell_0 @gear right A R =page_2 @bags A
        right right R =page_0 L =page_2 B +10 =playing'''),
    'items-empty': (None, play(3, 1), '''START +8 =inventory_page_1 @items A L @gear L @bags right right A B +10 =playing'''),
    'items-drop': (None, play(0, 6), '''[give Bombs 0 5] [give Potion 1] [give Cape] [room 3] [clear] +20 START +8 A right right =action_2 A =cell_0 @dropped right A right A +12 @used START +8 B +10 @after'''),
    'map': (None, play(0, 7), '''[room 3] [clear] Y +10 =map @nothing B +10 [give Map] Y +10 @map B +10 [give Compass] Y +10 @compass B +10 [room boss] [clear] Y +10 @boss B +10
        [set global Challenges.0 1] +2 Y +10 =map @hidden B +10 =playing'''),
    'map-large': (None, play(4, 9), '''[give Map] [give Compass] [room 12] [clear] +20 Y +10 =map @map B +10 =playing'''),
    'map-village': (None, play(0, 6), '''[give Map] [give Compass] Y +10 =map @map B +10 =playing'''),
    # Somebody has seen a part of the floor. The small map stands beside the picture on a wide screen, otherwise STATUS brings it
    'map-walked': (None, play(0, 9), '''[give Map] [give Compass] [room 0] +6 [room 1] +6 [room 2] +6 [room 3] +6 [room 4] +6 [room 5] +6 [room 6] +6 [room 7] +6 [room 8] +6 [clear] +20 @playing STATUS +20 @status STATUS +20
        Y +10 =map @map B +10 =playing'''),
    # On the first floor, that has no number, and in the mines, that are half above the ground
    'map-forest': (None, ('2 play 6', 420), '''Y +10 =map @map B +10 =playing'''),
    'map-mines': (None, play(2, 10), '''[give Map] [give Compass] Y +10 =map @map B +10 =playing'''),
    # Glass, that turns into a letter on the parchment of the map, and a notice
    'letter': (None, play(0, 1), '''[room 3] [clear] +40 [call NovaUI_Say letter] +70 @asks A +70 @letter A +100 @goes-on'''),
    'notice': (None, play(0, 6), '''[room 2] [clear] +40 [call NovaUI_Say notice] +50 @notice A +20 =playing'''),
    # Nobody in the game offers this any more
    'chess': (None, play(0, 6), '''[room 3] [clear] +20 [spawn oChessBoard] +20 @board A +8 @chosen up up A +8 @moved X +30 @resign'''),
    'saved': (None, ('2 play 2\n16 save 4', 320), THINGS + '''@tent [spawn oSave] +10 =saved_row_0 @saved down =row_1 @saved-title down =row_2 @saved-desktop up up
        A +20 =playing @goes-on [spawn oSave] +10 =saved_row_0 B +20 =playing [spawn oSave] +10 =saved_row_0 down =row_1 A +60 =Room'''),
    # Somebody finds a bag, fills it, eats, looks at the map and stops at the tent. For a film: tour.py evening --film
    'evening': (None, play(0, 5), '''[room 4] [clear] [call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [give Bow 1] [give Hookshot] [give Potion 1] [give Boomerang] [give Food 3] [give Map] [give Compass]
        [give Rupee 0 128] [give HeartPiece 0 2] [give Heart 0 -2] [spawn oItem_FoodBag 0 -40] [spawn oItem_Food 36 -40] +150
        < +30 up~40 +50 @bag A +12 right~36 +50 @food A +24
        START +36 =inventory_page_1_cell_0 right +14 X +30 @hand down +10 down +10 right +34 =page_2_cell_2 @bags A +16 =page_4_cell_0 right +20 @chosen A +12 right +16 @actions A +50 @eaten B +24 =playing
        Y +100 =map @map B +24 =playing [save 6] +230 =playing down~4 right~80 +20 @tent A +40 @question A +90 =saved_row_0 @saved +20 down +20 A +60 =Room +720 >'''),
    # The run that was saved there, with the picture of the tent
    'kept': ('saved', MENU, '''=home_row_0_Continue A +300 =rupees_347 [give Rupee 0 100] +60 =rupees_447 SELECT +8 =pause_row_0 up up =row_4 @title-row A @quit-title down A +80 =Room
        A =home_row_0_Continue A +300 =rupees_347 SELECT +8 down down down =row_3 A @start-over B B +10 =playing [let oLink UpdateState 4] +600 @over down A +120 =Room A =home_row_0_New_adventure @home'''),
    'continue': ('saved', MENU, '''=menu_home_row_0 @home down down A =menu_players @players X =menu_player @player B B up up A +300 =playing @playing'''),
}
PRESS = 3  # steps that a button is held
PACE = 8   # steps from one press to the next
REST = 26  # steps until a picture


NOTES = """<p align="center"><img src="https://example.org/a.jpg" width="640" alt="Link stands in the forest below the castle, in the rain"></p>

<h2 align="center">A picture with depth</h2>

<p align="center">Every floor stands in its own light now, and the way into the castle begins on the title.</p>

<p align="center">Report bugs and share ideas on <a href="https://example.org/issues">GitHub</a>.</p>

---

## ✨ Highlights

### The HD-2D view.

<p align="center"><img src="https://example.org/b.jpg" width="640" alt="A room of the castle with two torches"></p>

Every room is a small lit model that you see from a slant, and Link walks through it as the pixel drawing of the game. The flat picture is one switch away, under **Options > Display** ([how](https://example.org/a.md)).

### A saved adventure stays.

It is there until the next Save Tent, a new adventure, your death or your victory.

## 🧭 Everything else

The [changelog](https://example.org/CHANGELOG.md) has every entry in full.

<details markdown>
<summary><b>Title, menus, map and status</b> (2)</summary>

- All menus are new, in one look and in the right shape on every screen, from the first page to the credits.
- The map is ink on parchment.

</details>

## 🔧 Fixes

- A door no longer closes twice.
- The letter Z is there in the names of items."""


class Versions(BaseHTTPRequestHandler):
    """In place of GitHub: nothing new, and this only after a while, then new versions whose file comes slowly, then an error. The newest one is a
    beta, which only a program hears of that is one itself (BEYOND_VERSION, engine/docs/PLATFORMS.md)."""
    asked, package = 0, b''

    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path == '/file':
            self.send_response(200)
            self.send_header('Content-Length', str(len(self.package)))
            self.end_headers()
            try:
                for at in range(0, len(self.package), 100_000):
                    self.wfile.write(self.package[at:at + 100_000])
                    time.sleep(0.05)
            except OSError:  # the player has left the page
                pass
            return
        Versions.asked += 1
        file = {'state': 'uploaded', 'size': len(self.package), 'digest': 'sha256:' + '0' * 64, 'browser_download_url': f'http://localhost:{self.server.server_port}/file'}
        new = [{'tag_name': tag, 'body': NOTES, 'assets': [file | {'name': f'Dungeons-of-Infinity-and-Beyond-{end}.zip'} for end in ('Linux', f'{tag}-Patch-Installer')]}
               for tag in ('v99.2.0-beta.10', 'v99.1.0')]
        answer = json.dumps(new if Versions.asked == 2 else []).encode()
        if Versions.asked == 1:
            time.sleep(1.5)
        self.send_response(200 if Versions.asked < 3 else 500)
        self.send_header('Content-Length', str(len(answer)))
        self.end_headers()
        self.wfile.write(answer)


def offer_versions(call):
    """The call with this server, in real time."""
    server = ThreadingHTTPServer(('localhost', 0), Versions)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    package = io.BytesIO()
    with zipfile.ZipFile(package, 'w') as file:
        file.writestr('README.txt', bytes(10_000_000))
    Versions.asked, Versions.package = 0, package.getvalue()
    return ['env', f'BEYOND_RELEASES=http://localhost:{server.server_port}/versions', *[word for word in call if word != '--fast']]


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
                presses += [(at, name, at + down) for name in names.split('&')]
                at += max(PACE, down + 2)
    return presses, commands, pictures, answers, (first, last or at), at + 10


def start(given, saves, steps, commands):
    """The beginning of the call that plays so many steps with these commands for the stage."""
    saves.mkdir(parents=True, exist_ok=True)
    (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (saves / 'options.ini').write_text(options(given.quality, 5))
    call = [str(given.program), '--additions', str(given.build / 'stage/beyond.pack'), '--saves', str(saves), '--hidden', '--fast', '--strict',
            '--seed', '6', '--screen', given.size, '--steps', str(steps), *given.more]
    return call + (['--touch', given.touch] if given.touch else [])


def play_and_listen(call, data):
    done = subprocess.run([*call, str(data)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    return done.returncode, done.stdout


def fingers(given, folder):
    """Where the buttons lie on this touch screen, in pixels of the window. The game's part of it has 16:9 and lies in its middle. An
    upright window gives it 4:3, the buttons are below it, and both together lie there, or below a notch."""
    _, told = play_and_listen(start(given, folder / 'saves', 40, ['30 touch']), given.data)
    places = {name: (float(x), float(y), float(width)) for name, x, y, width in re.findall(r'(\w+) ([-\d.]+) ([-\d.]+) ([-\d.]+)', re.search(r'\[stage\] 30 (.*)', told)[1])}
    width, height = map(int, given.size.split('x'))
    left, top = max(0, (width - height * 16 / 9) / 2), max(0, (height - width * 9 / 16) / 2)
    if height >= width:
        density, _, notch = [*map(float, given.touch.split(':')), 0, 0][:3]
        buttons = min(height * 0.52, density * 430)
        high = min(width * 3 / 4, height - buttons)
        left, top = (width - high * 4 / 3) / 2, max(notch, (height - high - buttons) / 2)
    x, y, wide = places.pop('pad')
    places |= {'up': (x, y - wide * 0.3), 'down': (x, y + wide * 0.3), 'left': (x - wide * 0.3, y), 'right': (x + wide * 0.3, y)}
    places['TAP'] = (width / 2 - left, height / 3 - top)
    return {name: (round(left + place[0]), round(top + place[1])) for name, place in places.items()}


def walk(given, name, folder):
    saves_of, (begin, at), text = WALKS[name]
    presses, commands, pictures, answers, seen, steps = read(text, at)
    shutil.rmtree(folder, ignore_errors=True)
    saves = folder / 'saves'
    if saves_of and saves_of != 'damaged':
        shutil.copytree(folder.parent / saves_of / 'saves', saves)
    call = start(given, saves, steps, [*begin.split('\n'), *commands])
    if saves_of == 'damaged':
        (saves / 'Users').write_bytes(bytes(range(64)))
    if given.touch:
        call += ['--fingers', ','.join(f'{down}:{given.fingers[name][0]}:{given.fingers[name][1]}:{up}' for down, name, up in presses)]
    else:
        call += ['--input', ','.join(f'{down}:{BUTTONS[name]}:{up}' for down, name, up in presses)]
    if given.pictures:
        call += ['--shots', ','.join(map(str, pictures.values())), '--shots-to', str(folder)]
    if name == 'updates':
        call = offer_versions(call)
    call = ['timeout', '900', 'nice', *call]
    if given.film:
        code, told = film([*call, '--film', f'{seen[0]}:{seen[1]}', '-', str(given.data)], given.size, 1, folder)
    else:
        code, told = play_and_listen(call, given.data)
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
    parser.add_argument('--size')
    parser.add_argument('--quality', type=int, default=3)
    parser.add_argument('--touch', metavar='PIXELS')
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
    # Options > About says what this runs on. A picture of it is about no computer of ours
    os.environ.update(CFW_NAME='ROCKNIX', CFW_VERSION='20250517', DEVICE_NAME='Retroid Pocket Flip 2')
    given.build = given.build.resolve()
    given.size = given.size or ('2400x1080' if given.touch else '640x480')
    given.program = given.program or given.build / 'beyond'
    out = given.out or given.build / 'tour'
    others = set(FLAT) if given.quality == 0 else set(FLAT.values())
    wanted = given.walks or [name for name in WALKS if name not in others]
    needed = {WALKS[name][0] for name in wanted}
    given.fingers = fingers(given, out / 'touch') if given.touch else {}
    count, steps, began = 0, 0, time.monotonic()
    for name in [name for name in WALKS if name in wanted or name in needed]:
        mistakes, length = walk(given, name, out / name)
        count += len(mistakes)
        steps += length
        print(f'{name}: {"good" if not mistakes else ""}', *mistakes, sep='\n  ' if mistakes else '', flush=True)
    print(f'{count} mistakes in {steps} steps, {time.monotonic() - began:.1f} s')
    return 1 if count else 0


if __name__ == '__main__':
    sys.exit(main())
