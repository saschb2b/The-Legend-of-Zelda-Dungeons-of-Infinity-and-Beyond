"""A guest comes from the main menu, crosses a door, goes home, then plays alone."""
from dataclasses import dataclass
import re


@dataclass(frozen=True)
class Screen:
    size: str
    hd: bool
    square: bool

    def name(self):
        return self.size + ('-hd' if self.hd else '-flat') + ('-square' if self.square else '')

    def options(self):
        return f'HD2D="{int(self.hd)}"\nHD2DQuality="1"\nSquarePixels="{int(self.square)}"\n'


SCREENS = [Screen(size, hd, square) for size in ('640x480', '1280x960', '1920x1080') for hd in (False, True) for square in (False, True)]
PAIRS = {screen.name(): (screen, screen) for screen in SCREENS}
PAIRS['flat-hd'] = SCREENS[0], SCREENS[-1]
PAIRS['hd-flat'] = SCREENS[-1], SCREENS[0]


def stage(host, at):
    if host:
        return '''1 day 5 10
2 play 0
205 safe
490 state
491 looks
520 floor 1
750 clear
780 state
780 as 1 state
781 looks
785 get global NovaHDView
786 get global NovaSquarePixels
820 doors 0
840 leave 4 both
875 get oCamera RoomTransition
1010 clear
1060 state
1060 as 1 state
1061 looks
1100 net leave 1
1260 net tell
'''
    return f'1 day 5 10\n2 menu\n{at+150} state\n{at+230} play 0\n{at+510} state\n'


def shots(args, host, at):
    folder = args.pictures / ('host' if host else 'guest')
    folder.mkdir(exist_ok=True, parents=True)
    steps = {'joined': at + 90, 'room': at + 380, 'door': at + 660}
    if not host:
        # The camera can spend another 230 steps flying down from the menu.
        steps.update(home=at + 850, alone=at + 1530)
    # A slow renderer draws every few steps. A packet can end that group early.
    every = 4
    frames = {name: [folder / f'shot_{n}.png' for n in range(step, step + every)] for name, step in steps.items()}
    for paths in frames.values():
        for path in paths:
            path.unlink(missing_ok=True)
    args.frames[host] = frames
    wanted = [str(n) for step in steps.values() for n in range(step, step + every)]
    return ['--every', str(every), '--shots', ','.join(wanted), '--shots-to', folder]


def check(args, host, guest):
    from PIL import Image, ImageChops, ImageFilter, ImageStat

    if ' menu home row ' not in guest.split('Together: back home')[-1] or 'playing; floor 0 ' not in guest.split('Together: back home')[-1]:
        raise RuntimeError('No menu or no new adventure after going home')
    if 'Together: heroes 1,' not in host or 'Together: playing on' not in host:
        raise RuntimeError('The host did not play on alone')
    views = {}
    for here, frames in args.frames.items():
        screen = args.displays[0 if here else 1]
        out = host if here else guest
        for step, setting, enabled in ((785, 'NovaHDView', screen.hd), (786, 'NovaSquarePixels', screen.square)):
            if f'[stage] {step} global {setting} {int(enabled)}' not in out:
                raise RuntimeError(f'{setting} changed in {screen.name()}')
        width, height = map(int, screen.size.split('x'))
        for name, paths in frames.items():
            path = next((p for p in paths if p.exists()), paths[0])
            picture = Image.open(path).convert('RGB')
            path = path.replace(path.with_name(name + '.png'))
            if picture.size != (width, height):
                raise RuntimeError(f'Wrong screen in {path}: {picture.size}')
            # Compare the room itself without the hearts and the two edges beside it.
            half = round(min(width, height * (8 / 7 if screen.square else 4 / 3)) * .45)
            room = picture.crop((width // 2 - half, height // 8, width // 2 + half, height * 7 // 8))
            small = room.resize((128, 96), Image.Resampling.BOX)
            # Lightning in the forest is local. Compare the detail there, not the brightness of a flash.
            if name == 'joined' and screen.hd:
                views[here, name] = ImageChops.subtract(small, small.filter(ImageFilter.GaussianBlur(3)), offset=128)
            else:
                views[here, name] = small
            # A clipped surface repeats its last column and row. Both axes must still have detail in the far corner.
            corner = small.crop((64, 48, 128, 96))
            for x, y in ((1, 0), (0, 1)):
                diff = ImageChops.difference(corner, ImageChops.offset(corner, x, y)).crop((1, 1, 64, 48))
                if max(ImageStat.Stat(diff).mean) < .5:
                    raise RuntimeError(f'Stretched edge or empty picture in {path}')
    if args.displays[0] == args.displays[1]:
        for name in args.frames[True]:
            diff = ImageChops.difference(views[True, name], views[False, name])
            error = max(ImageStat.Stat(diff).mean)
            print(f'{name} mean difference {error:.2f} / 255')
            if error > 12:
                raise RuntimeError(f'The two pictures of {name} differ')
    for out in (host, guest):
        for step in (491, 781, 1061):
            if f'[stage] {step} looks 0 3\n' not in out:
                raise RuntimeError(f'The guest did not keep the chosen look at step {step}')
        rooms = re.findall(r'^\[(?:state|stage)\] (?:780|1060) .*?floor 1 room (\d+) ', out, re.M)
        if len(rooms) != 4 or rooms[:2] != ['0', '0'] or rooms[2] == '0' or rooms[2] != rooms[3]:
            raise RuntimeError(f'The heroes missed the door: {rooms}')
