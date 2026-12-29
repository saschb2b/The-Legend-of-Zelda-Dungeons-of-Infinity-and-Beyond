# Editing a room

Rooms, objects and sizes by Justin Bohemier, from version 1.1.6, with his permission.

Start with [a small dungeon room](Main_Upper/0-1x1/022.json) or [a village house](Village/1-House/001.json).
The first folder is the class. The next is the group, often the size in 256-pixel squares.
The file number is the index within that group. All indices start at zero. Keep the numbers
and list order, since the game picks from these lists by number. An object can occur in more
than one section with the same `id`.

A [floor plan](../plans/Castle/000.json) places rooms on a grid. Each square is 256 pixels.
`GridW` and `GridH` default to one. The order of `Rooms` gives the room indices for
`ConnectedRoomIndex`. Its partner is `ConnectedDoorPos` in that room. A plan can leave
the choice of template to the game. [NovaData](../../scripts/NovaData.gml) applies later
corrections after the game reads the files.

## Trying a change

From the repository root with the usual build tools, try the village with

```sh
python3 tools/beyond.py shot village --at 6:2
```

The two numbers select a floor and a room on it. Use a seed and a room where the template
appears. A room number in a playthrough can differ from a template number. The tool builds
a new pack and takes a picture using its own saves.

## Reading an object

- `id` is the Tiled object number. `gid` selects a kind of tile from the table below.
  Rectangles such as enemy areas have no tile. `type` and `name` are normally empty.
- `x` grows to the right, `y` downwards. All distances are pixels. The room's own coordinates
  place it on the author's map. Object coordinates are local to the room. When comparing against
  Tiled, remember that it anchors tile objects at the **bottom left** and ordinary rectangles
  at the top left. The game already has the converted positions. Use the neighbours as a guide.
- A missing list is empty. Objects default to visible with zero rotation. `properties.Room`
  defaults to the room's `id`. Some objects keep a reference to a different source room.
  Quoted properties stay strings, including lists of numbers.
- `Position` counts door slots clockwise like a clock, with 12 at the top and 3 on the right.
  Add 12 for the lower floor. When moving a door, match its position, side and coordinates in
  [Data_InitDoorCoordinates](../../scripts/__Init.gml). The build derives the door and zone
  masks from the doors, the zone rectangles and the allowed transformations.
- `DoorsFrom` and `DoorsTo` give two comma-separated sets of door slots. A straight carpet
  joins them when a door from each set is in use. `SpawnDir` gives the starting direction
  for pots. R, L, U and D mean right, left, up and down. Any chooses along the long axis.
  Full fills the area.
- `Symetry` keeps the author's spelling. The enum gives 0 for none, 1 for symmetric and
  2 for full. `RoomTransformationsAllowed` controls the actual choices. Its eight flags
  stand for unchanged, mirror left to right, mirror top to bottom, both, clockwise,
  counterclockwise, and each turn after a left to right mirror. All default to true.
- `Sections` has 31 possible slots. Only populated ones appear. `Split_MainSectionIDs`
  gives the section numbers used to match a split room. Keep its repeated zeros. The
  property with the same name is a separate string from Tiled.

## Lists

| List | What it places |
| --- | --- |
| Doors, Stairs | Entrances and changes of floor |
| WallsUpper, WallsLower, WallsCommon | Walls on the upper floor, lower floor or both |
| LowerFloor, ExtraCeilings, OutOfBounds | Lower floor areas, added ceiling and excluded areas |
| Water, Holes, Pit | Water, openings and the edges of a pit |
| Carpets, CarpetsFull | Carpet paths and filled carpet areas |
| FloorObjs, Objs | Floor tiles and other objects such as furniture |
| Spikes | Spiked floor areas |
| SplitConnections | Connections across parts of a split room |
| SectionArea, SectionWalls | Bounds and walls of a section |
| Zones | Rectangles used to test which doors belong together |
| Enemies | Areas where the game may put enemies |
| MovingSpikeBlocks, RollingSpikes, GuruBars | Moving blocks, rolling spikes and rotating bars |
| Jails, Altars, Kinstones, Monuments | Places for cells, altars, Kinstones and monuments |
| Torches, Crystals | Lights and crystals |
| Pots, Treasures, PotTreasures | Places for pots, treasure or either |

## Tile numbers

These are the values in use, named from [TemplateObjGID](../../scripts/__RoomTemplates.gml).
A number with the high bit set mirrors the tile horizontally.

