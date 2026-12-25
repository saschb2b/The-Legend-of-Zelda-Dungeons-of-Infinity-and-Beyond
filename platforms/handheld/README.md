## Notes

Thanks to [Justin Bohemier](https://justinbohemier.wixsite.com/portfolio/game-design), who created Dungeons of Infinity and allowed Beyond to use it. Thanks also to t0b10, Shallow, JanTrueno and Jeod for [the port of the original](https://github.com/PortsMaster-MV/PortMaster-MV-New/tree/main/ports/zeldadoi).

The first start gets the original game from there by itself (46 MB). After that the game needs no network. It saves at Save Tents, into `savedata/`. **Updates** in its first menu brings the next version.

If something is wrong, please tell us in an [issue](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues), with `log.txt` and `log-before.txt` from the folder of the game. If it does not start at all, `start.txt` says why.

## Controls

| Button | Action |
|--|--|
| A | Talk, open, lift, confirm |
| B | Sword, back |
| X | Use the equipped item |
| Y | Map |
| L1 / R1 | Change the page of the inventory |
| R2 | Strafe |
| Right stick click | Show or hide the status |
| Start | Inventory |
| Select | Pause |
| Select + Start | Exit |

## Compile

With Docker and Python 3.11 or newer on x86-64 Linux:

```shell
git clone https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond
cd The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond
python3 platforms/build.py handheld --version X.Y.Z
```
