"""Invite at the end of one particular step. Both copies then run the host's stage."""
from dataclasses import dataclass
import re


@dataclass(frozen=True)
class Moment:
    floor: str
    commands: str
    presses: tuple
    invite: int
    expect: str


TALK = tuple((i, (i // 54) % 2) for i in range(550, 1050, 54))
MOMENTS = {
    'square': Moment('floor 6', '220 room 0', (), 290, 'floor 6 room 0 '),
    'house': Moment('floor 6', '220 room 8;250 get oLink House_Inside', (), 290, 'floor 6 room 8 '),
    'arcade': Moment('floor 6', '220 room 7;225 give Rupee 0 90;240 beside oArcade_Zerberk 0 6;242 face up',
                     ((270, 1), (310, 1)), 420, 'state 28;'),
    'shop': Moment('floor 6', '220 room 13;225 give Rupee 0 347;250 place 114 79;252 face up', ((270, 1),), 335, 'dialogue asks'),
    'tent': Moment('save 4', '200 place 136 60;201 face right;455 state', ((212, 15, 250), (260, 1), (330, 1), (410, 12)), 430, 'saved row 2'),
    'message': Moment('floor 6', '220 room 0;242 beside oNPC 0 16;245 face up', ((270, 1),), 312, 'dialogue'),
    'bag': Moment('floor 1', '221 clear;225 give oItem_Bow 0;345 state', ((275, 9), (330, 14)), 315, 'inventory'),
    'companion': Moment('floor 6', '220 room 0;410 as 1 give BombBag;411 as 1 give Bombs 0 6;412 as 1 give Hookshot;'
                        '530 as 1 hand;615 as 1 hand;700 as 1 hand;790 as 1 state;865 as 1 state', (), 300, 'playing;'),
    'map': Moment('floor 1', '221 clear', ((275, 3),), 315, 'map;'),
    'pause': Moment('floor 1', '221 clear', ((275, 8),), 315, 'pause row 0'),
    'door': Moment('floor 1', '221 clear;245 doors 0;260 leave 10;290 get oCamera RoomTransition', (), 290, 'playing;'),
    'fall': Moment('floor 1', '221 clear;260 let oLink UpdateState 22', (), 268, 'state 22;'),
    'fairy': Moment('floor 1', '218 clear;220 spawn oFairy_Health 0 -12;221 set oFairy_Health DB_Started 1;'
                    '315 get oFairy_Health WaitForSoundEnd;350 get oFairy_Health WaitForSoundEnd', (), 318, 'playing;'),
    'help': Moment('floor 1', '220 clear;410 place 128 140;411 as 1 place 106 140;470 safe 0;480 call HealthAdd -30;510 state;865 state;866 as 1 state',
                   ((214, 12, 220),), 300, 'floor 1 room 0 '),
    'explorer': Moment('floor 1', '17 set global NovaExplorer 1;220 clear;365 safe 0;380 call HealthAdd -30;402 as 1 call HealthAdd -30;'
                       '540 state;700 as 1 state;810 as 1 state;889 state;890 as 1 state', ((214, 12, 220), (460, 1), (805, 1)), 300, 'floor 1 room 0 '),
    'heart': Moment('floor 1', '221 clear;259 safe 0;260 call HealthAdd -30', ((1, 0), (824, 12)), 263, 'hearts 0/'),
    'boss': Moment('floor 13', '262 room 1', TALK, 1050, 'floor 13 room 1 '),
    'victory': Moment('floor 13', '262 room 1;1051 set oBoss_Aghanim Energy 0;2700 get global GameBeaten;2700 get oAghanim_End EndGraphics',
                      TALK + ((1750, 0), (1858, 1)), 2700, 'floor 13 room 1 '),
}


def stage(moment, leave):
    at = moment.invite
    commands = ['1 day 5 10', '2 play 0', '16 ' + moment.floor, '205 safe', *moment.commands.split(';'),
                f'{at} state', f'{at} net invite', f'{at+1} state', f'{at+150} state', f'{at+595} state']
    if leave:
        commands += [f'{at+620} net leave 1', f'{at+1060} net tell', f'{at+1061} state']
    return '\n'.join(sorted(commands, key=lambda command: int(command.split()[0]))) + '\n'


def buttons(moment):
    # Get up from a machine or close a page when control returns to the player.
    at = moment.invite
    close = [(at + 35, 8 if moment == MOMENTS['arcade'] else 0), (at + 72, 0), (at + 109, 0)]
    close += [(at + 665, 0), (at + 695, 0)]
    if moment == MOMENTS['door']:
        close.insert(3, (at + 135, 13, at + 165))  # walk out of the doorway
    if moment in (MOMENTS['bag'], MOMENTS['map'], MOMENTS['pause'], MOMENTS['fall'], MOMENTS['fairy']):
        close.insert(3, (at + 155, 12, at + 185))  # walk away from the stairs
    if moment in (MOMENTS['heart'], MOMENTS['victory'], MOMENTS['help'], MOMENTS['explorer']):
        close = []
    return ','.join(f'{step}:{key}:{end[0] if end else step+3}' for step, key, *end in (*moment.presses, *close))


def verify(moment, out, leave):
    state = re.search(rf'^\[state\] {moment.invite} (.*)$', out, re.M)
    if not state or moment.expect not in state[1] or re.search(r'^\[stage\] \d+ error:', out, re.M):
        raise RuntimeError('Missed the moment: ' + (state[1] if state else 'no state'))
    for name, mark in [('house', 'oLink House_Inside 1'), ('door', 'oCamera RoomTransition 2'), ('fairy', '315 oFairy_Health WaitForSoundEnd 1'),
                       ('boss', 'oBoss_Aghanim@'), ('victory', 'global GameBeaten 1'), ('victory', 'oAghanim_End EndGraphics 1')]:
        if moment == MOMENTS[name] and mark not in out:
            raise RuntimeError('Missing ' + mark)
    if leave and 'Together: heroes 1,' not in out.split('Together: playing on')[-1]:
        raise RuntimeError('The second hero stayed behind')


def check_bag(host, guest, hd):
    # Left from the first item goes to the gear only on the large page. The flat page also offers Info.
    states = [re.search(r'^\[state\] 345 (inventory [^;]+)', text, re.M) for text in (host, guest)]
    held = [state[1] if state else 'no bag' for state in states]
    if held[0] != held[1] or not held[0].startswith('inventory page ' + ('0 ' if hd else '1 cell 0 ')):
        raise RuntimeError(f'The same arrow in the same bag: {held}')
    if not hd and ' info' not in held[0]:
        raise RuntimeError('No Info on the flat page: ' + held[0])
    print('Both see', held[0])


def check_help(out):
    for step, hearts in [(510, 0), (865, 1), (866, 3)]:
        if not re.search(rf'^\[(?:state|stage)\] {step} .*hearts {hearts}/4 ', out, re.M):
            raise RuntimeError(f'One guest press should get the host up: expected {hearts} hearts at step {step}')


def check_companion(out):
    # Only the guest has a lower screen. The host must see the same equipped item, the same count and the same page.
    for marker in ('530 hero 1: on X: oItem_Hookshot', '615 hero 1: on X: oItem_Bombs 0, 5 of them', '700 hero 1: on X: nothing',
                   '790 hero 1: map;', '865 hero 1: playing;'):
        if marker not in out:
            raise RuntimeError('Guest tap missed: ' + marker)
