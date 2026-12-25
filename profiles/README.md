# vibeDS game profiles

A profile is one JSON file. Shipped profiles live in `profiles/` next to the program; your own go to `<data folder>/profiles` and win over shipped ones with the same id or an equally good match. `Settings > Profiles > Open folder` opens that folder. Profiles contain rules only. Fonts, textures and models are read from your own cartridge file and cached as a pack in `<data folder>/packs/<code>_<revision>/pack.bin`.

## Top level

| Key | Meaning |
|---|---|
| `format` | always `1` |
| `id`, `name`, `author`, `version`, `summary`, `features`, `notes` | description; `id` uses `a-z 0-9 _ -` |
| `extends` | parent id. Without it the parent is `default`. Objects merge, rule lists are appended after the parent's (later rules win), everything else is replaced |
| `match.codes` | 4-character game codes, `?` is a wildcard. Optional: `revisions` (list), `headerCrc` (CRC-32 of the first 0x200 bytes, hex). The most specific profile is chosen |
| `settings` | values for keys of `src/shared/Settings.h`. Order: per-game override, profile, global, built-in |
| `controls` | `{action, key, pad, label}`; `info: true` only shows the label |
| `touch` | `leftstick_touch`, `touch_center [x,y]`, `touch_radius` |
| `camera` | `zoom`, `perspective`, `yaw`, `pitch`, `zoomRange`, `pitchRange`, `yawRange`, `widescreenMax` |
| `patches` | `{name, enabled, revision, codes:["XXXXXXXX YYYYYYYY"]}` Action Replay codes |

## Rules

`match` takes `hash` (hex, from `texHash`), or `name`, `palette`, `source` (path in the cartridge), or `model`. `*`, `?` and `[abc]` are wildcards, `*` also crosses `/`.

* `textures`: `filter` (`nearest`, `bilinear`, `directional`, `kuwahara`, `fitted`), `scale`, `exclude`, `noShadow`, `noRim`, `noAO`, `tags` (`foliage terrain ui sky character water shadow font icon star building item`)
* `models`: `smoothing` (`none`, `normal`, `strong`), `amount`, `subdiv`
* `billboards`: `mode` (`auto`, `flat`, `solid`, `revolve`, `cross`), `depth`
* `compose`: `{id, source:"other2d", from:[x,y,w,h] in DS pixels, to:[x,y,w,h] 0..1, threshold, gain, nightOnly}` copies small bright details of the other screen into the sky of the main one
* `compose` entry `{id, source:"sky"}`: the upper screen can show the sky right above the 3D scene of the lower one; the app may then draw both as one scene (`disp_join`: 0 off, 1 part of the sky, 2 whole screen). Each frame is checked, anything else on the upper screen brings the normal layout back

## `pack` (what is built from the cartridge)

* `index`: files whose textures and models get names and hashes
* `materialSets`: `{models, textures}` for games that keep geometry and textures in separate files
* `paletteSets`: `{textures, palettes, pairs:[[texture, palette]]}` for palettes swapped at run time
* `trees`: `{style: broadleaf|cedar|palm, models, textureDir, palettes, leaf, trunk, leafPalette, trunkPalette, leafSize, density, layers}`
* `fonts`: `{name, image, attr, head}`, 1 bit per pixel cells with a width table; or `{name, nftr}` with a Nintendo font file (NFTR, 2 bits per pixel, letter and drop shadow), `"a/0/2/3:0"` means file 0 of that NARC archive. Western letters only. A game without fonts in its profile is searched for such files by itself, and other text is found on the screen (`gfx_auto_font`, can be set per profile)
* `icons`: `{images, palette, size, sheetTiles}`, 4 bits per pixel tiles
* `iconModels`: `{icons:[names], models, yaw, pitch}` renders icons from models

Errors are listed with the file name on the Profiles page. A file with errors is ignored.
