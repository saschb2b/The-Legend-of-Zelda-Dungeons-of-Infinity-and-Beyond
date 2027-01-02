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
tour.py --touch 3 --glass pad:150   the same with buttons that somebody has chosen: the D-pad (pad) or the stick, and their size in percent.
                                Without it they are as a new player has them, and so is the size with "--glass stick" alone.
                                stick:100:swapped for one who has the stick on the right and A, B, X and Y on the left
tour.py taps --more --every 2   as a slow device shows it: only every 2nd step has a picture, and a finger waits a little longer. Not for all walks: the
                                game throws other dice then, and the numbers of what the statistics are told are others, too
tour.py --without benchmark,options  all but these
tour.py --more --one-picture-in 10   for a slow program, as one with the sanitizers: all as always, but the graphics chip draws only one picture of ten
tour.py --jobs 4                so many walks at once, for a computer that has nothing else to do
tour.py --language xx           in the made-up language (tools/beyond.py text xx). On every picture it looks for words that stand in no file, for what is cut off,
                                and for texts that lie over one another. --language fr or some/fr.po is another language, where it looks for the last two
tour.py --language xx --change  the game speaks English and changes to it before each picture, as somebody would who chooses it there
tour.py --list                  the walks and their pictures

A walk is a line of words, one after the other:
  A B X Y L R START SELECT STATUS up down left right   presses a button. down*3 presses it three times, down~40 holds it for 40 steps,
                                                       A&down presses both at once
  2A 2START     the same on a second gamepad, one for the PlayStation. All walks for --touch have none of this and of the next three,
                                                       but for those that are written for that phone (taps-phone)
  ESCAPE CTRL   a key: also ALT, ENTER, SHIFT, TAB, SPACE, BACK, F1, PGUP, PGDN, M, Z, the arrows as UP, DOWN, LEFT and RIGHT, and every letter as w or k.
                A walk with nothing but keys has no gamepad beside them
  110,197       a finger on this place of a page, in its units (docs/MENUS.md). 60,180>60,90~20 slides from there to the second one in 20 steps, and
                60,180>60,90~20@name takes a picture before it leaves, and 60,180>60,90~20=text_here or ~20@name=text_here asks then
  A>60,-30~20   a finger that comes down on this button and slides so far from there. PAD is the middle of the D-pad
  OFF~40        the gamepad is switched off for so many steps
  CLOSE         somebody closes the window
  TAP           a finger on the picture, where no button is. A gamepad presses A
  +40           waits so many steps
  @name         takes a picture, when everything has come to rest
  =text_here    the stage has to answer with this text (see State in stage/Create_0.gml). An underscore stands for a space.
                =hints_status; asks which hints can be seen instead (Hints there), =signs_J_K which keys they name, and =keys_map_M_none, which an action has
                =seats_0_light_1 asks who has which controller (keys for the keyboard) and on which one the light asks for a friend (-1: on none)
                =join_clear asks if the light and its word have room beside the hero, the prices and the other prompt
  END           the program has to be over by now
  < and >       a film begins and ends here, otherwise it shows the whole walk
  [give Bow 1]  a command for the stage, see scene.py"""
import argparse
import difflib
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'engine/tools'), str(ROOT / 'engine/tests')]
import po  # noqa: E402
import seen_texts  # noqa: E402
import translations  # noqa: E402
from bad_server import BadServer  # noqa: E402
from scene import NEEDS_EVERY_PICTURE, every_picture, fill_memory, film, last_words, options, sheet, speaks  # noqa: E402

BUTTONS = {'B': 0, 'A': 1, 'TAP': 1, 'X': 2, 'Y': 3, 'L': 4, 'R': 5, 'SELECT': 8, 'START': 9, 'STATUS': 11, 'up': 12, 'down': 13, 'left': 14, 'right': 15, 'OFF': 16}
KEYS = {'BACK': 8, 'TAB': 9, 'ENTER': 13, 'ESCAPE': 27, 'SPACE': 32, 'PGUP': 33, 'PGDN': 34, 'LEFT': 37, 'UP': 38, 'RIGHT': 39, 'DOWN': 40, 'M': 77, 'Z': 90, 'F1': 112,
        'SHIFT': 160, 'CTRL': 162, 'ALT': 164, **{letter: ord(letter.upper()) for letter in 'abcdefghijklmnopqrstuvwxyz'}}  # by GameMaker's numbers
MENU = ('2 menu', 60)  # the first command, and when the player begins to press buttons


def play(character, floor):
    return f'2 play {character}\n16 floor {floor}', 260


# Walks that are another one in the flat view, or none. Chance builds other floors there
FLAT = {'options': 'options-flat', 'items': 'items-flat', 'hurry': 'hurry-flat', 'taps-game': 'taps-items-flat', 'taps-answers': 'taps-answers-flat', 'first-press': 'first-press-flat',
        'keys': 'keys-flat', 'ways': 'ways-flat', 'taps-display': None, 'look': None, 'run-timer': None, 'run-timer-again': None, 'door-light': None, 'door-light-again': None,
        'evening': None, 'hints': None, 'taps-phone-answers': 'taps-phone-answers-flat', 'taps-phone-sign': 'taps-phone-sign-flat', 'taps-phone': None,
        'taps-phone-layout-title': None, 'taps-phone-layout-upright': 'taps-phone-layout-upright-flat'}
# And from 10:11 on, where the bag has its parts one below the other, so there is something above its first row
HIGH = {'items': 'items-high', 'items-early': None}
# Walks that are nothing for a finger: "Status" is on the glass itself, so no hint names it, and "Pause" is not there while the bag is open.
# `look` counts rows, and a phone has four more above them
NOT_TOUCH = {'hints', 'ways', 'ways-flat', 'hurry', 'hurry-flat', 'look'}
# Walks that are nothing for another language: a finger falls on the place of a word that is longer there, or the presses are counted for the pages of a message
ONLY_ENGLISH = {'taps', 'taps-items-flat', 'statistics-tapped', 'first-answer', 'first-press', 'first-press-flat', 'strange-list', 'broken'}
# Walks by finger that are written for one phone, held across or upright: what they look for lies elsewhere in any other window, on larger buttons and in another language
PHONE = 'taps-phone'
HURRY = '''START&SELECT +12 =inventory_page_1_cell_0_in SELECT +2 B +2 START +12 =playing B +2 B +2 SELECT +12 =pause_row_0 down~50 =pause_row_1 B&A +12 =playing
        START +1 B +1 START +1 B +12 =playing Y +1 B +1 Y +12 =map B +20 =playing'''
LOST = '''[room 8] [clear] +20 OFF~40 +20 =playing left +12 OFF~40 +20 =pause_row_0 A +12 =playing
        [beside oPot 0 16] [face up] +14 A +40 =hints_status_throw; OFF~40 +20 =pause_row_0 B +12 =hints_status_throw; A +60 =hints_status;
        [leave] +20 OFF~100 +20 =pause_row_0 SELECT +12 =playing SELECT +8 down =pause_row_1 OFF~40 +20 =pause_row_1 B +12 =playing
        [floor 6] +300 [room 13] +20 [give Rupee 0 90] [beside oItem 0 24] [face up] +20 A +20 =dialogue OFF~40 +20 =dialogue B +20 =playing =rupees_90 +20 =playing'''
TWO_HANDS = {'begin': 'SPACE', 'up': 'w', 'down': 's', 'left': 'a', 'right': 'd', 'sword': 'j', 'act': 'k', 'item': 'l', 'map': 'M', 'status': 'TAB', 'bag': 'ENTER', 'before': 'q', 'after': 'e',
             'yes': 'k', 'no': 'j', 'asked': 'j', 'signs': 'J_K_L_TAB,_ENTER_ESC;'}
ONE_HAND = {'begin': 'CTRL', 'up': 'UP', 'down': 'DOWN', 'left': 'LEFT', 'right': 'RIGHT', 'sword': 'CTRL', 'act': 'ALT', 'item': 'Z', 'map': 'M', 'status': 'F1', 'bag': 'i', 'before': 'PGUP', 'after': 'PGDN',
            'yes': 'CTRL', 'no': 'ALT', 'asked': 'ESCAPE', 'signs': 'CTRL_ALT_Z_F1,_ENTER_ESC;'}
HANDS = '''=Room {begin} =menu_home_row_0 =signs_J_K_L_TAB,_ENTER_ESC; {down} =row_1 {up} =row_0 {yes} =menu_setup_row_4 {no} =menu_home_row_0 ENTER =menu_setup_row_4 ESCAPE =menu_home_row_0 {yes} {yes} +400 =playing
        {up}~20 =facing_up =signs_{signs} {left}~20 =facing_left SHIFT&{right}~20 =facing_left {right}~12 =facing_right [give Sword 1] {sword} +2 =state_12 +30 =state_1
        [give Boomerang] [spawn oPot 0 -18] [face up] +14 =hints_status_item_lift; @lift {act} +40 =hints_status_item_throw; {act} +60 =hints_status_item; {item} +4 =state_ +60
        {bag} +8 =inventory_page_1_cell_0 {right} =cell_1 {after} =page_2 {before} =page_1 @bag {bag} +10 =playing ENTER +8 =inventory {no} +10 =playing ENTER +8 {yes} =action_0 {no} ESCAPE +10 =playing
        {map} +10 =map {map} +10 =playing {status} +10 =playing {status} +10 =playing ESCAPE +8 =pause_row_0 {down} =row_1 {yes} =pause_options {after} =options_Display {before} =options_Game {no} =pause_row_1 {no} +10 =playing
        [save 4] +320 =playing {down}~4 {right}~80 +20 {act} +60 =dialogue_asks_0 @question {asked} +20 =playing {act} +60 {right} {left} {act} +90 =saved_row_0 @saved {yes} +20 =playing'''


def stairs(number, right):
    """Stairs so many pixels to the right of Link, from his feet down over the lower edge of the picture"""
    large = {'image_xscale': 3, 'image_yscale': 8, 'IsStairs': 1}
    return f'[spawn oWall {right} 70 Way {number}] ' + ' '.join(f'[set oWall:Way={number} {name} {value}]' for name, value in large.items())


# On the glass the options say first how one moves there, how large and how clear the buttons are, and where they lie. Who comes back stands on the row from before
def ON_GLASS(walk):
    walk = walk.replace('=options_Controls_row_0 A', '=options_Controls_row_0 down*4 A', 1)
    return walk.replace('=options_Controls_row_0 A', '=options_Controls_row_4 A').replace('=Controls_row_0', '=Controls_row_4')


# Flat has CRT instead of the camera and HD-2D rows. Row 4 then controls blood and remains.
DISPLAY_FLAT = '''down =Display_row_1 @display-crt down =Display_row_2_at_0 @display-pixels right =Display_row_2_at_1 left =Display_row_2_at_0
        down =Display_row_3_at_0 @display-integer right =Display_row_3_at_1 left =Display_row_3_at_0 down =Display_row_4_at_1 @display-gore'''
DISPLAY_HD = '''down @display-camera down @display-quality right @display-quality-low left
        down @display-blur left left right right down =Display_row_4_at_0 @display-extended down @display-pixels down @display-integer down @display-gore'''
OPTIONS = '''
        up up A =options_Game_row_0 @game down @game-messages down @game-title down @game-seasons A @game-seasons-on A
        down =Game_row_4_at_1 @game-lantern A =Game_row_4_at_0 @game-lantern-off X down A =Game_row_4_at_1 R =options_Display @display-view up @display-benchmark up @display-rate A @display-rate-on A @display-rate-details A
        up @display-limit A @display-limit-30 A up @display-window A @display-full A down*4 =Display_row_0
        {display}
        R =options_Audio @music left*3 @music-quiet right*3 down @sound down @vibration R =options_Controls @gamepad down @keyboard
        R =options_Accessibility @accessibility R =options_About @updates down @credits-row [call NovaCreditsCheck] L L L L =options_Display X =asks_row_0 @defaults B =options_Display
        R R R R =options_About_row_1 A =menu_credits @credits R @credits-2 R @credits-3 R @credits-4 R @credits-farewell R @credits-beyond B =menu_options up A =menu_updates_error @updates-nowhere B
        =menu_options B =menu_home'''

THINGS = '[give Sword 2] [give Shield 1] [give Tunic 1] [give Gloves 1] [give Lamp 1] [give HeartPiece 0 3] [give Heart 0 2] [give Rupee 0 347] '
MANY_THINGS = THINGS + '''[call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [give BombBag] [give Bombs 0 12] [give ArrowQuiver] [give Arrows 0 24]
    [give GemBag] [give FoodBag] [give PendantBag] [give Bow 1] [give Hookshot] [give Potion 2] [give Rod 2] [give Boomerang] [give Gem 3 4] [give Gem 5 2] [give Kinstone 1 2] [give Food 3 2] [give Food 1]
    [give Pendant 3] [give Pendant 5] [give Map] [give Compass] [give MoonPearl] [room 3] [clear] +20'''
ON_KEYS = THINGS + '''[room 7] +20 [place 88 414] [face up] +14 ALT +60 =dialogue_asks_0 @machine ESCAPE +20 =playing =rupees_347 ALT +60 ALT +200 =dialogue ALT +20 =playing =rupees_332
        ALT +60 CTRL +200 CTRL +20 =playing =rupees_317 [room 13] +30 [place 114 79] [face up] +14 ALT +60 =dialogue_asks_0 @offer AGAIN +600 ENTER +200 =rupees_237
        [save 6] +230 =playing down~4 right~80 +20 ALT +60 =dialogue_asks_0 @tent ESCAPE +20 =playing ALT +60 ALT +90 =saved_row_0 ALT +20 =playing'''
FIRST_PRESS = THINGS + '''[give Bow] [room 13] +30 [place 114 79] [face up] +14 A +60 =dialogue_asks_0 ESCAPE +20 =playing A +60 =dialogue_asks_0 2B +1900 =dialogue_asks_0 B +20 =playing
        A +60 =dialogue_asks_0 CANCEL +20 =playing A +60 =dialogue_asks_0 365,241 +20 =playing =rupees_347
        Y +10 =map ESCAPE +20 =playing Y +10 =map 2B +1900 =map B +20 =playing Y +10 =map +600 M +20 =playing ESCAPE +8 =pause_row_0 SELECT +20 =playing
        START +8 =inventory ESCAPE +20 =playing START +8 =inventory 2START +1900 =inventory START +20 =playing START +8 A =action_ ESCAPE +20 =playing
        SELECT +8 =pause_row_0 ESCAPE +20 =playing SELECT +8 =pause_row_0 2SELECT +20 =playing 2SELECT +8 =pause_row_0 SELECT +20 =playing SELECT +8 down A =pause_options ESCAPE +8 =pause_row_1 A =pause_options 2B +8 =pause_row_1 B +20 =playing
        [spawn oSave] +10 =saved_row_0 ESCAPE +20 =playing'''

TELL_ADVENTURE = '=menu_statistics_row_0 right A =menu_home_row_0 A =menu_setup_row_4 [hold told-2] A +399 =playing [safe] '
TELL_STORE = TELL_ADVENTURE + '[floor 6] +300 [room 13] +30 '

# name: (whose saves it begins with, 'damaged' or 'interrupted' for such a file, with a / one of tests/players, 'new' for a start without any option as well,
# how it begins, the walk)
WALKS = {
    # On a copy without network play, Options follows the one co-op row. A second controller joins only in play.
    'together-offline': (None, MENU, """down*2 =home_row_2_Split-screen_co-op @home down =home_row_3_Options up A =together_couch_off =row_0_New_adventure @couch
        A =menu_setup_row_4 B =together_couch_off B =home_row_2_Split-screen_co-op A A A +400 =playing =seats_0_light_1
        SELECT +12 down*3 =pause_row_17 @no-invite B +12 =playing 2START +60 =seats_0_1_light_-1"""),
    'together-home': (None, MENU, """down*2 =home_row_2_Split-screen_co-op A =together_couch_off @couch B =home_row_2_Split-screen_co-op
        down =home_row_3_LAN_co-op @home A =together_choose_off @choose down A =wheels_off @wheels B =together_choose_off =row_1 B =home_row_3_LAN_co-op"""),
    'together-damaged': ('strange/run', MENU, """down*3 A =together_couch_off A =menu_save-error B =together_couch_off =row_0_Continue B =home_row_3_Split-screen_co-op
        down A =together_choose_off A =menu_save-error A =together_choose_off =row_0 B =home_row_4_LAN_co-op"""),
    # Stay offline. A LAN invitation works and neither X nor a failed local search can change that choice.
    'together-title': (None, MENU, """=internet_off_answer_0 A +36 down*3 =home_row_3_LAN_co-op @home A =together_choose_off =row_0 @choose
        down @join A =wheels_off A +38 =failed_off X +24 =failed_off B B up A +300 =pause_together_host_open @waiting X +24 =host_open B =pause_row_"""),
    'together-missing': (None, MENU, """down*3 A down A =wheels_off right down A +12 =guest_looking @looking +38 =failed_off @missing A =wheels_off =wheel_1_code_0-2-2-3"""),
    'together-denied': (None, MENU, """down*3 A down A =wheels_off A +38 =failed_off @denied B =wheels_off"""),
    'together-settings': (None, MENU, """down*3 A down A =wheels_off A +38 =failed_off A +30 =guest_looking +45 =failed_off B =wheels_off"""),
    'together-near': (None, play(0, 6), """[room 3] [clear] +20 SELECT +12 down*3 A +40 =host_open @waiting A =internet_open_answer_0 @internet
        +24 A =host_open @local A +12 =playing"""),
    'together-online': (None, play(0, 6), """[room 3] [clear] +20 SELECT +12 down*3 A +40 =host_open X =internet_open_answer_0
        +24 down A =host_open @allowed A +12 =playing"""),
    'together-retry': (None, play(0, 6), """[room 3] [clear] +20 SELECT +12 down*3 A +40 =host_open X =internet_open_answer_0
        +24 down A =host_open =service_offline @failed X +8 =host_open =service_online @again A +12 =playing"""),
    'together-away': (None, MENU, """down A +36 down*3 A down A =wheels_off A +38 =failed_off B =wheels_off"""),
    # A friend over the internet. --together-test makes Robin knock and answers only the code 3-7-0-11.
    'together': (None, MENU, """
        =internet_off_answer_0 @internet down X +24 =privacy_off_answer_1 @privacy A =privacy_off_answer_1 B +24 =internet_off_answer_1 A +36 =menu_home
        down*2 =row_2_Split-screen_co-op @home A =together_couch_off @couch B =home_row_2 down =row_3_Online_co-op A =together_choose_off @choose
        up A =wheels_off @wheels
        =wheel_0_code_0-1-2-3 right down A +10 =guest_looking +24 =failed_off @missing B =wheels_off =wheel_1_code_0-2-2-3
        left down*3 right down*5 right up*2 right up*4 =wheel_3_code_3-7-0-11 @code A =guest_looking +26 =guest_joining @joining +44 =guest_together
        [play 0] +300 SELECT +12 up =pause_row_9 @leave A =asks_row_0 @leave-ask B =pause_row_9 A down A +16 =playing"""),
    # Two axes on the same stick, then the keys. A glass stick can have only one finger on it.
    'together-keys': (None, MENU, """
        DOWN ENTER +36 DOWN*2 ENTER =together_couch_off ESCAPE =home_row_2 DOWN ENTER right&down =together_choose_off =row_0 down A right&down =wheel_0_code_0-1-2-3
        RIGHT DOWN =wheel_1_code_0-2-2-3 ESCAPE =together_choose ENTER =wheel_0_code_0-2-2-3 ESCAPE ESCAPE =menu_home_row_3_Online_co-op"""),
    'together-host': (None, play(0, 6), """[room 3] [clear] +20 SELECT +12 down*3 =pause_row_7 @invite A +24 down A =host_asking +30 =host_open @waiting
        A +12 =playing SELECT +12 =pause_row_0 @small B +12 =playing +100 =knock_knocking_answer_0 @knock A =pause_row_0 B +190 =knock_knocking_answer_0
        +24 down A +48 =playing SELECT +12 up =pause_row_8 @friends A =asks_row_0 @goodbye down A +14 =playing SELECT +12 down*3 =pause_row_7"""),
    # Robin knocks while the host is alone. Iris and Finn knock during play. The middle place is empty after Iris goes.
    'together-four': (None, play(0, 6), """[room 3] [clear] +20 SELECT +12 down*3 A +24 down A +42 =host_open @waiting A +209 =knock_knocking_answer_0 @alone
        down A +48 =playing SELECT +12 down A =pause_together_code_together @one A +210 =knock_together_answer_0 @iris down A +48 =playing
        SELECT +12 down A =pause_together_code_together @two A +210 =knock_together_answer_0 @finn down A +48 =playing
        SELECT +12 =pause_row_0 @host up*3 =pause_row_15 A =asks_row_0 @one-leaves down A +18 =playing
        SELECT +12 down =pause_row_10 @gap A =pause_together_code_together @empty B =pause_row_10 up*2 =pause_row_8 A =asks_row_0 @all-leave down A +18 =playing SELECT +12 down*3 =pause_row_7"""),
    'together-four-guest': (None, MENU, """down A +36 down*3 A down A down*3 right down*6 right up*2 right up*4 =wheel_3_code_3-7-0-11 A +100 =guest_together
        [play 0] +300 SELECT +12 down =pause_row_9 @guest A =asks_row_0 @leave B =pause_row_9 A down A +16 =playing"""),
    'taps-together': (None, MENU, """
        200,155 +36 110,174 =together_choose_off 200,112 =wheels_off
        74,150 74,150 74,150 158,150 158,150 158,150 158,150 158,150 158,150 242,70 242,70 326,70 326,70 326,70 326,70 =wheel_3_code_3-7-0-11
        295,241 =guest_looking 365,241 =wheels_off 365,241 =together_choose 200,112 =wheels_off =wheel_0_code_3-7-0-11
        365,241 =together_choose +8 200,78 +300 =pause_together_host_open 295,241 +15 =playing +180 =knock_knocking_answer_0 200,163 +50 =playing
        SELECT +16 110,175 =pause_row_8_asks_row_0 200,149 +18 =playing"""),
    # Somebody starts the game for the first time
    'first': (None, MENU, '''
        =menu_home_row_0 @home down =row_1 down*4 @quit =row_5_Quit_game down
        A =menu_setup_row_4 @begin up =row_3 @randomizer up =row_2 @challenges left =setup_row_2_with_0-0-0000 @explorer right right @second-quest right @master-quest up @bonus-none right*4 @bonus
        up =row_0 @hero right right @hero-monkey right*3 @hero-penguin left*7 X @hero-random down down
        A =menu_challenges_row_0 @survival right down right right @survival-changed R =row_0 @dungeon down right R @restrictions left
        X =asks_row_0 @defaults B =challenges_row_0 X down =asks_row_1 A @restored B =menu_setup B =menu_home
        down*4 A =options_Game_row_0 B =menu_home X =menu_updates @updates B =menu_home'''),
    # Randomizer setup, custom seed entry, defaults reset, and pause hash display
    'randomizer': (None, MENU, '''
        =menu_home_row_0 A =menu_setup_row_4 up =row_3_with_0-0-000000000000_as @setup-off right =row_3_with_0-0-000000000000-r0:111 @setup-on
        A =menu_randomizer_row_0_with_0-0-000000000000-r0:111 @randomizer-on
        A =menu_seed_row_0_typed__cell_0 @seed-empty
        A right A right A right A right A down left*4 A =typed_123456 @seed-typed
        down right*2 A =menu_randomizer_row_0_with_0-0-000000000000-r123456:111 @randomizer-seeded
        down =row_1 A =r123456:011 @enemizer-off A =r123456:111 down =row_2 @bosses down =row_3 @items
        X =asks_row_0 @defaults B =randomizer_row_3 X down =asks_row_1 A =menu_randomizer_row_3_with_0-0-000000000000_as @reset
        up*3 A A right A right A right A right A down left*4 A down right*2 A down A down A down A =menu_randomizer_row_3_with_0-0-000000000000-r123456:111
        B =menu_setup_row_3_with_0-0-000000000000-r123456:111 @setup-custom
        left =r0:111 left =000000000000_as right =r0:111 right =r123456:111
        down =menu_setup_row_4 A +400 =playing SELECT +12 =pause_row_0 @pause-randomizer B +12 =playing'''),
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
    # Continue is the first local choice. Cancelling both setup and its replacement question must leave the save in place.
    'together-saved': ('book', MENU, """=home_row_0_Continue_as_Mira @home down*3 =row_3_Split-screen_co-op A =together_couch_off =row_0_Continue @couch
        down A =menu_setup_row_4 A =menu_replace_row_0 B =menu_setup_row_4 B =together_couch_off =row_1_New_adventure B =home_row_3_Split-screen_co-op
        down =row_4_Online_co-op A down A =wheels_off B B =home_row_4_Online_co-op up A =row_0_Continue A +400 =playing"""),
    # The home page of somebody who has played, and all that can be done with players
    'players': ('book', MENU, '''
        =menu_home_row_0 @home down =row_1 A =menu_setup B down A =menu_players @players down down @players-third A =menu_home_row_0 @home-bo
        down A A =menu_replace_row_0 @replace down @replace-begin B =menu_setup B =menu_home down A =menu_players
        X =menu_player_row_0 @player right =row_1 A =menu_rename =typed_Bo @rename L L A right right A =typed_AC @rename-typed down*3 @rename-letters R B =menu_player
        right right =row_0 left =row_2 @player-delete A =asks_row_0 @delete A =row_2 B =menu_players
        down down =row_4 @players-new A =menu_setup B =menu_players up A =menu_home @home-old A =menu_save-error @save-error B =menu_home'''),
    # Whoever looks at another player, gives that one a new name or deletes one stays who he was. Only the list and "Play" change that
    'edit': ('book', MENU, '''
        =home_row_0_Continue_as_Mira down down A =menu_players_row_0 down X =menu_player_row_0 @page B =menu_players_row_1 B =menu_home_row_2_Change_player_as_Mira @still
        A down down X right A =typed_Bo L A down*5 right right A =menu_player_row_1 B B =menu_home_row_2_Change_player_as_Mira A down X right right A down A =menu_players B =as_Mira
        A down X A =menu_home_row_0_Continue_as_BA @plays down down A X right right A down A =menu_players B =as_Mira'''),
    # The glass of a page goes away by itself, as it does on the way into the game. The buttons do nothing any more
    'dissolve': ('book', MENU, 'down A =menu_setup_row_4 [let oMenu NovaMenu_Dissolve 40] +20 up B +40 =menu_setup_row_4 @gone'),
    # From the title into the menu and back, faster than the camera, by somebody who doesn't look at it
    'title': ('book', ('1 state', 100), '''
        =opening A =menu_home_row_0 B +4 =standing A =menu_home_row_0 down down A =menu_players @quick B =menu_home_row_2 @home +60 B +4 =standing +20 A&down +4 =menu_home A&down +20 X +10 =menu +60 @again
        B +20 =menu_home B +4 =standing +20 TAP +4 =menu_home_row_0'''),
    # From the title into a new adventure, through its pages and back. For a film: tour.py way --film
    'way': (None, ('1 state', 100), '''
        < +90 A =menu_home_row_0 +150 A =menu_setup_row_4 +40 up*2 +20 right +50 left +20 up up +20 right +40 right +60 down*4 +30 @ready A +240 =playing @storm
        up~40 +30 START +8 =inventory_page_1_cell_0 +50 @items B +24 Y +10 =map +60 @map B +24 SELECT +8 =pause_row_0 +50 @pause down +14 A =pause_options_Game +30 R =options_Display +50 @options B +20
        down*4 +20 A =asks_row_0 +24 down +24 @quit A +90 =standing +540 >'''),
    # The very first start (docs/MENUS.md): the first touch leads from the title into the forest. The main menu comes when this adventure is left, and knows
    # that one. For a film: tour.py first-touch --film
    'first-calm': ('new', ('1 state', 100), '''
        =Room [call NovaFirstCalmCheck] A +2 =menu_first +60 A +60 =playing'''),
    'first-touch': ('new', ('1 state', 800), '''
        < +60 =Room @title A +2 =menu_first +10 @leaves +70 @flies +200 =playing @forest up~30 =facing_up_state_1 +20 > SELECT +8 =pause_row_0 up up A down A +80 =Room
        A =menu_home_row_0_New_adventure_as_Link @home A =menu_setup_row_4_with_0-0-000000000000'''),
    # Whoever touches the picture before the place is there, and goes on doing that
    'first-hurry': ('new', ('1 state', 46), '''=Room TAP +2 =menu_first TAP +4 TAP +4 TAP +60 TAP +60 =playing up~30 =facing_up_state_1'''),
    'first-keys': ('new', ('1 state', 100), '''=Room ENTER +2 =menu_first +60 k +60 =playing UP~30 =facing_up_state_1 ESCAPE +8 =pause_row_0 UP*2 ENTER DOWN ENTER +80 =Room SPACE =menu_home_row_0_New'''),
    # Somebody has been there: without a player, but with an option that they have chosen
    'first-option': (None, ('1 state', 100), '''=Room A +2 =menu_home_row_0_New_adventure'''),
    # What somebody chose before their first adventure is still so in it
    'first-choices': (None, MENU, '''
        =menu_home_row_0_New up up A down =options_Game_row_1_at_1 A =row_1_at_0 R R =options_Audio_row_0 right*3 =row_0_at_3 left*3 =row_0_at_0 down right*2 =row_1_at_2 left*2 =row_1_at_0 B =menu_home_row_4
        down down A =menu_setup_row_4 A +400 =playing SELECT +8 =pause_row_0 down A down =pause_options_Game_row_1_at_0 R R =options_Audio_row_0_at_0 down =row_1_at_0'''),
    # Deletes one, renames one
    'names': ('book', MENU, '''
        down down A X right right A down =asks_row_1 A =menu_players_row_0 @deleted down A down down A X right A L*8 =typed @empty-name
        up*7 down*5 right right A @no-name up*7 A R A =typed_A_A down*6 A =menu_player_row_1 @renamed B =menu_players'''),
    # Choose Classic during play and reopen the game at its menu. Defaults belong to one tab.
    'menu-text': ('new', play(0, 1), '''
        [clear] SELECT +12 down A L =options_Accessibility_row_0_at_0_menu_text @clear left =at_1_menu_text @classic
        L X down A R =options_Accessibility_row_0_at_1_menu_text B =pause_row_1 @pause B +12 =playing'''),
    'menu-text-again': ('menu-text', MENU, '''
        @home up up A R*4 =options_Accessibility_row_0_at_1_menu_text @kept
        X B =at_1_menu_text X down A =at_0_menu_text @reset B =menu_home @clear-home'''),
    'accessibility-pause': (None, play(0, 1), '''
        [clear] [call NovaAccessibilityCheck] SELECT +12 =pause_row_0 down A =pause_options_Game L down =options_Accessibility_row_1_at_0_between right =at_1 down =row_2_at_0 @still
        down =row_3_at_10 left*5 =at_5 @half B =pause_row_1 B +12 =playing'''),
    'accessibility': ('book', MENU, """
        up up A R*4 =options_Accessibility_row_0_at_0_menu_text down =row_1_at_0 @between A =row_1_at_1 @fade A =row_1_at_2 @fly down =row_2_at_10 @shaking
        left*10 =at_0 @still down =at_10 @flashes left*10 =at_0 @glow
        down =at_1 @fire A =at_0 @steady down =at_0 @dark right*10 =at_10 @lighter
        up*7 =at_0_assist_hearts @hearts A =at_1 @hearts-on A down =at_0 @rupees A =at_1
        X =asks_row_0 @restore down A =at_0 down =row_0_at_0_menu_text down =at_0_between down =at_10 down =at_10 down =at_1 down =at_0 B =menu_home"""),
    'door-light': ('new', play(0, 1), '''
        [clear] SELECT +12 down A L down*6 =options_Accessibility_row_6_at_1_door_light @door A =at_0_door_light @off B B +12 =playing'''),
    'door-light-again': ('door-light', play(0, 1), '''
        [clear] SELECT +12 down A L down*6 =options_Accessibility_row_6_at_0 @kept
        X =asks_row_0 down A =options_Accessibility_row_6_at_1 @reset B B +12 =playing'''),
    'guest-interface': ('new', play(0, 1), '''
        [clear] [call NovaNet_CheckUI 1] SELECT +12 =pause_row_0 @pause B +20 =playing
        [call NovaNet_CheckUI 0] START +12 =inventory_page_1_cell_0 @items B +20 =playing'''),
    # Set it with a controller, close the game and come back. The pause menu reads the same option and can restore its default.
    'run-timer': ('new', play(0, 1), '''
        [clear] SELECT +12 down A R down*4 =Display_row_4_at_0 @full right =Display_row_4_at_1 @framed right =Display_row_4_at_2 @stage left
        down*4 =Display_row_8_at_0 @off A =Display_row_8_at_1 @on B B +20 =playing'''),
    'run-timer-again': ('run-timer', play(0, 1), '''
        [clear] [set global Time_PlayingTotalSaved 3745000000] +30 =playing @hour
        [call NovaTimerCheck 0] +30 @paused [call NovaTimerCheck 1] +30 [call NovaTimerCheck 2] +30 @finished [call NovaTimerCheck 3]
        SELECT +12 down A R down*4 =Display_row_4_at_1 down*4 =Display_row_8_at_1 @kept
        X =asks_row_0 down A =Display_row_8_at_0 @reset up*4 =Display_row_4_at_0 B B +20 =playing @without'''),
    # Two nearby heroes, first without the setting and then with it. Come back with the same options and restore Display defaults.
    'split-screen': ('new', play(0, 1), '''
        [room 4] [clear] [most 4] [near 115 148] up +20 2A +50 @together [call NovaSplitCheck 3]
        SELECT +12 down A R up*4 =at_0_split_screen @dynamic right =at_1_split_screen @always B B +45 =playing @two [call NovaSplitCheck 1 2]
        [call NovaParty_Come -1] +45 @three [call NovaSplitCheck 1 2 4] [call NovaParty_Come -1] +45 @four [call NovaSplitCheck 1 2 4 8]
        [call NovaParty_Part 2] +95 @gap [call NovaSplitCheck 1 2 8]'''),
    'split-screen-again': ('split-screen', play(0, 1), '''
        [room 4] [clear] [place 152 184] up +20 2A +50 @kept [call NovaSplitCheck 1 2]
        [as 1 call HealthAdd -16] +95 @fallen [call NovaSplitCheck 3] A +145 @raised [call NovaSplitCheck 1 2]
        [as 1 room 6] +35 @apart [call NovaSplitCheck 1 2] [as 1 room 4] [as 1 place 170 184] +45 @back [call NovaSplitCheck 1 2]
        START +30 =inventory @bag [call NovaSplitCheck 1 2] B +30 =playing
        SELECT +12 down A R up*4 =at_1_split_screen X =asks_row_0 down A =at_0_split_screen @reset B B +50 =playing @together [call NovaSplitCheck 3]'''),
    'stream-reveal': (None, MENU, '''
        down A +36 down*3 A down A +25 =wheel_0_code_0-1-2-3 < 200,179~6@tap 200,179~35@held @released > B B =menu_home'''),
    'stream-settings': ('book', MENU, '''
        up up A down*5 =Game_row_5_at_0 @privacy-off A =Game_row_5_at_1 @privacy
        R R right*7 down right*8 down down =Audio_row_3_at_0 @mute-off A =Audio_row_3_at_1 @mute X down A =Audio_row_3_at_0
        L L =Game_row_5_at_1 X down A =Game_row_5_at_0 B =menu_home'''),
    'stream-privacy': ('book', MENU, '''
        [call NovaPrivacyCheck] =home_row_0_Continue_as_Mira @home down down A =menu_players @players down down X right A =typed_Bo @rename
        L A =typed_BA @typed B B B =menu_home'''),
    'options': ('book', MENU, OPTIONS.format(display=DISPLAY_HD)),
    'options-flat': ('book', MENU, OPTIONS.format(display=DISPLAY_FLAT)),
    # The Android rotation lock and the split screen choice next to it survive a restart and reset together.
    'android-rotation': ('new', play(0, 1), """
        [clear] +10 SELECT +12 down A R up*3 =at_0_split_screen right =at_1_split_screen @split up =at_0_rotation @automatic =seats_0_light_-1
        A =at_1_rotation @locked =seats_0_light_-1 B B +12 =playing =seats_0_light_-1"""),
    'android-rotation-again': ('android-rotation', MENU, """
        up up A R up*4 =at_1_split_screen @split-kept up =at_1_rotation @kept left =at_0_rotation right =at_1_rotation
        X =asks_row_0 down A =at_0_rotation @reset down =at_0_split_screen @split-reset B =menu_home"""),
    # On a device whose driver takes minutes for raised rooms, Display defaults leave them off, also after a player has turned them on.
    'display-defaults': ('book', MENU, '''
        up up A R [set global NovaSlowDriver 1] [set global NovaHDView 0] +10 =options_Display_row_0_at_0 @usual X down A =Display_row_0_at_0 @still-flat
        right =Display_row_0_at_1 @on X down A =Display_row_0_at_0 @flat B =menu_home'''),
    # The camera behind the hero, and the two rows of Options > Controls that are only there with it
    'look': ('book', MENU, '''
        up up A R =options_Display_row_0 down =Display_row_1_at_0 right =Display_row_1_at_1 @camera R R =options_Controls_row_0 up =Controls_row_5_at_0 @invert A =Controls_row_5_at_1 +60 @inverted
        up =Controls_row_4_at_5 @speed left =Controls_row_4_at_4 L L =options_Display_row_1_at_1 left =Display_row_1_at_0 R R =options_Controls_row_0 up =Controls_row_4_at_0 @right-stick A =Controls_row_4_at_1 A =Controls_row_4_at_0 B =menu_home'''),
    # The AppImage on a computer that has a list of apps (docs/PLATFORMS.md, listed() below): Off takes the game out, and "Defaults" puts it back
    'app-list': ('book', MENU, '''
        up up A =options_Game_row_0 down*5 =Game_row_5 @listed A @not-listed A left +20 X down =asks_row_1 A =options_Game_row_5 @defaults B =menu_home'''),
    # The journey that shows how fast the game runs here (NovaBench.gml): all of it and its page, then one that ends in the middle, and an adventure.
    # The statistics are told of the adventure alone (TOLD)
    'benchmark': (None, MENU, '''
        =menu_statistics_row_0 right A up up A R up =options_Display_row_ A +60 @ready +4060 =menu_benchmark_row_0 @result X =row_0_says_Copied @copied right A +800 =benchmark_1_part_3 A =benchmark_1_part_3 @asks
        B +30 =menu_options_Display_row_ @back B =menu_home_row_4 down down A =menu_setup_row_4 [hold told-2] A +400 =playing @adventure'''),
    # The question before the first menu (docs/STATISTICS.md): what is sent, then Yes, and in the options No. Only walks with this name are asked. The list has
    # three pages in English, and may have more in another language
    'statistics': (None, MENU, '''
        =menu_statistics_row_0 @question right =row_1 @yes down =row_2 @list A =statistics_list_0 @sent R =list_1 @sent-too R R R =list_ @not-sent L =list_ A =list_ A =statistics_row_2
        up =row_0 down A B =row_2 up right =row_1
        A =menu_home_row_0 up up A =options_Game_row_0 down*5 =Game_row_5 @on A =options_Game_statistics_row_1 @again left =row_0 A =options_Game_row_5 @off A =statistics_row_0 right B =options_Game_row_5 B =menu_home'''),
    'statistics-back': (None, MENU, '''=menu_statistics_row_0 right =row_1 B =menu_home_row_0 up up A down*5 =options_Game_row_5 @off A =statistics_row_0'''),
    # Anything leads on from the title, and whoever goes on pressing has not read the question yet
    'statistics-title': (None, ('1 state', 100), '''=Room X =menu_statistics_row_0 right&A B =menu_statistics_row_0 +20 right =row_1 left =row_0 A =menu_home_row_0'''),
    'statistics-tapped': (None, MENU, '''=menu_statistics_row_0 200,202 =statistics_list_0 351,28 =list_1 292,28 =list_0 200,100 =list_1 200,100 =list_2 200,100 =statistics_row_2 270,177 =menu_home_row_0
        110,197 =options_Game_row_0 110,130 =options_Game_row_5 110,130 =options_Game_statistics_row_1 200,202 =list_0 365,241 =row_2 120,177 =options_Game_row_5 @off'''),
    # At the very first start the question comes after the adventure, and what there was to tell has waited for it (TOLD). A No deletes that, and whoever ends the
    # program before is asked at the next start, which sends what the first one has left before its own
    'statistics-first': ('new', ('1 state', 100), '''=Room A +2 =menu_first +60 A +60 =playing SELECT +8 up up A down A +80 =Room A =menu_statistics_row_0 +30 right =row_1 A =menu_home_row_0_New
        [hold told-6] B +4 =Room +60 A =menu_home_row_0_New'''),
    'statistics-first-no': ('new', ('1 state', 100), '''=Room A +2 =menu_first +60 A +60 =playing SELECT +8 up up A down A +80 =Room A =menu_statistics_row_0 +30 A =menu_home_row_0_New +100
        A A +300 =playing [floor 1] +260 =playing'''),
    # No statistics, online play allowed. Neither question interrupts the forest or returns on the next visit.
    'statistics-online': ('new', ('1 state', 100), '''=Room A +2 =menu_first +60 A +60 =playing SELECT +8 up up A down A +80 =Room A =menu_statistics_row_0
        +30 A =internet_off_answer_0 +30 down A =menu_home_row_0_New B +4 =Room +60 A =menu_home_row_0_New'''),
    'statistics-ended': ('new', ('1 state', 100), '''=Room A +2 =menu_first +60 A +60 =playing [floor 1] +260 =playing'''),
    'statistics-later': ('statistics-ended', ('1 state', 100), '''=Room A =menu_statistics_row_0 +30 right =row_1 A =menu_home_row_0_Continue_as_Link @home [hold told-6] down A =menu_setup_row_4 +60 [hold told-8]
        B =menu_home up A +320 =playing;_floor_1'''),
    'statistics-quit': ('new', ('1 state', 100), '''=Room A +2 =menu_first +60 A +60 =playing SELECT +8 up =pause_row_5 A down A +60'''),
    'statistics-quit-later': ('statistics-quit', ('1 state', 100), '''=Room A =menu_statistics_row_0 +30 right =row_1 A =menu_home_row_0_New [hold told-5] A =menu_setup_row_4 +60 [hold told-7]'''),
    # Whoever starts over at once is not asked in between. Whoever has answered is not asked again, neither at the next title nor at the next start
    'statistics-over': ('new', ('1 state', 100), '''=Room A +2 =menu_first +60 A +60 =playing [call HealthAdd -30] +150 A +60 =over_row_0 A +400 =playing [call HealthAdd -30] +150 A +60 =over_row_0 down A +120 =Room
        A =menu_statistics_row_0 @asks +30 A =menu_home_row_0_New @home B +4 =Room +60 A =menu_home_row_0_New'''),
    'statistics-over-later': ('statistics-over', ('1 state', 100), '''=Room A =menu_home_row_0_New'''),
    # What the statistics are told of all that (TOLD): an adventure that ends at once, one with a tent, and the way back into it. They only speak while a
    # page is there, and not again within 20 seconds. There the game stands still until all of it has been heard.
    # Wait for the reports on Setup. The title still moves behind Home, so the game keeps its reports until a quiet page.
    'statistics-told': (None, MENU, '''
        =menu_statistics_row_0 right A =menu_home_row_0 A =menu_setup_row_4 [hold told-2] A +399 =playing [floor 1] +260 =playing [room 3] +20 [call HealthAdd -3.75] [spawn oEnemy_Soldier_Simple 0 4] +800 =state_4
        down A +200 =Room A +59 =home_row_0_New A +60 =menu_setup_row_4 [hold told-9] A +300 =playing [save 4] +320 [spawn oSave] +10 =saved_row_0 A +20 =playing [spawn oSave] +10 =saved_row_0 down A +100 =Room A +60 =home_row_0_Continue
        A +300 =playing [floor 5] +300 =playing SELECT +8 =pause_row_0 +40 [hold told-20] up up up A down A +80 =floor_0'''),
    # Keys lead to the menu, and the gamepad begins the adventure
    'statistics-hands': (None, ('1 state', 100), '''=Room ENTER =menu_statistics_row_0 +30 RIGHT ENTER =menu_home_row_0 +30 A =menu_setup_row_4 [hold told-2] A +399 =playing'''),
    # Look at two offers, buy one of them, come back and buy nothing. Leaving for the desktop has no next room.
    'statistics-shop': (None, MENU, TELL_STORE + '''
        [give Rupee 0 347] [place 114 79] [face up] +14 A +60 =dialogue_asks_0 B +20 =playing [place 142 79] [face up] +14 A +60 =dialogue_asks_0 B +20 =rupees_347
        A +60 =dialogue_asks_0 A +200 =playing [room 8] +30 [room 13] +40 [room 8] +30 [room 13] +30 SELECT +12 up A down A +65 END'''),
    # First they share a shop, then one stays behind, then the second hero comes alone. Both rooms have the same path.
    'statistics-shop-together': (None, MENU, TELL_ADVENTURE + '''
        [floor 2] +300 [room 14] [clear] +30 up~6 +30 2START +60 =seats_0_1_light_-1 [as 1 room 0] +8 [room 0] +30
        [as 1 room 14] +10 [as 1 set oShop ItemsSold 1] +12 [as 1 room 0] +20'''),
    # Only the first hero changes the page. A machine and a purchase still belong to the rooms in which they happened.
    'statistics-shop-apart': (None, MENU, TELL_STORE + '''
        up~6 +30 2START +60 =seats_0_1_light_-1 [as 1 room 8] +60 [room 8] +20
        [room 7] +40 [give Rupee 0 90] [beside oArcade_Zerberk 0 6] [face up] +20 A +40 A +60 =state_28 +200 SELECT +40 =state_1 [room 8] +20
        [as 1 room 13] +20 [as 1 give Rupee 0 347] [as 1 place 142 79] [as 1 face up] +14 2A +60 2A +200 [as 1 room 8] +30'''),
    # Say No in the shop, then Yes in another room. Nothing from the shop survives.
    'statistics-shop-privacy': (None, MENU, TELL_STORE + '''
        [set oShop ItemsSold 2] +10 SELECT +12 =pause_row_0 down A =pause_options_Game down*5 A =options_Game_statistics_row_1 left A =options_Game_row_5 B B +20 =playing
        [room 8] +30 SELECT +12 down A down*5 A =options_Game_statistics_row_0 right A =options_Game_row_5 B B +20 =playing [quit] +100 =Room A +60 =menu_home'''),
    # Machines, a shop, and two bosses
    'statistics-rest': (None, MENU, TELL_ADVENTURE + '''
        [floor 6] +300 [room 7] +60 [give Rupee 0 90] +60 [beside oClawMachine 12 18] [face up] [set oClawMachine WinRate 1] +20 A +60 A +60 right~80 +10 A +900 =rupees_80 A +20
        [beside oArcade_Zerberk 0 6] [face up] +20 A +40 A +60 =state_28 +200 SELECT +40 =state_1
        [room 19] +40 [beside oArcade_Poker 0 6] [face up] +20 A +100 =state_28 A +20 X +300 [room 13] +30 [set oShop ItemsSold 2] +20 [room 8] +20
        [floor 3] +300 [room boss] +400 =oBoss [spawn oBossHeartCrystal] +200 [floor 13] +300 [room 1] +300 TALK =playing [set oBoss_Aghanim Energy 0] +700 END +600 A +200 =Room A +60 =menu_home_row_0 A +60 =menu_setup_row_4 [hold told-26]'''
        .replace('TALK', 'B +50 A +50 ' * 5).replace('END', 'B +100 A +100 ' * 8)),
    # Somebody who looks for a new version three times. Versions says what comes. The steps of this walk take as long as those of a player
    'updates': ('book', MENU, '''
        X =menu_updates_checking @checking +240 =updates_current @current A +60 =updates_available @available R @available-2 R @available-3 R @available-4
        A +60 =updates_downloading @downloading B =menu_home X +60 =updates_error @error B =menu_home'''),
    # Go up past Custom files to the daily check on a desktop copy that can replace itself.
    # A second trip to the menu must keep the notice. Reading it uses the same answer.
    'update-notice': (None, MENU, '''
        =menu_home_row_0 @before up*2 A up*2 =Game_row @off A @on B down*2 +90 =notice_99.1.0 @after
        up*2 A B +30 =notice_99.1.0 X +30 =menu_updates_available @notes B +30 =menu_home @read'''),
    'buttons': ('book', MENU, '''
        up up A R R R =options_Controls_row_0 A =buttons_row_1 @gamepad down @gamepad-item A =waits @waiting +30 Y +10 @swapped up*2 =buttons_row_12 @gamepad-reset up*5 =buttons_row_6 @gamepad-map
        down*5 =buttons_row_12 A =asks_row_0 @restore down A @restored
        B =Controls_row_0 down A =buttons_row_1 @keyboard down*6 @keyboard-middle down*7 @keyboard-end A =waits +30 @keyboard-capture SELECT B B =menu_home'''),
    # Somebody puts "Item" on Back, then on Confirm, and then "Previous bag" on Confirm. In every page X still does what the hint says, and L and R turn it
    'third': ('book', MENU, '''
        up up A R R R =options_Controls_row_0 A down A =waits +30 B +10 =says_Item_changed @on-b X =says_Item_restored A =waits +30 B +10 =says_Item_changed
        B =Controls_row_0 X =asks_row_0 B =Controls_row_0 B =menu_home_row_5 @home-b X =menu_updates B =menu_home up*3 A =menu_players @players-b X =menu_player_row_0 B =menu_players B =menu_home_row_2
        up A =menu_setup_row_4 up*2 A =menu_challenges_row_0 @challenges-b X =asks_row_0 B =challenges_row_0 B =menu_setup_row_2 up up @setup-b X =menu_setup_row_0 @random B =menu_home_row_1
        down*4 A =options_Controls_row_0 A down A =waits +30 A +10 =says_Item_changed @on-a B =Controls_row_0 X =asks_row_0 B B =menu_home_row_5 @home-a X =menu_updates B =menu_home
        A =options_Controls_row_0 A =buttons_row_1 down X =says_Item_restored up*4 =buttons_row_10 A =waits +30 A +10 =says_Previous_bag_changed @bag-on-a B =Controls_row_0 L =options_Audio @tabs R =options_Controls
        B =menu_home_row_5 up*3 A =menu_players X =menu_player_row_0 right A =menu_rename =typed_Mira L =typed_Mir @letters A =typed_MirA B B B =menu_home'''),
    # Somebody who uses the pages with a finger or the mouse: rows, tabs, bars, hints, answers. The first tap on a row with a value changes nothing, wherever
    # it comes, and a hero is the one who was touched
    'taps': ('book', MENU, '''
        110,146 =together_couch_off 200,157 =menu_setup_row_4 365,241 =together_couch_off 365,241 =home_row_3
        110,197 =menu_options_Game_row_0 169,13 =options_Audio_row_0_at_0 @audio 166,45 =Audio_row_0_at_5 @music-half 60,45 =Audio_row_0_at_5 166,97 =Audio_row_2_at_5 @still 180,97 =Audio_row_2_at_7
        166,97>166,45~20 =Audio_row_2_at_7 180,97>209,97~30 =Audio_row_2_at_10 @dragged 202,97>137,99~30 =Audio_row_2_at_1 180,45>209,45~30 =Audio_row_0_at_5
        278,13 =options_Accessibility_row_0_at_0_menu_text 216,38 =at_1_menu_text 150,38 =at_0_menu_text 170,53 =row_0_at_0
        60,83 =row_2_at_10 130,83 =row_2_at_0 60,198 =at_0_assist_hearts 210,198 =at_1_assist_hearts @hearts-on 210,215 =at_0_assist_rupees 210,215 =at_1_assist_rupees 210,215 =at_0_assist_rupees
        28,13 =options_Controls 28,13 =options_Audio 372,13 =options_Controls 329,13 =options_About 60,71 =About_row_1 60,71 =menu_credits 229,207 @credits-2 365,241 =menu_options
        222,13 =options_Controls 218,71 =Controls_buttons_row_1 365,241 =Controls_row_1 60,45 =Controls_row_0 60,45 =Controls_buttons_row_1 80,60 =buttons_row_2 80,60 =waits 365,241 =row_2_says_Cancelled 108,162 @further 108,162 108,162 @end 108,13 @up 108,13 108,13 =buttons_row_2 80,120>80,40 +20 =buttons_row_2 @pulled 365,241 =Controls_row_0
        215,241>215,200~20 =Controls_row_0 215,241 =asks_row_0 @asks 40,45 =asks_row_0 200,149>200,190~20 =asks_row_0 200,122>200,149~20 =asks_row_0 200,149 =options_Controls_row_0 365,241 =menu_home_row_5
        110,119 =menu_players_row_0 200,110 =players_row_1 @card 200,110 =menu_home_row_0 110,119 =menu_players_row_1 @edit 190,241 =menu_player_row_0 200,183 =menu_rename_row_0_typed_Wanderer
        76,192 52,68 =typed_WandereA @typed 224,192 =menu_player_row_1 320,183>320,120~20 =menu_player_row_1 320,183 =asks_row_0 200,122 =menu_player_row_2 365,241 =menu_players 200,45 200,45 =menu_home_row_0_Continue
        110,93 =menu_setup_row_4_with_1-0-0000 344,60 =menu_setup_row_0_with_5-0-0000 @hero 89,70 =setup_row_0_with_2-0-0000 200,50 =setup_row_0_with_2-0-0000 89,70>89,150~8 =setup_row_0_with_2-0-0000
        262,109 =menu_setup_row_1_with_2-0-0000 @gear 262,109>262,60~20 =setup_row_1_with_2-0-0000 200,190>200,120~8 =menu_setup_row_1 262,109 =setup_row_1_with_2-1-0000 206,109 =setup_row_1_with_2-2-0000 150,109 =setup_row_1_with_2-1-0000 60,109 =setup_row_1_with_2-1-0000
        262,138 =setup_row_2_with_2-1-0000 @challenges 262,138 =setup_row_2_with_2-1-110100111000 150,138 =setup_row_2_with_2-1-0000 60,138 =menu_challenges_row_0 195,13 @dungeon
        217,70 =challenges_row_1_with_2-1-000000000000 217,70>217,140~20 =challenges_row_1_with_2-1-000000000000 217,70 =challenges_row_1_with_2-1-000000100000 @value 365,241 =menu_setup_row_2
        262,166 =setup_row_3_with_2-1-000000100000 262,166 =setup_row_3_with_2-1-000000100000-r0:111 60,166 =menu_randomizer_row_0 365,241 =menu_setup_row_3 150,166 =setup_row_3_with_2-1-000000100000_as
        200,190 =menu_replace_row_0 @replace 200,158 =menu_setup 365,241 =menu_home'''),
    'taps-display': ('book', MENU, '''
        110,197 =menu_options_Game_row_0 117,13 =options_Display_row_0_at_1 216,59 =Display_row_1_at_0 216,59 =Display_row_1_at_1 @camera 216,59 =Display_row_1_at_0
        216,77 =Display_row_2_at_3 @quality 216,77 =Display_row_2_at_4 184,77 =Display_row_2_at_0 152,77 =Display_row_2_at_4 60,77 =Display_row_2_at_4 @quality-best 210,113 =Display_row_4_at_0 60,149 =Display_row_6 60,149>60,65~20 +40 60,149 =Display_row_13
        60,59 =Display_row_8_at_0 216,59 =Display_row_8_at_1 @timer 216,59 =Display_row_8_at_0
        60,77 =Display_row_9_at_0 216,77 =Display_row_9_at_1 @split 152,77 =Display_row_9_at_0'''),
    # The same over a game
    'taps-game': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 220,38 =cell_1 @second 220,38 =cell_1_action_0 @actions 276,172>276,100~20 =cell_1_action_0 276,172 =cell_1_in_hand_6 220,38 =cell_1_action_0 276,172 =cell_1_in_hand_6 306,127 =page_2_cell_3 306,127 =page_5_cell_0 @bag 47,35 =page_0_cell_0
        365,241 +12 =playing Y +10 =map 200,100 +12 =playing SELECT +8 110,49 =pause_options_Game_row_0 365,241 =pause_row_1 110,191 =asks_row_0 200,122 =pause_row_5 110,32 +12 =playing
        [spawn oSave] +10 =saved_row_0 200,171 +60 =Room'''),
    # On the glass of a long phone (`--touch 3`) rows are as high as a finger and lists are pulled. A complete tour has these on the phone that they are written for
    'taps-phone': ('book', MENU, '''
        +20 @home 80,190>80,60~12 +40 =menu_home_row_0 @scrolled 80,205 =menu_options_Game_row_0 118,13 =options_Display_row_0_at_1 @display 60,167 =Display_row_3_at_5 @marked 60,167>60,89~24 +20 =Display_row_3_at_5 @pulled 60,187 =Display_row_6_at_0 @below
        60,190>60,60~8 +40 =Display_row_6_at_0 @thrown 60,196 =Display_row_13_at_0 @last 218,60>218,205~8 +40 218,60>218,205~8 +40 =Display_row_13_at_0 @first 60,89 =Display_row_1_at_0 60,128 =Display_row_2_at_3 218,128 =Display_row_2_at_4
        218,167>218,120~20 +20 =Display_row_2_at_4 down =Display_row_3_at_5
        169,13 =options_Audio_row_0_at_0 180,48>184,130~20 =Audio_row_0_at_0 137,48>202,52~30 =Audio_row_0_at_10 @dragged 202,48>130,48~30 =Audio_row_0_at_0 180,85>208,85~20 =Audio_row_1_at_0 222,13 =options_Controls_row_0_at_1 @controls
        151,48 =Controls_row_0_at_0 @pad 218,48 =Controls_row_0_at_1 60,89 =Controls_row_1_at_4 @size 148,89>196,89~50@size-dragged=Controls_row_1_at_14_over_the_title =Controls_row_1_at_14 @large 191,89>148,89~50 =Controls_row_1_at_4
        60,128 =Controls_row_2_at_5 161,128>126,128~50@clear-dragged=Controls_row_2_at_0_over_the_title =Controls_row_2_at_0 @clear 131,128>161,128~50 =Controls_row_2_at_5
        60,167 =Controls_row_3 down =Controls_row_4 @last-row A =Controls_buttons_row_1 @buttons 80,88 =buttons_row_2_says 80,180>80,60~24 +20 =buttons_row_2_says @buttons-pulled 80,88 =buttons_row_9_says 80,190>80,60~8 +40 @buttons-end 80,123 =buttons_row_12_says
        365,241 =options_Controls_row_4 365,241 =menu_home_row_5 80,70>80,200~12 +40 =menu_home_row_5 80,136 =menu_players_row_0 @players 200,150>200,60~20 +20 =players_row_0 @players-pulled 200,100 =players_row_3 @card 365,241 =menu_home_row_2
        80,101 =menu_setup_row_4_with_1-0-0000 @setup 155,40 =setup_row_0_with_0-0-0000 @hero 344,50>344,110~8 =setup_row_0_with_0-0-0000 45,100 =setup_row_1_with_0-0-0000 @gear 262,100>262,60~8 =setup_row_1_with_0-0-0000 262,100 =setup_row_1_with_0-1-0000 45,135 =setup_row_2_with_0-1-0000 @quests
        262,135 =setup_row_2_with_0-1-1101 @second-quest 45,135 =menu_challenges_row_0_with_0-1-1101 @challenges 45,85 =challenges_row_1_with_0-1-1101 218,85 =challenges_row_1_with_0-1-1201 @hearts
        365,241 =menu_setup_row_2_with_0-1-1201 300,200 =menu_replace_row_0 @replace 200,159 =menu_setup_row_4_with_0-1-1201'''),
    # The same pages on that phone held upright. A page is as wide as the phone there, so its rows are higher still, and four by three, so it begins at -38
    'taps-phone-upright': ('book', MENU, '''
        +20 @home 80,190>80,60~12 +40 =menu_home_row_0 @scrolled 60,205 =menu_options_Game_row_0 118,-38 =options_Display_row_0_at_1 @display 60,60 =Display_row_1_at_0 60,113 =Display_row_2_at_3 218,113 =Display_row_2_at_4 60,167 =Display_row_3_at_5 @marked
        60,167>60,60~24 +20 =Display_row_3_at_5 @pulled 60,190>60,0~8 +40 =Display_row_3_at_5 @thrown 218,0>218,205~8 +40 218,0>218,205~8 +40 @first
        169,-38 =options_Audio_row_0_at_0 137,4>202,8~30 =Audio_row_0_at_10 @dragged 202,4>130,4~30 =Audio_row_0_at_0 222,-38 =options_Controls_row_0_at_1 @controls 151,6 =Controls_row_0_at_0 @pad 218,6 =Controls_row_0_at_1
        60,60 =Controls_row_1 @size 60,113 =Controls_row_2_at_5 60,220 =Controls_row_4 @controller 60,220 =Controls_buttons_row_1 @buttons 60,55 =buttons_row_2_says 80,180>80,60~24 +20 =buttons_row_2_says @buttons-pulled
        350,241 =options_Controls_row_4 278,-38 =options_Accessibility_row_0_at_0 @accessibility 329,-38 =options_About_row_0 @about 350,241 =menu_home_row_5
        80,70>80,200~12 +40 =menu_home_row_5 60,110 =menu_players_row_0 @players 200,150>200,60~20 +20 =players_row_0 @players-pulled 350,241 =menu_home_row_2 60,157 =together_couch_off @couch 350,241 =menu_home_row_3
        60,205 =together_choose_off @choose 350,241 =menu_home_row_4
        60,62 =menu_setup_row_4_with_1-0-0000 @setup 155,30 =setup_row_0_with_0-0-0000 @hero 45,100 =setup_row_1_with_0-0-0000 @gear 262,100 =setup_row_1_with_0-1-0000 45,135 =setup_row_2_with_0-1-0000 @quests
        262,135 =setup_row_2_with_0-1-1101 45,135 =menu_challenges_row_0_with_0-1-1101 @challenges 45,104 =challenges_row_1_with_0-1-1101 218,104 =challenges_row_1_with_0-1-1201 @hearts
        350,241 =menu_setup_row_2_with_0-1-1201 300,206 =menu_replace_row_0 @replace 200,141 =menu_setup_row_4_with_0-1-1201 350,241 =menu_home'''),
    # Pictures come late, less than two in a second, and each time a finger lies on something meanwhile: a row, a hint, an answer
    'taps-phone-late': ('book', MENU, '''
        +60 80,136~50 +160 =menu_players_row_0 365,241~50 +160 =menu_home_row_2 80,190>80,60~160 +160 =menu_home_row_2 80,205~50 +160 =menu_options_Game_row_0 X +160 =asks_row_0 200,116~50 +160 down +80 =options_Game_row_1 365,241~50 +160 =menu_home_row_5'''),
    'taps-phone-game': (None, play(0, 6), MANY_THINGS + '''
        SELECT +12 @pause 110,182>110,48~16 +35 110,124 =pause_row_3_asks_row_0 @start-over 200,117 =pause_row_3 110,164 =pause_row_4_asks_row_0 @quit 200,120 =pause_row_4 110,46>110,192~16 +35 110,58 =pause_options_Game_row_0 365,241 =pause_row_1 110,22 +12 =playing
        [spawn oSave] +20 =saved_row_0 @saved 300,89 +12 =playing'''),
    # Somebody makes the buttons larger over the game, which is seen meanwhile, takes the D-pad, and has everything as before with Defaults
    'taps-phone-glass': (None, play(0, 6), '''[room 3] [clear] +20 @before SELECT +12 110,58 =pause_options_Game_row_0 222,13 =options_Controls_row_0_at_1 151,48 =Controls_row_0_at_0 @way
        60,89 =Controls_row_1_at_4 148,89>196,89~50@size-dragged =Controls_row_1_at_14 @size 60,128 =Controls_row_2_at_5 161,128>196,128~50@clear-dragged =Controls_row_2_at_10 @clear 365,241 =pause_row_1 110,22 +12 =playing @after
        SELECT +12 110,58 =pause_options_Game_row_0 222,13 =options_Controls_row_0_at_0 X =asks_row_0 @asks down A =options_Controls_row_0_at_1 @defaults B B +12 =playing @again'''),
    # Somebody moves the buttons themselves: the four together, one of them alone, the D-pad, takes that back, has them on the other side, tries that, plays so, and has everything
    # as before with Defaults. For a film: tour.py taps-phone-layout --touch 3 --film. The second one is for a phone that is held upright
    'taps-phone-layout': (None, play(0, 6), '''[room 3] [clear] +20 < SELECT +12 110,58 =pause_options_Game_row_0 222,13 =options_Controls_row_0_at_1 60,167 =Controls_row_3 @row
        A =Controls_layout_picks_none,_is_usual @editor A =layout_picks_A_B_X_Y_at_100,_is_usual @four A>-60,-20~20 =layout_picks_A_B_X_Y_at_100_can_undo,_is_A_right @moved
        80,66 =layout_picks_A_B_X_Y_at_100,_is_usual A =layout_picks_A_at_100,_is_usual A>-20,-70~20 =layout_picks_A_at_100_can_undo,_is_A_right @one 200,150 =layout_picks_none_can_undo
        199,66 =layout_picks_none_can_undo,_is_usual 140,66 =layout_picks_none_can_undo,_is_swapped @swapped PAD>-30,-20~20 =layout_picks_pad_at_100_can_undo,_is_swapped;_Pad_right @pad
        259,66 =layout_tries @tries A&PAD =layout_tries 170,66 =layout_picks_none_can_undo,_is_swapped;_Pad_right 318,66 =options_Controls_row_3 @drawn 365,241 =pause_row_1 110,22 +12 =playing @after right~20 =playing >
        SELECT +12 110,58 =pause_options_Game_row_0 222,13 =options_Controls_row_0_at_1 X =asks_row_0 down A +12 =options_Controls_row_0_at_1 60,167 =Controls_row_3 A =layout_picks_none,_is_usual 318,66 =options_Controls_row_3'''),
    'taps-phone-layout-upright': (None, play(0, 6), '''[room 3] [clear] +20 SELECT +12 down A =pause_options_Game_row_0 R*3 =options_Controls_row_0_at_1 down*3 =Controls_row_3 @row
        A =Controls_layout_picks_none,_is_usual @editor A =layout_picks_A_B_X_Y_at_130,_is_usual A>-20,40~20 =layout_picks_A_B_X_Y_at_130_can_undo,_is_A_right @moved 119,8 =layout_picks_A_B_X_Y_at_130,_is_usual
        199,8 =layout_picks_A_B_X_Y_at_130_can_undo,_is_swapped @swapped 278,8 =layout_picks_A_B_X_Y_at_130_can_undo,_is_usual 119,8 =is_swapped 140,61 =layout_tries @tries 160,66 =layout_picks_none_can_undo,_is_swapped
        258,61 =options_Controls_row_3 @drawn'''),
    # In the flat view the panel lies over the game, and that is wider than high above the buttons of such a phone
    'taps-phone-layout-upright-flat': (None, play(0, 6), '''[room 3] [clear] +20 SELECT +12 down A =pause_options_Game_row_0 R*3 =options_Controls_row_0_at_1 down*3 =Controls_row_3
        A =Controls_layout_picks_none,_is_usual A =layout_picks_A_B_X_Y_at_130,_is_usual A>-35,75~25 =layout_picks_A_B_X_Y_at_130_can_undo,_is_A_right @moved 274,35 =layout_picks_A_B_X_Y_at_130,_is_usual
        351,35 =layout_picks_A_B_X_Y_at_130_can_undo,_is_swapped @swapped 274,90 =layout_picks_A_B_X_Y_at_130_can_undo,_is_usual @defaults 274,35 =is_swapped 351,90 =layout_tries @tries
        150,67 =layout_picks_none_can_undo,_is_swapped @again 312,143 =options_Controls_row_3 @drawn'''),
    # The same page before any adventure, over the title's picture
    'taps-phone-layout-title': ('book', MENU, '''+20 80,190>80,60~12 +40 =menu_home_row_0 80,205 =menu_options_Game_row_0 118,13 =options_Display_row_0_at_1 60,128 =Display_row_2_at_3 218,128 =Display_row_2_at_4 222,13 =options_Controls_row_0_at_1 60,167 =Controls_row_3 A =Controls_layout_picks_none,_is_usual_over_the_title @title-editor
        -83,-15 =layout_picks_SELECT_at_100,_is_usual_over_the_title A>-60,-20~20 =layout_picks_A_B_X_Y_at_100_can_undo,_is_A_right @title-moved 199,66 =layout_picks_A_B_X_Y_at_100_can_undo,_is_usual_over_the_title 318,66 =options_Controls_row_3 @title-row 365,241 =menu_home'''),
    # Whoever closes the window of a computer with a touch screen while they move the buttons can answer with them, and after a No they go on moving them
    'taps-phone-layout-close': (None, play(0, 6), '''[room 3] [clear] +20 SELECT +12 110,58 =pause_options_Game_row_0 222,13 =options_Controls_row_0_at_1 60,167 =Controls_row_3
        A =Controls_layout_picks_none,_is_usual CLOSE +20 @asks B +20 =layout_picks_none,_is_usual A =layout_picks_A_B_X_Y_at_100,_is_usual @goes-on CLOSE +20 down +20 A +20 END'''),
    # Whoever takes the keyboard meanwhile has no buttons on the glass any more. The key that did it closes this page and not the options as well, also while they try it
    'taps-phone-layout-keys': (None, play(0, 6), '''[room 3] [clear] +20 SELECT +12 110,58 =pause_options_Game_row_0 222,13 =options_Controls_row_0_at_1 60,167 =Controls_row_3
        A =Controls_layout_picks_none,_is_usual ESCAPE +20 =options_Controls_row 60,167 +20 up*4 =Controls_row_3 A +20 =Controls_layout_picks_none,_is_usual 259,66 =layout_tries
        ESCAPE +20 =options_Controls_row ESCAPE +20 =pause_row_1 ESCAPE +20 =playing'''),
    # The answers there take a finger as far as their edges, and one that slides away has said nothing
    'taps-phone-answers': (None, play(0, 6), THINGS + '''[room 13] +30 [place 114 79] [face up] +14 A +60 =dialogue_asks_0 @offer 262,215>196,215~20 =dialogue_asks_0 340,233 +20 =playing
        A +60 =dialogue_asks_0 378,258 +20 =playing A +60 =dialogue_asks_0 293,209 +20 =playing A +60 =dialogue_asks_0 232,221 +20 =playing =rupees_347 A +60 =dialogue_asks_0 165,221 +200 =rupees_267
        [room 3] [clear] +20 [place 128 120] [face down] +20 [call HealthAdd -30] +800 =over_row_0 @over 148,151>148,80~20 =over_row_0 248,151 +120 =Room A +20 =menu_home'''),
    'taps-phone-answers-flat': (None, play(0, 6), THINGS + '''[room 13] +30 [place 114 79] [face up] +14 A +60 =dialogue_asks_0 @offer 200,207>139,207~20 =dialogue_asks_0 351,230 +20 =playing
        A +60 =dialogue_asks_0 168,190 +20 =playing A +60 =dialogue_asks_0 222,222 +20 =playing =rupees_347 A +60 =dialogue_asks_0 109,222 +200 =rupees_267
        [room 3] [clear] +20 [place 128 120] [face down] +20 [call HealthAdd -30] +800 =over_row_0 @over 120,195>120,120~20 =over_row_0 270,181 +120 =Room A +20 =menu_home'''),
    # The sign at a thing does what it says, and stays for whoever uses it
    'taps-phone-sign': (None, play(0, 1), '''[room 8] [clear] +20 [beside oPot 0 16] [face up] +14 =hints_lift; @lift 200,60 +40 =hints_throw; @held 200,118 +60 =hints_none; [room 9] [clear] +20 [beside oPot 0 16] [face up]
        +14 =hints_lift; @second 287,60 +40 =hints_throw; 289,118 +60 [room 1] [clear] +20 [beside oPot 0 16] [face up] +14 =hints_lift; @stays 287,60 +40 =hints_throw; A +60 =hints_none;'''),
    'taps-phone-sign-flat': (None, play(0, 1), '''[room 8] [clear] +20 [beside oPot 0 16] [face up] +14 =hints_lift; @lift 356,245 +40 =hints_throw; @held 356,245 +60 =hints_none;'''),
    # What one reads in a shop, at a machine and at the tent, what that asks, chess, and what comes after "Game Over". A finger that slides away from an answer, or
    # comes to it from somewhere else, has said nothing
    'taps-answers': (None, play(0, 6), THINGS + '''[room 13] +30 [place 114 79] [face up] +14 A +60 =dialogue_asks_0 @offer 262,213>196,213~20 =dialogue_asks_0 196,213>196,150~20 =dialogue_asks_0 196,150>262,213~20 =dialogue_asks_0
        365,241>365,200~20 =dialogue_asks_0 262,213 +20 =playing =rupees_347 A +60 =dialogue_asks_0 196,213 +200 =rupees_267 [room 3] [clear] +20 [spawn oChessBoard -64 -60] +20 160,176 =chess_on_e2_holds_e2 @chosen 160,116 =holds_none_moved_e2-e4
        341,213 +60 =dialogue_asks_0 @resign 122,213 +10 =moved_e2-e4 341,213 +60 =dialogue_asks_0 277,213 +10 =moved_none-none 341,213 +60 =dialogue_asks_0 199,213 +20 =playing
        [save 6] +230 =playing down~4 right~80 +20 A +60 =dialogue_asks_0 @tent 233,213 +20 =playing A +60 =dialogue_asks_0 166,213 +90 =saved_row_0 200,147>200,60~20 =saved_row_0 200,147 +40 =playing
        [call HealthAdd -30] +800 =over_row_0 @over 199,145>90,145~20 =over_row_0 199,119 +120 =Room'''),
    # The same in the flat view, with its items and its map
    'taps-answers-flat': (None, play(0, 6), THINGS + '''[room 13] +30 [place 114 79] [face up] +14 A +60 =dialogue_asks_0 @offer 200,207>134,207~20 =dialogue_asks_0 134,207>134,150~20 =dialogue_asks_0 363,243>363,200~20 =dialogue_asks_0 259,207 +60 @info 200,190 +60 =dialogue_asks_2 200,207 +20 =playing =rupees_347
        A +60 =dialogue_asks_0 134,207 +200 =rupees_267 [save 6] +230 =playing down~4 right~80 +20 A +60 =dialogue_asks_0 @tent 224,207 +20 =playing
        [spawn oChessBoard -64 -60] +20 256,107 =chess_on_e2_holds_e2 @chosen 256,64 =holds_none_moved_e2-e4 X +60 =dialogue_asks_0 @resign 188,207 +20 =playing
        A +60 =dialogue_asks_0 178,207 +90 =saved_row_0 200,147 +40 =playing [call HealthAdd -30] +800 =over_row_0 @over 181,187>330,187~20 =over_row_0 181,165 +120 =Room'''),
    'taps-items-flat': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 159,99 =cell_1 159,99 =cell_1_action_0 @actions 254,176 +60 =cell_1_info @info 200,120 +20 =cell_1_in_hand 188,243 =cell_1_in_hand_6 @equipped 249,243 =cell_1_action_0 159,131 =cell_6_in_hand
        249,66 =page_2 252,100 =cell_3 252,100 =page_5_cell_0 @pendants 150,66 =page_4 355,243 +12 =playing Y +20 =map @map 200,100 +20 =playing'''),
    # Same dungeon, with unlimited retries and a second save for putting it down mid-room
    'explorer': (None, play(0, 1), """[room 3] [clear] [set global NovaExplorer 1] +25 SELECT +12 down*4 =pause_row_18 @save A +16 =playing
        SELECT +12 down*5 =pause_row_19 @leave A =asks_row_0 @question B B +18 =playing [call HealthAdd -80] +400 @retry A +85 =playing @again"""),
    # The pause menu over a game
    'pause': (None, play(1, 6), THINGS + '''[give Bow] [set oHUD BossesDefeated 2] [set global Time_PlayingTotalSaved 2520000000] [set global StartingGear 4] [room 3] [clear] +20
        SELECT +8 =pause_row_0 @pause down @options-row down @controls-row down @invite-row down =pause_row_17 @explore-row A =asks_row_0 @switch B down =pause_row_20 @suspend-row down @start-over-row down @title-row down @desktop-row
        up up A =asks_row_0 @start-over A down A @quit-title B down A @quit-desktop B down*2 A =pause_options_Game @options down*4 =Game_row_4_at_1 A =Game_row_4_at_0 @lantern-off A =Game_row_4_at_1
        R @display right @display-flat right @display-hd B =pause_row_1
        down A =options_Controls_buttons @buttons B =pause_row_2 B +10 =playing @playing'''),
    # Whoever closes the window is asked if a part of the adventure would be lost, also over a page or a message, and nothing below hears the answer. No is the first
    # one, and closing it once more is a yes
    'close': (None, play(1, 3), THINGS + '''[room 3] [clear] +20 CLOSE +20 @question B +20 =playing CLOSE +20 A +20 =playing SELECT +8 =pause_row_0 down =row_1 CLOSE +20 @over-pause up up A +20 =pause_row_1 B +20 =playing
        START +8 =inventory_page_1_cell_0 CLOSE +20 @over-bag B +20 =inventory_page_1_cell_0 B +20 =playing [call MsgBox Somebody_has_left_this_here.] +40 =dialogue CLOSE +20 @over-message B +20 =dialogue CLOSE +20 down +20 A +20 END'''),
    # A yes gives up the floor, as the menu does. In the menu nothing is lost, so there it is the end at once
    'close-after': ('close', MENU, '''=menu_home_row_0_New @home CLOSE +20 END'''),
    'close-twice': (None, play(0, 3), '''[room 3] +20 CLOSE +90 CLOSE +20 END'''),
    # The program is over in the middle of a floor and nobody was asked: a battery, a call, a crash. It goes on from the beginning of that floor, with what he had
    # there, and whoever leaves by the menu gives it up
    'cut': (None, play(3, 3), '''[room 3] [clear] +20 [give Rupee 0 90] [call HealthAdd -1] +200 =hearts_3/4_rupees_90 @there'''),
    'cut-after': ('cut', MENU, '''=menu_home_row_0_Continue_as_Link @home down A =menu_setup_row_4 A =menu_replace_row_0 @replace A =menu_setup B =menu_home up A +40 @arrives +260 =playing;_floor_3 =hearts_4/4_rupees_0 @begins
        SELECT +8 up up =pause_row_4 A down @asks A +80 =Room A =menu_home_row_0_New @gone'''),
    # So many hearts that the card of that floor needs more room
    'cut-late': (None, play(1, 8), THINGS + '''[give HeartPiece 0 9] [give Heart 0 7] +20 [floor 9] +200 =playing;_floor_9 =hearts_13/16'''),
    'cut-late-after': ('cut-late', MENU, '''=menu_home_row_0_Continue_as_Link @home down +20 @elsewhere'''),
    # The two ways out of a game that end it
    'leave': (None, play(1, 2), THINGS + '''SELECT +8 =pause_row_0 up*3 A down =asks_row_1 A +200 =playing @again SELECT +8 up up =row_4 A down A +80 =Room @title'''),
    # Where the program does not end itself, nothing offers that (can_quit, system/platform.h)
    'no-quit': (None, play(1, 2), THINGS + '''SELECT +8 =pause_row_0 up =row_4 @pause B +10 =playing [spawn oSave] +10 =saved_row_0 up =row_1 @saved B +20 =playing
        [let oLink UpdateState 4] +600 =over_row_0 up =row_1 @over A +120 =Room A =home_row_0_New_adventure up =home_row_4_Options @home'''),
    # Whoever has seen him fall can press something and is at the three ways. Before that, and in their first third of a second, it does nothing. With a pendant
    # that brings him back it only makes the dark shorter
    'over': (None, play(0, 2), THINGS + '''[set global Time_PlayingTotalSaved 720000000] [room 3] [clear] +20 [place 128 120] [give Pendant 3] [call HealthAdd -30] +150 A +680 =playing =state_1
        [call HealthAdd -30] +100 A +30 =playing A +28 A =over_row_0_told_Castle_Basement,_12_minutes @over down =over_row_1 up A +200 =playing =rupees_0'''),
    # Half a minute in the forest, where nobody has got to a floor, and an adventure of an hour and a minute
    'over-soon': (None, ('2 play 0', 420), '''=playing +1400 [call HealthAdd -30] +150 A +60 =over_row_0_told_The_forest,_1_minute @soon A +400 =playing
        [set global Time_PlayingTotalSaved 3660000000] [call HealthAdd -30] +150 A +60 =over_row_0_told_The_forest,_1_hour_1_minute @hour'''),
    # How fast the game was, for somebody who plays and then goes to the options of the first menu
    'device': (None, play(1, 6), '''[room 3] [clear] +620 SELECT +8 up up =row_4 A down A +80 =Room A =menu_home up up A =options_Game L =options_About_row_0 =60_a_second
        @device X =says_Copied @device-copied B =menu_home'''),
    # A mace can outlive its soldier while friends move between rooms. Draw it, then check contact with the player.
    'loose-mace': (None, play(0, 12), '''[room 0] [clear] +20 [spawn oSoldierWeapon_Mace 24 0] +20 =playing [spawn oSoldierWeapon_Mace 0 0] +30 =playing'''),
    # A file with the players that nobody can read
    'broken': ('damaged', MENU, '''@told A +30 =menu_home @home'''),
    'cursed': (None, play(0, 2), '''[set global Cursed 1] [set global CurseEffectStr Slippery_ice] [set global CurseTaskStr Defeat_enemies] [set global CurseTaskCount 12] SELECT +8 @pause B +10
        START +8 =inventory @items [call MsgBox You_are_now_uncursed!] +30 @message A +20 =inventory B +10 =playing'''),
    # Everything one can carry, on the page of the HD-2D view. The arrows lead from one part of it to the next
    'items': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 @items right =cell_1 @items-second A =action_0 @items-actions right =action_2 @items-drop B X =in_hand_6_offers_drop @items-equipped A =action_0 @items-held right =action_2 B =page_1_cell_1
        right A right =action_1 A +12 @used down =cell_7 @items-empty right right =cell_9 right =cell_9
        down =page_2_cell_3 @bag-pendants left =cell_2 @bag-food left =cell_1 @bag-treasure up =page_3_cell_3 up right A =action_0 @treasure-gem right =action_1 B down down =page_2_cell_2 left left left =page_0_cell_5 @gear-quiver
        up up left =page_0_cell_0 @gear-sword A =page_0_cell_0 down @gear-tunic right right =page_1_cell_5 L =page_0 L =page_5 @pendants A =action_0 @pendant-keep right =action_2 B R =page_0 R =page_1 B +10 =playing'''),
    'items-high': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 @items right*4 =cell_4 down =cell_9 down =page_2_cell_3 @bag-pendants up =page_5_cell_2 down =page_2_cell_3 left*2 =cell_1 up =page_3_cell_3 up =cell_0
        up =page_0_cell_2 @gear-tunic right =cell_3 left*2 =cell_1 down =page_3_cell_0 @treasure B +10 =playing'''),
    # With "Item" on Back, and then with "Inventory" on Confirm
    'items-third': (None, play(0, 6), MANY_THINGS + '''
        SELECT +8 =pause_row_0 down down A =buttons_row_1 down A =waits +30 B +10 =says_Item_changed B =pause_row_2 B +10 =playing
        START +8 =inventory_page_1_cell_0 @items-b right =cell_1_in_hand_0 X =cell_1_in_hand_6 A =action_0 right =action_2 B =cell_1_in_hand_6 B +10 =playing
        SELECT +8 =pause_row_0 down down A =buttons_row_1 up*4 =buttons_row_9 A =waits +30 A +10 =says_Inventory_changed B B +10 =playing
        A +8 =inventory_page_1 A =action_0 @actions B =page_1_cell_0 X =in_hand_5 R =page_2 START =page_2 B +10 =playing'''),
    # The same in the window of the flat view
    'items-flat': (None, play(0, 6), MANY_THINGS + '''
        START +8 =inventory_page_1_cell_0 @items right =cell_1 @items-second A =action_0 @items-actions right =action_2 @items-drop B X =in_hand_6_offers_drop_info @items-equipped A =action_0 @items-held right =action_2 right =action_3 @items-info A @info B +10 =page_1_cell_1
        up =page_1_cell_1 down @items-row right A =action B L =page_0 @gear right right @gear-tunic A @gear-actions B L @pendants L @food L =page_3 @treasure right @treasure-gem L =page_2 @bags right A =page_3 START +10 =playing'''),
    # Somebody who presses several buttons at once, holds them, and doesn't wait for anything
    'hurry': (None, play(0, 6), MANY_THINGS + '''
        START&Y =inventory_page_1_cell_0_in right~40 =cell_1_in down&right =cell_6_in up&right~40 =cell_1_in right =cell_2_in A&right =cell_3_action_0 A&B =cell_3_in L&R =page_1_cell_3_in right~40 =cell_4_in X&A =cell_4_action_0 B&START +1 Y +12 =map B +1 ''' + HURRY),
    'hurry-flat': (None, play(0, 6), MANY_THINGS + '''
        START&Y =inventory_page_1_cell_0_in right~40 =cell_1_in down&right =cell_6_in right =cell_7_in A&right =cell_8_in A&B =playing L&R X&A +60 ''' + HURRY),
    # The wizard has taken everything, the bag too
    'items-taken': (None, play(0, 6), '''[give Bow 1] [give Potion 2] [give GemBag] [room 3] [clear] +20 [call Inventory_ClearAll] +10 START +8 =inventory_page_0_cell_0 @gear right A R =page_2 @bags A
        right right R =page_0 L =page_2 B +10 =playing'''),
    'items-empty': (None, play(3, 1), '''START +8 =inventory_page_1 @items A L @gear L @bags right right A B +10 =playing'''),
    'items-drop': (None, play(0, 6), '''[give Bombs 0 5] [give Potion 1] [give Cape] [room 3] [clear] +20 START +8 A =action_0 right =action_1 right =action_2 A =cell_0 @dropped right A right A +12 @used START +8 B +10 @after'''),
    # Who knows where a thing lies does not wait until the bag is open. In the first row nothing is above
    'items-early': (None, play(0, 6), '''[give Hookshot] [give Bow] [give Bombs 0 5] [give Potion 1] [room 3] [clear] +20 START +-6 right right =page_1_cell_2 up =page_1_cell_2 A =action_0 right right =action_2 A =page_1_cell_2_in_hand
        B +10 =playing START +-6 A =page_1_cell_0_action_0 B B +10 =playing START +-6 B +12 =playing START&right~20 =page_1_cell_0'''),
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
    # The hints go when somebody knows their buttons. They come back while he stands still, and "Status" also when it has something new to show
    'hints': (None, play(0, 1), '''[set global Users.0.Prefs.2 0] [give Boomerang] [equip Boomerang] [room 1] [clear] +40 [place 150 150] =hints_status_item; STATUS +20 STATUS +40 =hints_status_item;
        STATUS +20 STATUS +20 =hints_item; X +70 =hints_item; X +70 X +60 =hints_none; +240 =hints_status_item; @rests down~6 +16 =hints_none; [give Sword 2] +45 =hints_status; @news STATUS +20 STATUS +20 =hints_none;
        [room 8] [clear] +20 [beside oPot 0 16] [face up] +14 =hints_lift; @lift A +40 =hints_throw; A +60
        [room 9] [clear] +20 [beside oPot 0 16] [face up] +14 =hints_lift; A +40 =hints_throw; A +60
        [room 1] [clear] +20 [beside oPot 0 16] [face up] +14 =hints_none; @known +80 =hints_lift; @waits A +30 =hints_none; +80 =hints_throw;'''),
    # A question begins on what Link has come for. Only the strangers who want his hearts or his magic for good get "No" from somebody who just presses A
    'first-answer': (None, play(0, 6), THINGS + '''[give Food 1] [give Mirror] [give Magic 0 60] [room 3] [clear] +20 [place 256 230] [spawn oHungryGuy 0 -10] [face up] +14 A +60 =dialogue_asks_0 @hungry B +60 =dialogue A +30 =playing
        [room 20] +20 [beside oVillager_MirrorLady 0 16] [face up] +14 A +60 =dialogue_asks_0 @trade B +60 A +30 =playing
        [place 136 170] [spawn oHeartGuy 0 -10 Type 1] [face up] +14 A +60 @health A +40 =dialogue_asks_1_below_2 @hearts A +60 =dialogue A +30 =playing =hearts_6/7
        [place 90 190] [spawn oHeartGuy 0 -10 Type 2] [face up] +14 A +60 A +40 =dialogue_asks_1_below_2 @magic A +60 =dialogue A +30 =playing'''),
    # B says no at a machine and at the tent, and A takes the chosen answer, but not from somebody who goes on pressing it, or holds it, while the question comes
    'answers': (None, play(0, 6), THINGS + '''[room 7] +20 [place 88 414] [face up] +14 A*4 =dialogue_asks_0 B +20 =playing =rupees_347 A +12 A~60 =dialogue_asks_0 A +200 @drink A +20 =playing =rupees_332
        [save 6] +230 =playing down~4 right~80 +20 A +40 =dialogue B +20 =playing A +40 =dialogue A +90 =saved_row_0'''),
    'guest-look': (None, play(0, 1), '''[room 0] [clear] up~6 +30 2A~28 =looks_0_-1_picking_-1 R =looks_0_-1_picking_-1
        2R*3 =looks_0_-1_picking_3 @choosing [set global NovaAlwaysSplit 1] +45 =looks_0_-1_picking_3 @split-choice [call NovaSplitCheck 1 2]
        2A +20 =looks_0_3 @split-play [set global NovaAlwaysSplit 0] +50 [call NovaSplitCheck 3] =looks_0_3 @together
        2SELECT +15 =looks_0_3 @pause 2B +20 =looks_0_3
        2Y +25 =looks_0_3 @guest-map 2B +20 =looks_0_3'''),
    # A guest leaves with the map open. With the keyboard player still here the same place must hear the next guest's buttons again.
    'guest-return': (None, play(0, 1), '''[room 0] [clear] [most 4] [fits 4] up~6 +30 2A +40 2A +20 up~6 +25 CTRL +4 up +23 up +10 ENTER +20 =seats_0_1_keys_light_-1
        2Y +25 [call NovaPartyWire_Goes 1] +110 =seats_0_keys_light_-1
        2A +40 =seats_0_1_keys_light_-1 2R =looks_0_-1_picking_1_-1 2A +20 =looks_0_1_-1'''),
    'guest-keys': (None, play(0, 1), '[room 0] [clear] up~6 +25 CTRL +4 up +23 up +10 q =looks_0_-1_picking_8 ENTER +20 =looks_0_8'),
    'guest-keep': (None, play(3, 1), '''[room 0] [clear] up~6 +30 2START +30 2L =looks_3_-1_picking_2
        2SELECT +20 =looks_3_-1_picking_2 2B +25 =looks_3_-1_picking_2 2B +16 2R 2A +20 =looks_3_-1'''),
    # The light for the second controller and the prompt are there together. The space after item needs a further hint: the price in HD-2D, Inspect in the flat view.
    # Start there brings the friend
    'invitation': (None, play(0, 6), THINGS + '''[give Bow] [room 13] +30 [place 114 79] [face up] +14 A +60 =dialogue_asks_0 B +60 =playing =seats_0_light_1 =hints_status_item_ =join_clear @invitation
        [place 216 92] +74 =join_clear @right [place 40 90] +74 =join_clear @left 2START +60 =seats_0_1_light_-1'''),
    # On a keyboard the key that opens a question takes its marked answer, too, as CTRL and ENTER do, and goes on through a text. ESC says no. Beside a controller
    # that has just been used ENTER would be a friend's, so that one lies still first
    'keys': (None, play(0, 6), ON_KEYS.replace('AGAIN', 'right =dialogue_asks_1 right =dialogue_asks_0')),
    # In the flat view an offer has "Info", and the mark stays there
    'keys-flat': (None, play(0, 6), ON_KEYS.replace('AGAIN', 'right right ALT +60 =dialogue; @info ALT +60 =dialogue_asks_2 right =dialogue_asks_0')),
    # At every machine B leaves and costs nothing, and A plays. While the cards of the poker lie open, B does nothing
    'machines': (None, play(0, 6), THINGS + '''[room 19] +60 [beside oArcade_Poker 0 6] [face up] +60 @poker B +60 =state_1 =rupees_347 @left down~14 +10 up~30 +40 X X @bet A +200 @open A right A B +40 =state_28 @held X +300 @drawn
        B +60 =state_1 [beside oArcade_Mothula 0 6] [face up] +60 B +60 =state_1 down~14 +10 up~30 +40 X A +30 @spins +400 B +60 =state_1
        [room 7] +60 [beside oArcade_Pitfall 0 6] [face up] +60 B +60 =state_1 down~14 +10 up~30 +40 A +20 @inserted A +120 =state_28 A +10 @jumps SELECT +60 =state_1
        [beside oArcade_Zerberk 0 6] [face up] +60 B +60 =state_1 down~14 +10 up~30 +40 A +20 A +120 =state_28 @runs SELECT +60 =state_1'''),
    # Open the slot machine twice, lose the last rupee, then walk out of the pub. Only a machine in use needs a screen.
    'tavern': (None, play(0, 6), '''[room 19] +60 [give Rupee 0 1] [call NovaCabinetCheck 0] [beside oArcade_Mothula 0 6] [face up] +60 [call NovaCabinetCheck 1] ESCAPE +30 [call NovaCabinetCheck 0]
        DOWN~14 +10 UP~30 +40 =rupees_1 [call NovaCabinetCheck 1] [dice 1] k +30 =state_28 +400 =state_1 =rupees_0 ESCAPE +30 [call NovaCabinetCheck 0]
        [auto door bottom] +500 =playing;_floor_6_room_1_of =state_1 =rupees_0 RIGHT~10 =facing_right [call NovaCabinetCheck 0]'''),
    # Play again from Game Over without walking away from the cabinet.
    'arcade-replay': (None, play(0, 6), '''[room 7] +60 [beside oArcade_Pitfall 0 6] [face up] +60 [call NovaCabinetCheck 1]
        [set oArcade_Pitfall State 5] +45 A +20 [call NovaCabinetCheck 1] B +60 [call NovaCabinetCheck 0]'''),
    # The controller goes: before anybody has used it, while he stands there, has a pot in his hands or is between two rooms, in the pause menu, and
    # while he is asked something
    'lost': (None, play(0, 1), LOST),
    # "Status" makes way for doors, stairs and holes: to the other side, or it goes. What looks like a wall stays a secret. Where it stands and how large
    # it is beside the picture depends on the window, so it may just miss the doors that are there. These stairs lie right behind its places
    'ways': (None, play(0, 4), f'''[room 5] [clear] +40 =hints_status; [room 7] [clear] {stairs(1, 96)} +40 =hints_status_left; @left
        [room 17] [clear] {stairs(2, 96)} {stairs(3, -104)} +40 =hints_none; @away'''),
    'ways-flat': (None, play(0, 4), '''[room 5] [clear] +40 =hints_status; [room 1] [clear] +40 =hints_status_left; @left'''),
    # A pot in pieces, and then the stairs: the picture of these has nothing of the room before
    'pieces': (None, play(0, 1), '''[room exit] [clear] +20 [spawn oPot 0 -18] [face up] +14 A +40 A +30 @pieces [floor 2] +40 @stairs +200 =playing'''),
    # What he gets lies on X, as long as nothing else does. The last bomb and "Drop" leave it empty again. A coupon does nothing there. Whoever presses A
    # twice on the thing in his hand, or on one that he can only drop, loses nothing
    'hand': (None, play(0, 6), '''[room 3] [clear] +20 [give Sword 1] [give Coupon] START +8 =in_hand_-1 B +10 [give Bombs 0 1] [give Boomerang] +10 X +200 START +8 =in_hand_-1 B +10 [give Hookshot] START +8 =cell_0_in_hand_7_offers_equip_drop
        right right =cell_2_in_hand_7_offers_drop A =cell_2_action_0 @hookshot A =cell_2_in_hand_7_offers_drop A =action_0 B =cell_2_in_hand_7_offers_drop A right =action_2 A +12 =in_hand_-1 B +10
        [give Bombs 0 1] START +8 =in_hand_7 B +10 =playing @one-bomb
        [give Ring 2] START +8 right*3 =cell_3_in_hand_7_offers_equip_drop B +10 [give Magic 0 40] START +8 right*3 =cell_3_in_hand_7_offers_equip_use_drop X =cell_3_in_hand_8_offers_use_drop A =action_0 @ring A B +10 =playing
        [give Compass] START +8 right*4 =cell_4_in_hand_8_offers_drop A =cell_4_action_0 @compass A =cell_4_in_hand_8_offers_drop B +10 =playing'''),
    # Somebody changes from the controller to keys, to a finger, and from the keys to another controller. The first press there does one thing, and an open message shows
    # the new buttons. A further controller beside his own is a friend's, who would come in (engine/docs/PARTY.md), and so are keys while he plays with his own. No page answers
    # them, and his own goes on there. He comes in if that page closes within half a minute, so these stay open longer. Only in the pause page he may take up another one
    'first-press': (None, play(0, 6), FIRST_PRESS.replace('CANCEL', '262,213') + '''
        L +10 [call Item_GetDialogue 44 2] +60 =dialogue_with_picture_1; F1 +10 =dialogue_with_J; 2L +10 =dialogue_with_picture_39; F1 +10 =dialogue_with_J; L +10 =dialogue_with_picture_1; B +20 =playing'''),
    'first-press-flat': (None, play(0, 6), FIRST_PRESS.replace('CANCEL', '200,207')),
    # Glass, that turns into a letter on the parchment of the map, and a notice
    'letter': (None, play(0, 1), '''[room 3] [clear] +40 [call NovaUI_Say letter] +70 @asks A +70 @letter A +100 @goes-on'''),
    'notice': (None, play(0, 6), '''[room 2] [clear] +40 [call NovaUI_Say notice] +50 @notice A +20 =playing'''),
    # He does not stand right before them: the librarian's counter, at its end and at its side, and the hole in the castle's gate
    'counter': (None, play(0, 6), '''[room 15] +30 [place 94 118] [face up] +14 A +60 =dialogue @end B +20 =playing [place 104 80] [face left] +14 A +60 =dialogue @side B +20 =playing'''),
    'gate': (None, ('2 play 0', 260), '''[room 1] +20 [set oBush:x=912 State 5] [set oBush:x=928 State 5] [set oBush:x=944 State 5] +5 [set oBush:x=912 State 5] [set oBush:x=928 State 5] [set oBush:x=944 State 5] +5
        [set oCastleWallDoor Opened 1] +10 [place 172 90] [face up] +10 @hole up~100 +20 =floor_1_room_0'''),
    # Nobody in the game offers this any more
    'chess': (None, play(0, 6), '''[room 3] [clear] +20 [spawn oChessBoard -64 -60] +20 @board A +8 @chosen up up A +8 @moved X +30 @resign'''),
    'saved': (None, ('2 play 2\n16 save 4', 320), THINGS + '''=unsaved @tent [spawn oSave] +10 =saved_row_0 =all_saved @saved down =row_1 @saved-title down =row_2 @saved-desktop up up
        A +20 =playing =unsaved @goes-on [spawn oSave] +10 =saved_row_0 B +20 =playing [spawn oSave] +10 =saved_row_0 down =row_1 A +60 =Room'''),
    # Somebody finds a bag, fills it, eats, looks at the map and stops at the tent. For a film: tour.py evening --film
    'evening': (None, play(0, 5), '''[room 4] [clear] [call AddInventorySlot] [call AddInventorySlot] [call AddInventorySlot] [give Bow 1] [give Hookshot] [give Potion 1] [give Boomerang] [give Food 3] [give Map] [give Compass]
        [give Rupee 0 128] [give HeartPiece 0 2] [give Heart 0 -2] [spawn oItem_FoodBag 0 -40] [spawn oItem_Food 36 -40] +150
        < +30 up~40 +50 @bag A +12 right~36 +50 @food A +24
        START +36 =inventory_page_1_cell_0 right +14 X +30 @hand down +10 down +10 right +34 =page_2_cell_2 @bags A +16 =page_4_cell_0 right +20 @chosen A +12 right +16 @actions A +50 @eaten B +24 =playing
        Y +100 =map @map B +24 =playing [save 6] +230 =playing down~4 right~80 +20 @tent A +40 @question A +90 =saved_row_0 @saved +20 down +20 A +60 =Room +720 >'''),
    # The run that was saved there, with the picture of the tent
    'kept': ('saved', MENU, '''=home_row_0_Continue A +300 =rupees_347 [give Rupee 0 100] +60 =rupees_447 SELECT +8 =pause_row_0 up up =row_4 @title-row A @quit-title down A +80 =Room
        A =home_row_0_Continue A +300 =rupees_347 SELECT +8 up*3 =row_3 A @start-over B B +10 =playing [let oLink UpdateState 4] +600 =over_row_0 =all_saved @over down A +120 =Room A =home_row_0_New_adventure @home'''),
    # Nobody can write the file with the players there, as on a full card. The run goes on, also from the title, until the game is closed
    'unsaved': ('unwritable', ('2 play 2\n16 save 4', 320), THINGS + '''[spawn oSave] +10 =saved_row_0_refused =unsaved @not-saved A +10 =saved_row_0_refused down =row_1 A +20 =playing @goes-on
        SELECT +8 =pause_row_0 up =row_5 A @pause-quit B B +10 =playing [spawn oSave] +10 =saved_row_0_refused up =row_2 @to-title A +80 =Room
        A =home_row_0_Continue up =row_6_Quit_game A +10 =asks_row_0 @title-quit B =home_row_6 A +10 =asks_row_0 A =home_row_6 down =row_0 A +300 =rupees_347 @still-there
        SELECT +8 up up A down A +80 =Room A =home_row_0_Continue up A +10 =asks_row_0 down =asks_row_1 @lost'''),
    # The first room and what comes in it, with the keys for two hands alone, and with those of the original alone. The signs follow the hand that walks
    'two-hands': (None, ('1 state', 100), HANDS.format(**TWO_HANDS)),
    'one-hand': (None, ('1 state', 100), HANDS.format(**ONE_HAND)),
    # Each of the two keys of an action can be changed. One that is in use swaps, or moves over if the other action keeps one. K confirms no more once it turns a leaf
    'keyboard': (None, MENU, '''
        w w k =options_Game_row_0 e e e =options_Controls_row_0 s @keyboard k =buttons_row_1_says @first d =row_1_second a a =row_1_second k =waits @waiting +30 i +10 =says_Up_changed._Inventory_took_its_old_key.
        =keys_up_W_I, =keys_inventory_ENTER_UP, @swapped l =says_Up_restored._Inventory_took_its_old_key. =keys_up_W_UP, =keys_inventory_ENTER_I, k +30 ESCAPE =says_Cancelled s*8 =row_11_second @empty
        k +30 SHIFT +10 =says_SHIFT_is_the_only_key_for_Strafe. =keys_map_M_none, @only k +30 j +10 =says_Map_changed._Sword_keeps_its_other_key. =keys_map_M_J, =keys_sword_none_CTRL, @moved
        s*4 a =row_16_says k +30 k +10 =says_Next_bag_changed._Interact_took_its_old_key. =keys_action_E_ALT, =keys_nova_bag_next_K_PGDN, =keys_nova_confirm_none_CTRL, @confirm
        s =row_17 @menu-keys s s s =row_20 @restore-all ENTER =asks_row_0 DOWN ENTER
        =says_Every_action_uses =keys_action_K_ALT, =keys_sword_J_CTRL, =keys_map_M_none, =keys_nova_confirm_K_CTRL, @table j =Controls_row_1 j =menu_home'''),
    # What becomes of the keys of 3.0.0-beta.2. Whoever has changed none gets the new ones besides them, and whoever has keeps theirs and gets what is free
    'former-keys': ('3.0.0-beta.2/players', MENU, '''
        s =home_row_1 =keys_up_W_UP, =keys_sword_J_CTRL, =keys_item_L_Z, =keys_strafe_SHIFT_none, =keys_inventory_ENTER_I, =keys_hud_TAB_F1, =keys_nova_bag_next_E_PGDN, =keys_nova_confirm_K_CTRL, =keys_nova_back_J_ALT,
        [former up 87 left 65 down 83 right 68] =keys_up_W_none, =keys_right_D_none, =keys_sword_J_CTRL, =keys_action_K_ALT, =keys_nova_confirm_K_CTRL,
        [former up 73 left 74 down 75 right 76] =keys_up_W_I, =keys_left_A_J, =keys_down_S_K, =keys_right_D_L, =keys_sword_none_CTRL, =keys_action_none_ALT, =keys_item_none_Z, =keys_inventory_ENTER_none, =keys_nova_confirm_none_CTRL,
        =keys_nova_back_none_ALT, [former sword 88] =keys_sword_J_X, =keys_action_K_ALT, =signs_X_K_L_TAB,_ENTER_ESC; [former map 87] =keys_up_none_UP, =keys_left_none_LEFT, =keys_map_W_none,'''),
    'continue': ('saved', MENU, '''=menu_home_row_0 @home down down A =menu_players @players X =menu_player @player B B up up A +300 =playing @playing'''),
    # Files that can be read, but hold something else than players
    'strange-run': ('strange/run', MENU, '''=home_row_0_Continue @home A =menu_save-error @told A =menu_home down down A =menu_players @players B =menu_home'''),
    'strange-players': ('strange/players', MENU, '''=home_row_0_Continue A +300 =rupees_612'''),
    'strange-list': ('strange/list', MENU, '''@told A +30 =menu_home @home'''),
    # The program was ended while it saved, so the file still has its other name
    'interrupted': ('interrupted', MENU, '''=home_row_0_Continue A +300 =rupees_87'''),
}
# Runs of every version that is out, from tests/players/VERSION: in the middle of a floor after a tent, with full bags, with a curse, with every challenge, of
# several players. Whoever changes what a run holds sees here whether they still go on
VERSIONS = sorted(folder.name for folder in (ROOT / 'engine/tests/players').iterdir() if folder.name[0].isdigit())
RUNS = {
    'tent': '=home_row_0_Continue A +300 =hearts_6/6_rupees_87 @playing START +8 =inventory_page_1 @items B +10 =playing',
    'bags': '=home_row_0_Continue A +300 =hearts_16/16_rupees_612 START +8 =inventory_page_1 @items L @gear B +10 Y +10 =map B +10 =playing',
    'curse': '=home_row_0_Continue A +300 =rupees_240 SELECT +8 =pause_row_0 @pause B +10 =playing',
    'master-quest': '=home_row_0_Continue A +300 =hearts_2/2_rupees_150 @playing',
    'players': '=home_row_0_Continue @home down down A =menu_players @players down*2 A =home_row_0_Continue A +300 =playing @playing',
}
# Use exactly the same invitations and timings, including the little code on Pause and the one reopened after friends join.
WALKS['stream-invite'] = WALKS['together-host']
WALKS['stream-host'] = WALKS['together-four']
WALKS['stream-guest'] = WALKS['together']

WALKS.update({f'{version.removeprefix("3.0.0-").replace(".", "-")}-{run}': (f'{version}/{run}', MENU, walk) for version in VERSIONS for run, walk in RUNS.items()})
# GitHub's machines forbid every program to tell anything. These walks tell it to a stand-in, or to nobody
HEARD = ['env', '-u', 'DO_NOT_TRACK']

# What a stand-in for Umami has to hear in these walks, see docs/STATISTICS.md. The stage takes the stairs of a tent, so it comes before every floor
BEGINS = '''
        /title
        /title start days=never adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /title adventure hero=link bonus=none challenges=hero level=0 control=PAD
        /floor/00-forest'''
TOLD = {
    'statistics-first': BEGINS + '''
        /floor/00-forest leave to=title minutes=1
        /title''',
    'statistics-first-no': '',
    'statistics-later': BEGINS + '''
        /tent
        /floor/01-castle
        /title
        /title start days=today adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /title continue days=today floor=1 from=stairs
        /floor/01-castle''',
    'statistics-quit-later': BEGINS + '''
        /floor/00-forest leave to=desktop minutes=1
        /title
        /title start days=today adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER''',
    'benchmark': '''
        /title
        /title start days=never adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /title adventure hero=link bonus=none challenges=hero level=0 control=PAD
        /floor/00-forest''',
    'statistics-told': '''
        /title
        /title start days=never adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /title adventure hero=link bonus=none challenges=hero level=0 control=PAD
        /floor/00-forest
        /tent
        /floor/01-castle
        /floor/01-castle death by=soldier-simple minutes=1 hearts=4 bosses=0
        /floor/01-castle pace fps=60 lowest=60 longest=20 minutes=1
        /title
        /title adventure hero=link bonus=none challenges=hero level=0 control=PAD
        /floor/00-forest
        /floor/03-prison
        /tent
        /tent tent to=on
        /tent tent to=title
        /title
        /title continue days=today floor=3 from=tent
        /tent
        /tent pace fps=60 lowest=60 longest=20 minutes=1
        /floor/05-sewers
        /floor/05-sewers leave to=again minutes=1
        /floor/00-forest''',
    'statistics-hands': '''
        /title
        /title start days=never adventures=0 before=unknown control=keys picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /title adventure hero=link bonus=none challenges=hero level=0 control=PAD
        /floor/00-forest''',
    'statistics-shop': BEGINS + '''
        /tent
        /floor/06-village
        /village/store
        /village/store shop bought=1
        /village/store pace fps=60 lowest=60 longest=20 minutes=1
        /village/house
        /village/store
        /village/store shop bought=0
        /village/house
        /village/store
        /village/store leave to=desktop minutes=1
        /village/store shop bought=0''',
    'statistics-shop-together': BEGINS + '''
        /tent
        /floor/02-basement
        /floor/02-basement shop bought=0
        /floor/02-basement shop bought=1
        /floor/02-basement pace fps=60 lowest=60 longest=20 minutes=1''',
    'statistics-shop-apart': BEGINS + '''
        /tent
        /floor/06-village
        /village/store
        /village/store shop bought=0
        /village/house
        /village/arcade
        /village/arcade game game=zerberk result=played
        /village/arcade pace fps=60 lowest=60 longest=20 minutes=1
        /village/house
        /village/store shop bought=1
        /village/house pace fps=60 lowest=60 longest=20 minutes=1''',
    'statistics-shop-privacy': '''
        /title
        /title start days=never adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /village/house
        /village/house leave to=title minutes=1
        /title''',
    'statistics-rest': '''
        /title
        /title start days=never adventures=0 before=unknown control=PAD picture=VIEW blur=5 vibration=5 speaks=OURS instead=OTHER
        /title adventure hero=link bonus=none challenges=hero level=0 control=PAD
        /floor/00-forest
        /tent
        /floor/06-village
        /village/arcade
        /village/arcade game game=claw result=won
        /village/arcade game game=zerberk result=played
        /village/arcade pace fps=60 lowest=60 longest=20 minutes=1
        /village/pub
        /village/pub game game=poker result=LUCK
        /village/pub pace fps=60 lowest=60 longest=20 minutes=1
        /village/store
        /village/store shop bought=2
        /village/house
        /tent
        /floor/03-prison
        /floor/03-prison boss name=armos won=True seconds=10 hearts=4
        /floor/03-prison pace fps=60 lowest=60 longest=20 minutes=1
        /tent
        /floor/13-agahnim
        /floor/13-agahnim boss name=agahnim won=True seconds=20 hearts=4
        /floor/13-agahnim victory hero=link challenges=hero level=0 minutes=2 helped=False
        /floor/13-agahnim pace fps=60 lowest=60 longest=20 minutes=2
        /title'''}
TIMES = {('start', 'seconds'), ('start', 'shaders'), ('start', 'drawn')}  # another one each time
EVENT = {'website', 'hostname', 'url', 'title', 'tag', 'browser', 'os', 'device', 'screen', 'language', 'name', 'data', 'timestamp'}  # all that one may have
DEVICE_SPEAKS = 'fr'
PRESS = 3  # steps that a button is held
PACE = 8   # steps from one press to the next
HINTS = (375, 241)  # where the strip of hints ends on a page, and its middle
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

# What stands on the pages of the made-up language as it is, too: names of players, what this runs on, a hand of the poker machine, and the notes of a version
AS_IT_IS = 'Mira Robin Iris Finn Wanderer Wander Bo Old fox BA dev discord doi pairs ' + NOTES


class Versions(BaseHTTPRequestHandler):
    """In place of GitHub: nothing new, and this only after a while, then new versions whose file comes slowly, then an error. The newest one is a
    beta, which only a program hears of that is one itself (BEYOND_VERSION, engine/docs/PLATFORMS.md)."""

    def log_message(self, *_):
        pass

    def do_GET(self):
        self.server.requests.append(self.path)
        if self.path == '/file':
            self.send_response(200)
            self.send_header('Content-Length', str(len(self.server.package)))
            self.end_headers()
            try:
                for at in range(0, len(self.server.package), 100_000):
                    self.wfile.write(self.server.package[at:at + 100_000])
                    time.sleep(0.05)
            except OSError:  # the player has left the page
                pass
            return
        answer_number = 2 if self.server.notice else self.server.requests.count('/versions')
        file = {'state': 'uploaded', 'size': len(self.server.package), 'digest': 'sha256:' + '0' * 64, 'browser_download_url': f'http://localhost:{self.server.server_port}/file'}
        new = [{'tag_name': tag, 'body': NOTES, 'assets': [file | {'name': f'Dungeons-of-Infinity-and-Beyond-{end}'} for end in ('Linux.AppImage', 'Another.zip')]}
               for tag in ('v99.2.0-beta.10', 'v99.1.0')]
        answer = json.dumps(new if answer_number == 2 else []).encode()
        if answer_number == 1:
            time.sleep(1.5)
        self.send_response(200 if answer_number < 3 else 500)
        self.send_header('Content-Length', str(len(answer)))
        self.end_headers()
        self.wfile.write(answer)


def offer_versions(call, program, folder, notice=False):
    """The call with this server, in real time. On Linux only an AppImage loads new versions, so the program hears that it has come in one."""
    server = ThreadingHTTPServer(('localhost', 0), Versions)
    server.requests, server.notice = [], notice
    server.package = bytes(10_000_000)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    image = (folder / 'Game.AppImage').resolve()
    image.touch()
    return server, ['env', f'APPIMAGE={image}', f'APPDIR={program.resolve().parent}', f'BEYOND_RELEASES=http://localhost:{server.server_port}/versions',
            *[word for word in call if word != '--fast']]


def show_list(call, given, folder):
    """The call as an AppImage that finds a list of apps in this folder. What the program needs of its own lies beside it, as in the folder that the
    runtime of an AppImage shows."""
    image, inside = (folder / 'Game.AppImage').resolve(), folder.resolve() / 'inside'
    inside.mkdir()
    image.touch()
    shutil.copy(given.program, inside)
    (inside / 'io.github.saschb2b.beyond.desktop').write_text('[Desktop Entry]\nType=Application\nName=Dungeons of Infinity and Beyond\nExec=AppRun\n')
    (inside / 'io.github.saschb2b.beyond.png').write_bytes(b'a picture')
    return ['env', f'APPIMAGE={image}', f'APPDIR={inside}', f'BEYOND_APP_LIST={folder.resolve() / "share"}', str(inside / given.program.name), *call[1:]]


def listed(folder, told):
    """What is wrong with the list at the end, and with the way there."""
    entry = folder / 'share/applications/io.github.saschb2b.beyond.desktop'
    (folder / 'inside').joinpath('beyond').unlink(missing_ok=True)
    said = re.findall(r'The game (?:is|cannot be) .*list of apps.*', told)
    way = ['The game is in the list of apps now.', 'The game is no longer in the list of apps.'] * 2 + ['The game is in the list of apps now.']
    starts = f'Exec="{(folder / "Game.AppImage").resolve()}" --appimage-extract-and-run\n'  # nothing is mounted here
    if said != way or not entry.exists() or starts not in entry.read_text():
        return [f'the list of apps: {said}, and at the end it has {entry.read_text() if entry.exists() else "nothing"}']
    return []


def rest_of(more):
    """The steps from one touch of a finger to the next. Where a picture only comes after every N steps (--every), as on a slow device, a page comes later,
    and in its first quarter of a second it hears no finger."""
    return 2 * PACE + 4 * (int(more[more.index('--every') + 1]) - 1 if '--every' in more else 0)


def read(text, at, rest=2 * PACE):
    """The presses, stage commands, pictures and answers of a walk, the first and last step of a film, and how long it is."""
    presses, commands, pictures, answers = [], [], {}, []  # a press of a finger has its place as its name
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
            commands.append(f'{at + 2} {(re.match("=(hints|signs|keys|seats|join|looks)", word) or [0, "state"])[1]}')
            answers.append((at + 2, word[1:].replace('_', ' ').removeprefix('keys')))
            at += 3
        elif word == 'END':
            commands.append(f'{at + 2} state')
            answers.append((at + 2, None))
            at += 3
        elif word == '<':
            first = at
        elif word == '>':
            last = at
        elif ',' in word:
            word, _, asked = word.partition('=')
            word, _, picture = word.partition('@')
            places, _, held = word.partition('~')
            presses.append((at, tuple(place if place.isalpha() else float(place) for place in re.split('[,>]', places)), at + int(held or PRESS)))
            leaves = presses[-1][2]
            if picture:
                pictures[picture] = leaves - 1
            if asked:
                commands.append(f'{leaves - 1} state')
                answers.append((leaves - 1, asked.replace('_', ' ')))
            at += rest + int(held or 0)
        else:
            names, times, held = re.fullmatch(r'([^*~]+)(?:\*(\d+))?(?:~(\d+))?', word).groups()
            for _ in range(int(times or 1)):
                down = int(held or PRESS)
                presses += [(at, name, at + down) for name in names.split('&')]
                at += max(PACE, down + 2)
    return presses, commands, pictures, answers, (first, last or at), at + 10


def start(given, saves, steps, commands, is_new=False):
    """The beginning of the call that plays so many steps with these commands for the stage. On 25 December the game throws more dice for its pots
    and treasures, and everything would lie elsewhere, so it is always a day without a look of its own, or the one that --day names. In a new start, and
    in the next one after it, there are no options but those that the player has chosen, so the stage says how the game is shown."""
    saves.mkdir(parents=True, exist_ok=True)
    chosen = [f'1 set global NovaHDView {int(given.quality > 0)}', f'1 set global NovaHDQuality {given.quality}'] if is_new else []
    (saves / 'nova-stage.txt').write_text('\n'.join([f'1 day {given.day.replace("-", " ")}' if given.day else '1 set global NovaSeasons 0', *chosen, *commands]) + '\n')
    way, size, sides = (given.glass + '::').split(':')[:3]
    buttons = [f'TouchStick="{int(way == "stick")}"'] + ([f'TouchSize="{size}"'] if size else []) + ([f'TouchLayout="{sides}"', f'TouchLayoutUpright="{sides}"'] if sides else [])
    glass = '\r\n'.join(['[Controls]', *buttons, '']) if way else ''
    if not is_new:
        (saves / 'options.ini').write_text(options(given.quality, 5) + glass)
    call = [str(given.program), '--additions', str(given.build / 'stage/beyond.pack'), '--saves', str(saves), '--hidden', '--fast', '--strict',
            '--seed', '6', '--screen', given.size, '--steps', str(steps), *given.more]
    if given.language:
        call += speaks(given.language, saves) + ['--texts'] + ([] if given.pictures else ['--shots-to', str(saves)])
        if given.change:
            call[call.index('--language') + 1] = 'en'
    return call + (['--touch', given.touch] if given.touch else [])


def play_and_listen(call, data, meanwhile=None):
    """The exit code of the program, what it said, and the number of its group of processes. `meanwhile` is called with the program while it runs."""
    with subprocess.Popen([*call, str(data)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', start_new_session=True) as program:
        if meanwhile:
            threading.Thread(target=meanwhile, args=(program,)).start()
        told, _ = program.communicate()
    return program.returncode, told, program.pid


def still_runs(group):
    """Whether anything of this group of processes is still at work."""
    try:
        os.killpg(group, 0)
    except OSError:
        return False
    return True


def told_to(server):
    """All events that this server has heard of"""
    return [one['payload'] for _, _, text in [*server.sent] for one in json.loads(text)]


def say_what_came(server, saves, program):
    """Writes a file told-N when so many events have come and their loader has ended. A walk waits for it with [hold told-N]: in its few steps after a
    report a busy PC might not even have started the loader, and that one ends with the game. A game that stands still doesn't ask for a loader that
    has ended, so the system goes on listing that one, as one that is neither at work nor asleep."""
    known = 0
    while program.poll() is None:
        count = len(told_to(server))
        if count > known and subprocess.run(['pgrep', '-g', str(program.pid), '-r', 'D,R,S', 'curl|wget'], stdout=subprocess.DEVNULL).returncode:
            for number in range(known + 1, count + 1):
                (saves / f'told-{number}').touch()
            known = count
        time.sleep(0.05)


def fingers(given, folder):
    """Where a finger beside all buttons lies on this touch screen, in pixels of the window (`TAP`), and a page, and how large its units are (`page`). The
    game's part of it has 16:9 and lies in its middle. An upright window gives it 4:3, the buttons are below it, and both together lie there, or below a
    notch and the hearts. The program itself finds the buttons."""
    code, told, _ = play_and_listen(start(given, folder / 'saves', 40, ['30 touch']), given.data)
    page = re.search(r'\[stage\] 30 .*page ([-\d.]+) ([-\d.]+) ([-\d.]+)', told)
    if not page:
        sys.exit('\n  '.join([f'the title does not say where its page is, the program ended with {code}', *last_words(told.splitlines(), 12)]))
    x, y, unit = map(float, page.groups())
    width, height = map(int, given.size.split('x'))
    left, top = max(0, (width - height * 16 / 9) / 2), max(0, (height - width * 9 / 16) / 2)
    if height >= width:
        density, _, notch, _, below = [*map(float, given.touch.split(':')), 0, 0, 0, 0][:5]
        buttons = min(height * 0.52, density * 430)
        high = min(width * 3 / 4, height - buttons)
        hearts = notch + 37 * max(min(high / 224, 2), high / 224 * 0.75) + 1  # They have a row above, where the buttons can spare it (system/touch_places.cpp)
        if hearts + high + 0.044 * height + min(365 * density, buttons - 0.05 * height - below) + below > height:
            hearts = 0
        left, top = (width - high * 4 / 3) / 2, max(notch, (height - high - buttons) / 2, hearts)
    return {'page': (left + x, top + y, unit), 'TAP': f'{round(width / 2)}:{round(height / 3)}'}


def on_page(place, unit):
    """This place of a finger for a page whose units have so many pixels. The letters of hints have whole ones (NovaHint_Pixels), so beside the page
    their strip is larger or smaller than at 640x480, where the walks were written."""
    letters = max(1, round(unit * 0.95)) / unit / (2 / 1.6)
    return [HINTS[0] - (HINTS[0] - x) * letters if i == 0 and y == HINTS[1] else z for x, y in zip(place[::2], place[1::2]) for i, z in enumerate((x, y))]


def listen(given, server, wanted, group):
    """What the statistics have sent to this server, compared with what they should. What is said last has a loader of its own, which goes on when the
    game has ended (system/download_program.cpp). Nothing is judged before that has come to its end, too. By itself it gives up within a minute."""
    view = ('flat', 'low', 'medium', 'high', 'best')[given.quality]
    hands = ('touch-pad' if given.glass.startswith('pad') else 'touch-stick') if given.touch else 'nintendo'
    code = Path(given.language).stem if given.language and not given.change else 'en'
    ours = code if code == 'en' or code in {path.stem for path in translations.files() if po.read(path).in_the_game} else 'own'
    names = {'PAD': hands, 'VIEW': view, 'OURS': ours, 'OTHER': 'none' if code.partition('-')[0] == DEVICE_SPEAKS else DEVICE_SPEAKS}
    wanted = [re.sub('|'.join(names), lambda found: names[found[0]], line.strip()) for line in wanted.strip().splitlines()]
    end = time.monotonic() + 60
    while still_runs(group) and time.monotonic() < end:
        time.sleep(0.05)
    events, lines, mistakes = told_to(server), [], []
    for event in events:
        place, _, seen_as = event['url'].partition('?view=')
        said = [f'{name}={value:g}' if type(value) is float else f'{name}={value}' for name, value in event.get('data', {}).items() if (event['name'], name) not in TIMES]
        line = ' '.join([place, *([event['name']] if 'name' in event else []), *said])
        lines.append(re.sub('(?<=game=poker result=)(won|lost|even)$', 'LUCK', line))
        if seen_as != view or event['title'] != f'{event["browser"]}, ROCKNIX' or event['language'] != DEVICE_SPEAKS or set(event) - EVENT:
            mistakes.append(f'an event says too much or something else: {event}')
    # Nothing of this may ever leave the device
    text = ''.join(text for _, _, text in server.sent)
    mistakes += [f'"{word}" was sent' for word in (os.environ['DEVICE_NAME'], os.environ['CFW_VERSION'], str(Path.home()), str(given.data)) if word in text]
    return mistakes + [line for line in difflib.unified_diff(wanted, lines, 'expected', 'sent', lineterm='', n=1)]


def needs_all(given, code):
    """Whether a picture that somebody wanted needed one that was left out"""
    return code == NEEDS_EVERY_PICTURE and '--every-picture' not in given.more


def with_all(given):
    return argparse.Namespace(**vars(given) | {'more': [*given.more, '--every-picture']})


def walk(given, name, folder):
    saves_of, (begin, at), text = WALKS[name]
    presses, commands, pictures, answers, seen, steps = read(ON_GLASS(text) if given.touch and not name.startswith('taps') else text, at, rest_of(given.more))
    if given.change:
        code = Path(given.language).stem
        commands += [f'{step + after} call NovaLanguage_Speak {spoken}' for step in pictures.values() for after, spoken in ((-12, code), (1, 'en'))]
    if given.language:
        commands = sorted([*commands, *(f'{step} state' for step in pictures.values())], key=lambda command: int(command.split()[0]))
    shutil.rmtree(folder, ignore_errors=True)
    saves = folder / 'saves'
    if saves_of and '/' in saves_of:
        saves.mkdir(parents=True)
        shutil.copy(ROOT / 'engine/tests/players' / saves_of, saves / 'Users')
    elif saves_of == 'unwritable':
        (saves / 'Users.new').mkdir(parents=True)  # the name that a new file has until it is complete
    elif saves_of and saves_of not in ('damaged', 'interrupted', 'new'):
        shutil.copytree(folder.parent / saves_of / 'saves', saves)
    call = start(given, saves, steps, [*begin.split('\n'), *commands], 'new' in (saves_of, WALKS.get(saves_of, [0])[0]))
    # Returning players on internet builds already made their device choice before these menu walks.
    if name in ('together-saved', 'taps-phone', 'taps-phone-upright', 'taps-phone-late', 'taps-phone-layout-title'):
        with (saves / 'options.ini').open('a') as settings:
            settings.write('\n[Together]\nInternet="1"\n')
    if name in ('stream-host', 'stream-invite', 'stream-guest', 'stream-reveal'):
        with (saves / 'options.ini').open('a') as settings:
            settings.write('\n[Privacy]\nStreaming="1"\n')
    if saves_of == 'damaged':
        (saves / 'Users').write_bytes(bytes(range(64)))
    if saves_of == 'interrupted':
        shutil.copy(ROOT / 'engine/tests/players/3.0.0-beta.1/tent', saves / 'Users_Temp')
    for option, numbers in (('--second', {f'2{name}': number for name, number in BUTTONS.items()}), ('--keys', KEYS)):
        held = ','.join(f'{down}:{numbers[name]}:{up}' for down, name, up in presses if name in numbers)
        call += [option, held] if held else []
    width, height = map(int, given.size.split('x'))
    scale = min(width / 400, height / 300)
    left, top, scale = given.fingers.get('page', ((width - 400 * scale) / 2, (height - 300 * scale) / 2 + 38 * scale, scale))
    touches = []
    for down, place, up in presses:
        if isinstance(place, tuple) and isinstance(place[0], str):
            touches.append(f'{down}:{place[0]}:{up}:{place[1] * scale:.0f}:{place[2] * scale:.0f}')
        elif isinstance(place, tuple):
            pixels = [f'{(top if i % 2 else left) + number * scale:.0f}' for i, number in enumerate(place if given.touch else on_page(place, scale))]
            touches.append(':'.join([str(down), *pixels[:2], str(up), *pixels[2:]]))
        elif given.touch and place != 'CLOSE' and place not in KEYS:
            touches.append(f'{down}:{given.fingers.get(place, place)}:{up}')
    call += ['--fingers', ','.join(touches)] if touches else []
    closed = [str(down) for down, name, _ in presses if name == 'CLOSE']
    call += ['--close', ','.join(closed)] if closed else []
    if not given.touch:
        pressed = [f'{down}:{BUTTONS[name]}:{up}' for down, name, up in presses if name in BUTTONS]
        if pressed or not any(name in KEYS for _, name, _ in presses):
            call += ['--input', ','.join(pressed or ['0:8:0'])]  # nobody shows buttons to him
    if given.pictures or given.language:
        call += ['--shots', ','.join(map(str, pictures.values()))] + (['--shots-to', str(folder)] if given.pictures else [])
    # Inspect what was drawn. The stage still knows the profiles' real names and the wheels' real positions.
    if name.startswith('stream-') and not given.language:
        call += ['--texts']
        if not given.pictures:
            call += ['--shots', ','.join(map(str, pictures.values())), '--shots-to', str(saves)]
    # Pause has the Invite row on these walks even in builds without internet play.
    if name in ('statistics-online', 'together', 'together-host', 'stream-guest', 'stream-invite', 'stream-reveal', 'together-keys', 'taps-together', 'pause', 'taps-phone-game',
                'taps-phone', 'taps-phone-upright', 'taps-phone-late', 'taps-phone-layout-title'):
        call += ['--together-test']
    if name == 'together-offline':
        call = ['env', 'BEYOND_TEST_HOME=off', *call, '--together-test']
    if name in ('android-rotation', 'android-rotation-again'):
        call = ['env', 'BEYOND_TEST_ANDROID_ROTATION=1', *call]
    if name == 'together-settings':
        call = ['env', 'BEYOND_TEST_HOME=denied', 'BEYOND_TEST_MINIMIZE=180:1', *call, '--together-test']
    if name in ('together-missing', 'together-denied'):
        test = 'denied' if name == 'together-denied' else 'local'
        call = ['env', f'BEYOND_TEST_HOME={test}', *call, '--together-test']
    if name == 'together-retry':
        call = ['env', 'BEYOND_TEST_HOME=retry', *call, '--together-test']
    if name in ('together-home', 'together-damaged'):
        call += ['--through', 'home:43877']
    if name in ('together-title', 'together-saved', 'together-near', 'together-online', 'together-away'):
        call = ['env', 'BEYOND_TEST_HOME=1', *call, '--together-test']
    if name in ('together-four', 'together-four-guest', 'stream-host'):
        call = ['env', 'BEYOND_TEST_FOUR=1', *call, '--together-test']
    if name == 'taps-phone-late':
        call += ['--every', '40']
    if name in ('updates', 'update-notice'):
        server, call = offer_versions(call, given.program, folder, name == 'update-notice')
    if name == 'app-list':
        call = show_list(call, given, folder)
    if name == 'no-quit':
        call = ['env', 'BEYOND_CAN_QUIT=0', *call]
    if name in TOLD:
        (folder / 'umami').mkdir()
        with BadServer(folder / 'umami') as server:
            (folder / 'umami/answer').write_text('{"size":1,"processed":1,"errors":0,"details":[],"cache":"token"}')
            code, told, group = play_and_listen([*HEARD, f'BEYOND_STATISTICS={server.addresses["http"]}/answer', 'timeout', '900', 'nice', *call], given.data,
                                               lambda program: say_what_came(server, saves, program))
            if needs_all(given, code):
                return walk(with_all(given), name, folder)
            mistakes = listen(given, server, TOLD[name], group)
        mistakes += ['something still waits for the server'] if (saves / 'statistics.txt').exists() else []
        return judge(given, folder, code, told, answers, pictures, commands, presses) + mistakes, steps
    if name.startswith('statistics'):
        call = [*HEARD, 'BEYOND_STATISTICS=http://127.0.0.1:9', *call]  # where nobody is
    call = ['timeout', '900', 'nice', *call]
    if given.film:
        code, told = film([*call, '--film', f'{seen[0]}:{seen[1]}', '-', str(given.data)], given.size, 1, folder)
    else:
        code, told, _ = play_and_listen(call, given.data)
    if name in ('updates', 'update-notice'):
        server.shutdown()
        server.server_close()
    if needs_all(given, code):
        return walk(with_all(given), name, folder)
    mistakes = judge(given, folder, code, told, answers, pictures, commands, presses)
    if name in ('stream-host', 'stream-invite') and 'Together: code ' in told:
        mistakes.append('the private invitation was logged')
    if name in ('stream-privacy', 'stream-host', 'stream-invite', 'stream-guest', 'stream-reveal'):
        shown = seen_texts.lines(told)
        for line in shown:
            if re.search(r'\b(Mira|Robin|Iris|Finn)\b', line.text):
                mistakes.append(f'private name on screen: {line.text}')
        if not given.language or given.language == 'en':
            things = {'Sword', 'Shield', 'Bow', 'Bomb', 'Boomerang', 'Hookshot', 'Lamp', 'Gloves', 'Key', 'Heart', 'Rupee', 'Bottle'}
            revealed = {line.step for line in shown if line.text in things}
            if revealed != ({pictures['held']} if name == 'stream-reveal' else set()):
                mistakes.append(f'invitation pictures at the wrong time: {sorted(revealed)}')
    if name == 'app-list':
        mistakes += listed(folder, told)
    if name == 'update-notice':
        if server.requests != ['/versions']:
            mistakes.append(f'expected one check and no downloads, got {server.requests}')
        if ' notice ' in told.rpartition('[state]')[2].partition('\n')[0]:
            mistakes.append('notice still there after reading')
    return mistakes, steps


def can_send():
    """Whether the game asks here if it may send statistics. It does not where it could not send any (can_send in engine/system/download_program.cpp)."""
    places = '/etc/ssl/certs', '/etc/ssl/cert.pem', '/etc/ssl/cacert.pem', '/etc/ssl/ca-bundle.pem', '/etc/pki/tls/certs'
    trusts = sys.platform == 'darwin' or any(name in os.environ for name in ('CURL_CA_BUNDLE', 'SSL_CERT_FILE', 'SSL_CERT_DIR')) or any(os.access(place, os.R_OK) for place in places)
    wget = shutil.which('wget')
    return trusts and bool(shutil.which('curl') or wget and not re.search('busybox|toybox', os.path.realpath(wget)))


def is_asked(name):
    """Whether a walk, or the one that it goes on with, answers the question about the statistics"""
    begins, _, text = WALKS[name]
    return 'menu_statistics' in text or begins in WALKS and begins != name and is_asked(begins)


def fits(text, said):
    """The walks are written for 4:3. In a window where the panels stand beside or below the picture no hint names the button for them, unless somebody has
    closed them."""
    without = re.sub('hints status( left)?', 'hints', text).replace('hints;', 'hints none;')
    return text in said or ('the panels stand there' in said and without in said)


def judge(given, folder, code, told, answers, pictures, commands, presses):
    """The mistakes that the log tells of, and the sheet with the pictures."""
    (folder / 'log.txt').write_text(told)
    mistakes = [line for line in told.splitlines() if re.match(r'\[stage\] \d+ error', line)]
    if code:
        mistakes += [f'the program ended with {code}', *last_words([line for line in told.splitlines() if not line.startswith(('Input:', '[st'))], 12)]
    said = {int(step): line for step, line in re.findall(r'\[(?:state|stage)\] (\d+) (.*)', told)}
    mistakes += [f'step {step}: "{text}" expected, but it is "{said.get(step, "not reached")}"' for step, text in answers if text is not None and not fits(text, said.get(step, ''))]
    mistakes += [f'step {step}: the program is still there, "{said[step]}"' for step, text in answers if text is None and step in said]
    if given.language:
        translators = [language.field(name) for language in map(po.read, translations.files()) for name in ('X-Language-Name', 'X-Translators')]  # in the credits
        # Clear draws a device name in pieces at kerning pairs. Read the joined line, as judge does.
        chip = []
        if given.language == 'xx':
            device = os.environ['DEVICE_NAME'] + ' '
            chip = [line.text.partition(device)[2] for line in seen_texts.lines(told) if device in line.text]
        written = [AS_IT_IS, os.environ['CFW_NAME'], os.environ['DEVICE_NAME'], *chip, *translators, *(word for command in commands for word in command.split() if '_' in word)]
        known = set(re.split(r'[\W\d_]+', ' '.join(written)))
        mistakes += seen_texts.judge(told, {step: name for name, step in pictures.items()}, tuple(map(int, given.size.split('x'))), given.language == 'xx', known, said, presses)
    if given.pictures:
        made = []
        for picture, step in pictures.items():
            shot = folder / f'shot_{step}.png'
            if shot.exists():
                made.append(shot.rename(folder / f'{picture}.png'))
        if made:
            sheet(made, given.across, given.width, folder / 'sheet.png')
    return mistakes


def on_that_phone(name, given):
    """Whether a walk by finger is written for the phone that this tour plays on. The co-op pages have the same places on them both ways."""
    sizes = {'2400x1080', '1080x2400'} if name == 'taps-together' else {'1080x2400' if name.endswith(('-upright', '-upright-flat')) else '2400x1080'}
    return name.startswith((PHONE, 'taps-together')) and given.touch == '3' and given.size in sizes and not given.glass and not given.language


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('walks', nargs='*', help='all if left out')
    parser.add_argument('--build', default=ROOT / 'build', type=Path)
    parser.add_argument('--out', type=Path, help='BUILD/tour if left out')
    parser.add_argument('--program', type=Path)
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'), help='the folder with the original game')
    parser.add_argument('--size')
    parser.add_argument('--quality', type=int, default=3)
    parser.add_argument('--touch', metavar='PIXELS')
    parser.add_argument('--day', metavar='MONTH-DAY-HOUR-MINUTE', help='such as 12-31-23-59.7. Otherwise one without a look of its own')
    parser.add_argument('--glass', metavar='WAY:PERCENT:SIDES', default='')
    parser.add_argument('--pictures', action='store_true')
    parser.add_argument('--film', action='store_true')
    parser.add_argument('--language', metavar='CODE|FILE')
    parser.add_argument('--change', action='store_true')
    parser.add_argument('--across', type=int, default=3)
    parser.add_argument('--width', type=int, default=640, help='of a picture on the sheet')
    parser.add_argument('--jobs', type=int, default=1, help='walks at once')
    parser.add_argument('--without', default='', metavar='WALK,WALK', help='leaves these out, such as benchmark where the processor draws, for it takes too long there')
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--more', nargs=argparse.REMAINDER, default=[], help='options for the program, at the end')
    given = parser.parse_args()
    if given.list:
        for name, (_, _, text) in WALKS.items():
            print(name + ':', *re.findall(r'@(\S+)', text))
        return 0
    left_out = set(filter(None, given.without.split(',')))
    unknown = [name for name in (*given.walks, *left_out) if name not in WALKS]
    if unknown:
        parser.error(f'there is no walk {", ".join(unknown)}. There are: {", ".join(WALKS)}')
    if not given.data:
        parser.error('--data or BEYOND_ORIGINAL has to name the folder with the original game')
    if given.change and not given.language:
        parser.error('--change needs --language')
    # Options > About says what this runs on. A picture of it is about no computer of ours. The game itself speaks English unless a walk asks for more
    os.environ.pop('BEYOND_STATISTICS', None)
    os.environ.pop('DO_NOT_TRACK', None)  # with it the game never asks, and all walks about the question would fail
    os.environ.update(CFW_NAME='ROCKNIX', CFW_VERSION='20250517', DEVICE_NAME='Retroid Pocket Flip 2', LC_ALL=f'{DEVICE_SPEAKS}_FR.UTF-8', LANGUAGE='')
    given.build = given.build.resolve()
    given.size = given.size or ('2400x1080' if given.touch else '640x480')
    given.program = given.program or given.build / 'beyond'
    # Nobody looks at anything, so this looks for what breaks. Not with --every: with fewer pictures the game throws other dice, and other floors come
    if not given.pictures and not given.film and not given.language and '--one-picture-in' not in given.more:
        given.more = [*every_picture(given.program), *given.more]
    out = given.out or given.build / 'tour'
    width, height = map(int, given.size.split('x'))
    high = 0 if given.touch else height / width
    flat = set(FLAT) if given.quality == 0 else set(FLAT.values())
    others = flat | set(HIGH if high >= 1.1 and given.quality > 0 else HIGH.values())
    # Pages are higher in a window that is higher than 4:3, and what a finger looks for lies elsewhere there
    others |= {name for name in WALKS if name.startswith(('taps', 'first-press', 'statistics-tapped') if high > 0.81 else PHONE)}
    if given.touch:
        others |= NOT_TOUCH | {name for name, (_, _, text) in WALKS.items() if any(press[1] not in BUTTONS or press[1] == 'OFF' for press in read(text, 0)[0])}
    others -= {name for name in WALKS if on_that_phone(name, given) and name not in flat}
    if given.language:
        others |= ONLY_ENGLISH
    wanted = given.walks or [name for name in WALKS if name not in others]
    if not can_send() and any(is_asked(name) for name in wanted):
        print('Without curl or certificates the game asks nobody about the statistics')
        left_out |= {name for name in WALKS if is_asked(name)}
    if left_out & set(wanted):
        print('left out:', *(name for name in wanted if name in left_out))
        wanted = [name for name in wanted if name not in left_out]
    needed = {WALKS[name][0] for name in wanted}
    given.fingers = fingers(given, out / 'touch') if given.touch else {}
    count, steps, began, walked = 0, 0, time.monotonic(), {}

    def go(name):
        begins = WALKS[name][0]
        if begins != name and begins in walked:  # `interrupted` is a walk and a kind of save, and would wait for itself
            walked[begins].result()  # this one begins with what that one has saved
        return walk(given, name, out / name)

    with ThreadPoolExecutor(given.jobs) as pool:
        for name in WALKS:
            if name in wanted or name in needed:
                walked[name] = pool.submit(go, name)
        for name, result in walked.items():
            mistakes, length = result.result()
            count += len(mistakes)
            steps += length
            print(f'{name}: {"good" if not mistakes else ""}', *mistakes, sep='\n  ' if mistakes else '', flush=True)
    print(f'{count} mistakes in {steps} steps, {time.monotonic() - began:.1f} s')
    return 1 if count else 0


if __name__ == '__main__':
    sys.exit(main())
