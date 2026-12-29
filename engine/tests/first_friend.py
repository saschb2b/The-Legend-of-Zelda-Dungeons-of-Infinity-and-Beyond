"""From an empty folder through the title and into the forest. Each row says what each player has in hand."""
from pathlib import Path
import subprocess
import sys
import tempfile

PAD = "--input 40:1:46"
KEYS = "--keys 40:13:46"
CASES = [
    ("two controllers", PAD + " --second 300:0:306", 360, "0 1"),
    ("two places", PAD + " --second 300:0:306 --third 385:1:391", 460, "0 1"),
    ("third", PAD + " --second 300:0:306 --third 385:1:391", 460, "0 1 2"),
    ("fourth", PAD + " --second 300:0:306 --third 385:1:391 --fourth 470:0:476", 545, "0 1 2 3"),
    ("fifth", PAD + " --second 300:0:306 --third 385:1:391 --fourth 470:0:476 --keys 1200:13:1206", 1280, "keys 1 2 3"),
    ("early", PAD + " --second 90:1:96", 360, "0 1"),
    ("together", PAD + ",260:15:266,300:15:312 --second 300:0:306", 360, "0 1"),
    ("mirror", PAD + ",300:15:312 --second 40:1:46,300:15:312", 360, "1"),
    ("later", PAD + ",300:15:312,330:15:342 --second 0:16:260,370:9:378", 420, "0 1"),
    ("message", PAD + ",700:1:706 --second 320:0:326", 800, "0 1"),
    ("walking", KEYS + ",300:87:360 --input 325:0:331", 390, "keys 0"),
    ("idle", KEYS + " --input 700:9:706", 760, "keys 0"),
    ("stick", KEYS + " --sticks 300:0:1:326 --input 400:9:406", 460, "0"),
    ("keys second", PAD + " --keys 700:87:730,810:13:816", 870, "keys"),
    ("touch", "--touch 3 --fingers 40:A:46 --second 300:9:306", 360, "0 1"),
    ("spare", PAD + ",260:15:266 --second 901:9:907", 360, "0 light 1"),
    ("keys alone", KEYS, 360, "keys"),
    ("controller alone", PAD, 360, "0"),
    ("touch switch", "--touch 3 --fingers 40:A:46 --second 700:15:730,810:9:816", 870, "1"),
    ("spare after idle", KEYS + " --input 1300:9:1306", 750, "keys light 0"),
    ("after the light", KEYS + " --sticks 300:0:1:326 --input 850:9:856", 890, "0"),
    ("alone", KEYS + " --sticks 300:0:1:326", 850, "0"),
    ("back and forth", PAD + ",460:9:466,520:9:526 --keys 400:27:406,430:27:436", 560, "0"),
    ("back later", PAD + ",1100:9:1106 --keys 400:27:406,430:27:436", 1140, "0"),
    ("couple walking", KEYS + ",300:87:420 --input 400:0:406", 460, "keys 0"),
    ("couple at rest", KEYS + ",300:87:330,800:87:830 --input 630:0:636", 890, "keys 0"),
    ("Enter, then a controller", KEYS + " --input 300:1:306", 360, "0"),
    ("a key beside a controller", PAD + ",500:1:506 --keys 740:77:746", 800, "keys"),
    ("a finger, then a controller", "--touch 3 --fingers 40:A:46 --second 300:1:306", 360, "1"),
    ("touch and a light", "--touch 3 --fingers 40:A:46 --second 600:9:606", 660, "0 1"),
    ("back beside a friend", PAD + ",460:1:466 --second 300:0:306 --keys 400:27:406", 500, "0 1"),
]


def check(program, pack, data, *names):
    failed = 0
    for name, buttons, step, hands in CASES:
        if names and name not in names:
            continue
        with tempfile.TemporaryDirectory() as folder:
            message = "270 call MsgBox Hello\n360 seats\n" if name == "message" else ""
            places = "2 most 2\n" if name == "two places" else ""
            Path(folder, "nova-stage.txt").write_text(f"{places}{message}{step} seats\n")
            run = subprocess.run([program, "--additions", pack, "--saves", folder, "--hidden", "--mute", "--fast", "--strict",
                                  "--seed", "6", "--screen", "640x480", "--steps", str(step + 2), *buttons.split(), data],
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            actual = [line.split("] ", 1)[1] for line in run.stdout.splitlines() if line.startswith("[stage] ") and " seats" in line]
            if " light " not in hands:
                hands += " light -1"
            expected = (["360 seats 0 light -1"] if message else []) + [f"{step} seats {hands}"]
            if run.returncode or actual != expected:
                print(name, "expected", expected, "got", actual or run.stdout[-500:])
                failed += 1
            else:
                print(name, "good")
    return failed


if __name__ == "__main__":
    sys.exit(check(*sys.argv[1:]))