| gid | Tile |
| ---: | --- |
| 1 | Door bottom |
| 2 | Door left |
| 3 | Door right |
| 4 | Door top |
| 5 | Stairs bottom |
| 8 | Stairs top |
| 9 | Wall corner bottom left |
| 10 | Wall corner bottom right |
| 11 | Wall corner top left |
| 12 | Wall corner top right |
| 13 | Wall inner bottom left |
| 14 | Wall inner bottom right |
| 15 | Wall inner top left |
| 16 | Wall inner top right |
| 17 | Wall lower corner bottom left |
| 18 | Wall lower corner bottom right |
| 19 | Wall lower corner top left |
| 20 | Wall lower corner top right |
| 21 | Wall lower inner bottom left |
| 22 | Wall lower inner bottom right |
| 23 | Wall lower inner top left |
| 24 | Wall lower inner top right |
| 25 | Wall lower side bottom |
| 26 | Wall lower side left |
| 27 | Wall lower side right |
| 28 | Wall lower side top |
| 29 | Wall side bottom |
| 30 | Wall side left |
| 31 | Wall side right |
| 32 | Wall side top |
| 33 | Rail |
| 34 | Pot |
| 35 | Treasure |
| 36 | Crystal |
| 37 | Pot or treasure |
| 41 | Monument |
| 42 | Altar |
| 43 | Block |
| 44 | Spike block |
| 45 | Spike floor |
| 46 | Hole |
| 48 | Moving floor down |
| 49 | Moving floor left |
| 50 | Moving floor right |
| 51 | Moving floor up |
| 60 | Column |
| 82 | Rail large |
| 83 | Kinstone |
| 84 | Jail |
| 85 | Shop |
| 86 | Rupee 5 |
| 87 | Rupee 10 |
| 88 | Rupee 20 |
| 89 | Treasure large |
| 92 | Fairy |
| 93 | Water |
| 94 | House |
| 96 | Bridge |
| 97 | Waterfall |
| 99 | Path 1 |
| 101 | Path trim |
| 109 | Path 3 |
| 110 | Path 4 |
| 111 | Path 5 |
| 112 | Path 6 |
| 116 | Path 10 |
| 117 | Dirt |
| 118 | Dirt edge 1 |
| 119 | Dirt edge 2 |
| 120 | Dirt edge 3 |
| 135 | Tree 1 |
| 136 | Tree 2 |
| 137 | Tree 3 |
| 138 | Tree 4 |
| 139 | Statue |
| 140 | Pillar |
| 143 | Bird statue |
| 148 | Bench |
| 149 | Water trough 1 |
| 150 | Water trough 2 |
| 151 | Village entrance sign |
| 152 | Village fort wall |
| 153 | Tombstone |
| 154 | Cemetery wall |
| 157 | Medallion platform |
| 158 | Table 1 |
| 159 | Table 2 |
| 160 | Stove 1 |
| 161 | Stove 2 |
| 162 | Bed 1 |
| 163 | Bed 2 |
| 164 | Cabinet 1 |
| 165 | Cabinet 2 |
| 166 | Cabinet 3 |
| 167 | Shelves |
| 168 | Furniture 1 |
| 169 | Furniture 2 |
| 170 | Library shelves |
| 172 | Bar bottom |
| 173 | Bar horizontal |
| 174 | Bar left |
| 175 | Bar right |
| 176 | Bar top |
| 177 | Bar vertical |
| 178 | Bar corner bottom left |
| 179 | Bar corner bottom right |
| 180 | Bar corner top left |
| 181 | Bar corner top right |
| 182 | Arcade |
| 183 | Blacksmith iron |
| 185 | Blacksmith tools |
| 186 | Keg |
| 187 | Seat |
| 188 | Crate |
| 189 | Painting |
| 190 | Rug |
| 191 | Garbage |
| 192 | Cash register |
| 194 | Food |
| 195 | Bottle 1 |
| 196 | Bottle 2 |
| 197 | Hedge bottom left |
| 198 | Hedge bottom right |
| 199 | Hedge end bottom |
| 200 | Hedge end left |
| 201 | Hedge end right |
| 202 | Hedge end top |
| 203 | Hedge horizontal |
| 204 | Hedge top left |
| 205 | Hedge top right |
| 206 | Hedge vertical |
| 208 | Pillar large |
| 209 | Villager |
| 210 | Fence horizontal |
| 211 | Fence vertical |
| 212 | Sand |
| 213 | Animal bones |
| 214 | Temple |
| 215 | Village river drain |
| 216 | Sign |
| 217 | Pool table |
| 218 | Rolling spikes vertical |
| 219 | Rolling spikes horizontal |
| 220 | Guru bar |
| 221 | Chicken |
| 222 | Book |
| 223 | Decor mural bottom |
| 224 | Decor mural left |
| 225 | Decor mural right |
| 226 | Decor mural top |
| 228 | Tree large bottom |
| 229 | Tree large left |
| 230 | Tree large right |
| 231 | Tree large top |
| 232 | Castle wall horizontal |
| 233 | Castle wall vertical |
| 235 | Castle wall floor |
| 236 | Castle wall door |
| 237 | Bush |
| 238 | Carpet horizontal |
| 239 | Carpet vertical |
| 240 | Carpet top left |
| 241 | Carpet top right |
| 242 | Carpet bottom left |
| 243 | Carpet bottom right |
| 244 | Carpet top, left, right |
| 245 | Carpet bottom, left, right |
| 246 | Carpet top, bottom, left |
| 247 | Carpet top, bottom, right |
| 248 | Carpet top, bottom, left, right |
| 249 | Carpet full |
| 250 | Sewer couch 1 |
| 252 | Sewer electrical panel |
| 253 | Sewer foot soldier floor |
| 255 | Sewer mutagen |
| 256 | Sewer |
| 257 | Sewer sword |
| 260 | Sewer pizza |
| 262 | Gem pond |
| 265 | Torch |
| 266 | Gem |
| 269 | Column bottom |
| 270 | Column left |
| 271 | Column right |
| 272 | Column top |
| 273 | Mine coal pit |
| 274 | Mine track horizontal |
| 275 | Mine track vertical |
| 276 | Mine track bottom left |
| 277 | Mine track bottom right |
| 278 | Mine track top left |
| 280 | Mine cart |
| 281 | Mine coal |
| 294 | Mine lava |
| 295 | Mine dwarf worker |
| 296 | Mine gem rock |
| 297 | Mine gem wall |
| 298 | Store sign |
| 299 | Mine mushrooms |
| 300 | Mine drawbridge horizontal |
| 301 | Mine drawbridge vertical |
| 302 | Wall pit side bottom |
| 303 | Wall pit side left |
| 304 | Wall pit side right |
| 305 | Wall pit side top |
| 306 | Wall pit corner bottom left |
| 307 | Wall pit corner bottom right |
| 308 | Wall pit corner top left |
| 309 | Wall pit corner top right |
| 314 | Wish pond |
| 316 | Save tent |
| 2147483690 | Altar, mirrored |
| 2147483731 | Kinstone, mirrored |
