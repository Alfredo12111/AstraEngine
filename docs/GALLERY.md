# Gallery index

[**Download the optional still gallery**](https://github.com/Alfredo12111/AstraEngine/releases/download/v2.0.0/Astra-2.0.0-Gallery.zip) to read the original glyphs at full size. It contains 42 PNGs, each with a text file and replay data. The seven static wallpapers also have truecolor ANSI files.

Open a PNG at 100% to read the letters. Disable line wrapping for `.txt` files. For exact spacing, foreground colors and font masks, replay the `.grid.json` file with the matching native renderer. For example, with both extracts side by side in PowerShell:

```powershell
$engine = ".\Astra-2.0.0-Windows-x64\Runtime\ascii-render.exe"
$art = ".\Astra-2.0.0-Gallery"
& $engine replay --input "$art\gallery\rt64\07-secondary.grid.json" --output mirror.png
& $engine replay --input "$art\gallery\rt64\01-winter-watch.grid.json" --output winter.ans --color truecolor
```

| Directory | Contents |
| --- | --- |
| `gallery` | Six [Meridian compositions](TOUR.md#meridian--orbital-megastructure) plus Studio, Mirror and Resonance |
| `gallery/rt64` | The 24 prints listed below |
| `wallpaper` | Meridian in 1080p, 1440p and 2160p |
| `wallpaper/rt64` | RT-64 in 1080p, 1440p, 3440 × 1440 and 2160p |
| `benchmarks/rt64/frames` | Two captures from extended live playback |

## Selenite prints

With a 2.1 source build, render these plates using `python tools/art.py --scene crystal-cavern --gallery --stills`. For one plate, try `--gallery --shot 14` in place of `--gallery --stills`. A complete 2.1 gallery with Selenite holds 70 PNGs and 11 ANSI streams. The older 42-image gallery linked above covers Meridian and RT-64.

Use the matching 2.1 renderer for exact replay. Each plate includes the original text, ink colors and character spacing. [Selenite’s camera guide](CAVERN.md) and the [print settings](../tools/cavern_collection.py) give the camera, time and optical budget for each frame.

| Plates | Studies in `gallery/crystal-cavern` |
| --- | --- |
| 01–04 | The open lake, the waterline between the islands and two views of the same spring. Follow the rings back to the individual drops. |
| 05–08 | The luminous gills of a colony on wet rock, a green crown at the shore, the interior of the forest and a close look at a curved fracture fan. |
| 09–12 | A crossing toward the arch and the flooded passage below. Look for moving light on the underside of the rock bridge. |
| 13–16 | The eastern weir, Cathedral Falls, a view from underneath the cataract and a study of the hanging curtains of water. |
| 17–20 | The brink, the rapids beyond the arch, the vault and a beam of light descending through the hanging garden. |
| 21–24 | The chasm, the last descent, an elevated view toward the falls and a monochrome lake print with larger characters. |

The four `wallpaper/crystal-cavern` studies show The Confluence at 1920 × 1080, 2560 × 1440, 3840 × 2160 and 3440 × 1440. Each has a truecolor ANSI stream. On Windows, a replay of the 4K print from the gallery root looks like this.

```powershell
$engine = "..\Astra-2.1.0-Windows-x64\Runtime\ascii-render.exe"
& $engine replay --input .\gallery\crystal-cavern\01-the-confluence.grid.json --output lake.png
```

## Winter watch

[Explore the observatory](RT64.md) or inspect the [print recipes](../tools/rt64_collection.py). The opening image has 327,680 cells. For a close look at the type, start with the contact print.

| Frame | Study | Columns × rows | File stem |
| --- | --- | ---: | --- |
| 01 · Winter watch | Three aircraft enter the opening view. | 1024×320 | `01-winter-watch` |
| 02 · Access road | The tyre ruts carry the eye between the trees. | 640×200 | `02-access-road` |
| 03 · Gatehouse | The raised barrier crosses the service stair. | 640×200 | `03-gatehouse` |
| 04 · Field van | A roof carrier, wipers and the wire grille. | 640×200 | `04-field-van` |
| 05 · Night shift | Lit window bays and heavy canopy. | 640×200 | `05-night-shift` |
| 06 · Reflector | The annular panel seams in the bowl. | 768×240 | `06-reflector` |
| 07 · Secondary mirror | The frame behind the Cassegrain secondary. | 640×200 | `07-secondary` |
| 08 · Elevation drive | The bearing hub and the edge of the elevation sector. | 640×200 | `08-elevation-drive` |
| 09 · The other side | The reverse lattice against the cloud base. | 768×240 | `09-the-other-side` |
| 10 · The call | The full gesture from the hill. | 768×240 | `10-the-call` |
| 11 · Stone and wind | A study of the head, eyelids and lips. | 640×200 | `11-stone-and-wind` |
| 12 · The reserve | Three old caps between the trees. | 640×200 | `12-the-reserve` |
| 13 · Sealed | Flaking concrete and slush in the joints. | 640×200 | `13-sealed` |
| 14 · Curtain | The two spans through clear winter air. | 768×240 | `14-curtain` |
| 15 · Footings | View from the snow line along the bracing. | 640×200 | `15-footings` |
| 16 · Wire baskets | A service walk among suspended cages. | 640×200 | `16-wire-baskets` |
| 17 · High passage | The sky above the antenna and the monument. | 768×240 | `17-high-passage` |
| 18 · Over the clouds | A moving study of the forward airframe. | 640×200 | `18-over-the-clouds` |
| 19 · Last light | Steam, cloud and wires in the snow. | 640×200 | `19-last-light` |
| 20 · Contact print | Larger type makes the characters easy to see. | 320×96 | `20-contact-print` |
| 21 · Contra-rotation | The four pairs of propellers seen from below. | 640×200 | `21-contra-rotation` |
| 22 · The windbreak | Birch and spruce against the western laboratory. | 640×200 | `22-the-windbreak` |
| 23 · The last watch | A broken gate frames the crossing above the hill. | 768×240 | `23-the-last-watch` |
| 24 · Beyond the basin | The far side of the instrument facing an open horizon. | 768×240 | `24-beyond-the-basin` |
