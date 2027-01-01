# Data and sources

## The edge of the model

The model is a circle of 2,750 m around the middle of the library, `MODEL_RADIUS` in `src/core.h`: just wide enough to take in
the sanctuary of Alívio, whose furthest corner is 2.6 km away. What touches a circle of 2,850 m is kept whole in `data/`, so that
nothing is cut off at the edge. Beyond it the program shows the lie of the land as far as 36 km, in the colours of what grows
there, with woods as a sea of tree tops, but without houses, streets or single trees. With the `V` key that land turns into plain
relief with a contour line for every 5 metres of height.

The circle can grow to about 2,800 m by changing that one number; the maps of the ground end there. To go further, cut the data
again with a larger `KEEP_RADIUS` in `tools/clip_region.py` and make the wide sheet of the ground larger (`WIDE_CELL` in
`src/terrain.h`).

**The centre** is the "zona central", 56.26 hectares, of the strategic programme for the urban renewal area of Vila Verde (*Programa
estratégico de reabilitação urbana*, GeoAtributo for the town council, November 2022, pages 27 and 28, map drawn at 1:5,000), read
by eye. Versions 2.0.0 to 2.15.0 ended there. Its outline is in [centre.geojson](centre.geojson): `official` as the programme
draws it, and `model`, 57.67 hectares, widened so that the streets along it keep both their sides. In it nearly everything was
looked at one by one. Outside it the houses stand where they really stand, but how they look is estimated; see
[House fronts](#house-fronts).

`data/parishes.geojson` holds the limits of the fifteen parishes that the circle touches, from OpenStreetMap, simplified to 3 m. The
program shows the name of the parish where the street has none.

## Map

`data/vila_verde.osm` holds everything from OpenStreetMap that touches the circle of 2.85 km around the library: 17,111 points, 1,680 lines and outlines
and 2 relations. The latest edit in it is from 13 October 2026. User names and edit history were removed; positions and
tags are unchanged.

### Names of streets and places

The map has no name for about sixty streets within a kilometre of the library, not even for Avenida António Sérgio north of the station or for
Avenida Dr. Bernardo Brito Ferreira, and an old or misspelt one for some others. `data/names.txt` puts that right when the map is read; its
first lines tell how. It also holds other words by which people search for a place, and where one arrives when the search could not know it. The names were
compared one by one with

- the list of streets of the postal service CTT, as republished by [Central de Dados](https://github.com/centraldedados/codigos_postais), and the
  place of each postal code, from the [open list of Rosa Félix](https://github.com/temospena/CP7) of November 2022,
- street pictures of 2024 and 2026: the name plates on walls and posts where one can be read, otherwise the address that is given for the picture.

Shops that the map does not have stand in the same file, by the boards on their fronts, with what they sell. The search and the names in the model
use them; `src/trades.cpp` has the words by which each kind of shop is found.

The new white plates with the two coats of arms and the postal list agree in every case that was looked at, so that form counts: Rua Abreus de
Regalados, Rua Doutor Mota Leite, Rua António Augusto Costa. In the parishes round the town, for which the list has no streets, the names are
those of the map. A street that has no name in any of these sources has none in the model. A shop carries the name of the map, put right where
its board could be read; shops change, and most have not been checked.

It was cut from a regional extract of north-west Portugal kept in the public GitHub repository
`JoaoMachado05/PentaMove`. To refresh it, download Portugal from [Geofabrik](https://download.geofabrik.de/europe/portugal.html)
and cut it again:

```sh
pip install osmium
python3 tools/clip_region.py osm portugal-latest.osm.pbf data/vila_verde.osm
```

The map improves as people add to it. A building drawn in OpenStreetMap takes the place of the machine-traced outline the
next time the data is refreshed.

## Building outlines

OpenStreetMap has only about 250 of the buildings in the circle. `data/buildings.geojson` adds 7,087 outlines from the
building layer of Overture Maps, release 2026-12-16.0. All of them come from Microsoft ML Buildings, which a computer
traced from aerial images. The file has positions only: this source gives no heights, floors or uses for Vila Verde.

The outlines were read from the tiles behind Overture's own map, explore.overturemaps.org, whose points lie on a grid of
about 0.45 m. To replace them with the original download:

```sh
pip install overturemaps
overturemaps download --bbox=-8.4703,41.6236,-8.4018,41.6749 -f geojson --type=building -o data/buildings.geojson
```

This route was tested with a small file written by the same tool, not with the full download.

For version 3.8.3 the outlines were laid on the aerial photo of 2025. As published they sat about three metres south-east of the
streets, and each one a little differently. A program slid every outline over the photo until its edges met the edges of a roof; half of
them moved more than 5.1 m from the published place, one in ten more than 6.8 m. What the photo shows without a house any more was marked
`gone` (85), 439 houses that were missing were added from their roofs and marked `new`, and 6,286 outlines carry the shape and colour of
their roof in `roof`. Twelve outlines that still reached into a street were set on their roofs by hand.

The outlines drawn by hand were compared with the photo as well. On 27 of them the shadow on the north side had been taken for a piece of the
roof, or they stood askew or a little off; their corners lie on the roof now, less the lean of the photo, in which roofs appear about 9 cm further south for
each metre of their height.

The program squares the outlines when it loads them. Walls that are nearly parallel become parallel. No corner moves more than 1.7 m, and
an outline that cannot be squared within that limit stays as it is.

Without the file, the program places estimated houses along the streets instead.

In the centre outlines drawn by hand take their place. `data/traced.geojson` marks the area in which only
traced and OpenStreetMap buildings count. The whole official centre lies in it, so none of these machine-traced outlines is
used there.

## Land use

`data/landuse.geojson` holds 1,117 areas of the Carta de Uso e Ocupação do Solo 2025 (COS2025) of the Direção-Geral do
Território, the Portuguese mapping office, read from its public web service in December 2026 and simplified to about 2 m.
Licence: CC BY 4.0. It says where woods are and of which trees, and where fields, vineyards, orchards, scrub and built-up
land lie. The program divides large areas into single fields; their crops and borders are invented unless they were traced.

What one sees beyond the circle comes from OpenStreetMap: woods, scrub, fields, vineyards, water, towns and bare rock, as two grey
pictures of 1024 by 1024 cells, `data/cover_near.png` 8 km and `data/cover_far.png` 72 km across. `tools/clip_region.py cover` makes
them, and its list `COVER` tells what the numbers mean. Where nobody has mapped anything yet, the land is drawn as a mixture of fields.

## What covers the ground

Until version 3.8.2 the program made up the ground between the streets and the houses from the land-use map: here a lawn, there tufts of
grass, a piece of paving. Now the aerial photo of 2025 decides. A program looked at each square metre of the photo in colour and in
infrared, in which plants shine, and said what lies there: paving in three shades, bare earth, dry grass, lawn, meadow, crops, maize or
wood. It had learned that from the ground drawn by hand in the centre. Tried on blocks of 75 m that it had not seen while learning, it
named the right kind, out of seven, for about three square metres in four. It hardly ever takes paving for plants or plants for paving;
its mistakes are mostly between lawn, crops and wood, and between bare earth and dry grass. Where a crown or a shadow hides the ground,
the nearest ground that can be seen counts.

The result is two grey pictures, `data/ground_near.png` with cells of 1 m for the 2 km round the library and `data/ground_wide.png` with
cells of 2.75 m for the rest. A byte holds the kind (`SeenGround` in `src/world.h`), how lush or how pale it is, and whether a crown
hides it; single trees outside the woods stand where such crowns are. What is drawn by hand always counts more. The photo itself is not
in the repository.

## Traced by eye on the aerial photo of 2025

`data/traced.geojson` has 10,022 points, lines and areas drawn by eye over the orthophoto of 2025 (25 cm per pixel) that the
Direção-Geral do Território publishes under CC BY 4.0: 1,478 building outlines with their roofs, 2,330 single trees, car
parks, lawns, fields, vineyards, pools, solar panels, garden walls, and the beds, walls and paving strips of Praça do
Município. The photo itself was not copied into the repository.

It is plain GeoJSON. [QGIS](https://qgis.org) and [geojson.io](https://geojson.io) open and edit it, and the program uses
the changes at the next start. Useful properties of a building:

| Property | Values |
|---|---|
| `floors`, `floor_height` | Number; metres |
| `roof`, `roof_colour` | `hip`, `gable`, `sheet` (metal gable) or `flat`; a colour such as `#965c50` |
| `shops` | `1` for shops on the ground floor |
| `front`, `ground`, `wall_colour`, `accent`, `ground_colour`, `balcony` | A rough description, for buildings without the notes below |

### Paved up to the walls

Between a street and the wall beside it a strip of ground is left over that nobody drew. `data/gaps.bin` fills it: the program looks for
such strips up to 2.5 m wide in the town and up to 1.2 m elsewhere (`World::leftOver` in `src/roads.cpp`), and `tools/gaps.py` compares
each with the aerial photo of 2025 in true colours and in infrared, in which plants shine. Where something really grows, the strip stays
green; the other 13,700 m² are paved like the street or the pavement beside them. Run the tool again after streets, walls or houses have changed.

### House fronts

1,061 buildings and parts of buildings carry notes, opening by opening. 745 of them come from street pictures; the other 316
stand where no street sees them, are marked `unseen` and have plain walls. The other buildings of the model have no notes: the
program gives them a height, a roof, windows, doors, balconies, colours and materials after what is usual in the region, by
their size and by what the land-use map says about the place. `src/front.h` explains the notation. An example:

```json
{"storeys": "3.9 3.4", "side0": "S2.2.S2.2.S2.2.S2.2|t.(F.F).t", "walls": "plaster #eceae3",
 "stone": "granite .24 quoins course", "frames": "green small", "balconies": "scrolls #1f2224 .6", "wear": ".2"}
```

This is a café: a ground floor of 3.9 m with four shop windows of 2.2 m, and above it a tall window, two balcony doors that
share one long balcony of iron scrolls, and another tall window.

| Property | Values |
|---|---|
| `storeys` | Height of each floor in metres, from the ground up |
| `side0`, `side1` … | Pattern of each side, floor by floor, from left to right as seen from outside. `side0` is the first edge of the outline |
| `walls`, `walls1` … | Material and colour for each floor; with a number, for one side only. `plaster`, `rough`, `tile`, `tile15`, `glazedbrick`, `mosaic`, `azulejo`, `slabs`, `brick`, `ashlar`, `sawn` (long sawn blocks), `rubble`, `split`, `blockwork` (small split blocks in even courses), `pointed` and `pointedrubble` (blocks and rubble with their joints filled with white mortar, which goes grey with `wear`), `crazy` (flat stones of every shape), `facing` (slim bricks), `granite`, `concrete`, `metal`, `ribs` (sheets with upright ribs), `panel`, `wood` |
| `stone`, `base` | Frames of the openings: material, width, `quoins`, `course`; height and material of the plinth |
| `frames`, `shutters` | Colour and division of the windows; `roller` or `leaves`, colour, share that is closed |
| `balconies` | `bars`, `lattice`, `scrolls`, `flat`, `tubes`, `glass`, or `solid` and `low` with a material; colour, depth, `rail`, `slab`; `hung` for baskets of bars without a floor of their own |
| `eaves`, `arcade`, `attic` | `tiles`, `slab`, `stone`, `parapet`, `wood`; depth and columns; top floor that stands back: how far, how high, how much higher its roof is at the rear, its material and colour, `front` if only on the side of the street, `blind` without windows |
| `signs`, `awnings`, `pipes`, `doors`, `panels`, `accent2` | Colours; `awnings` with `front` hang on the side of the street only; `pipes` = `none`: no gutters and no rain pipes |
| `jetty` | The upper storeys stand out over the street: how far, how far they hang down below their floor, the colour of the boards underneath, and the sides, such as `.55 .55 #683e2a s0 s1` |
| `bands` | Material of the strips below and above the windows of the upper floors, with their heights |
| `louvres` | Flat sunshades over the windows: colour and depth |
| `unseen` | `1` if no street has a view of the building |
| `wear` | 0 for a new wall, 1 for one that loses its paint |
| `lift`, `under`, `low0` … | Metres the ground floor stands higher than the ground before the front; height of a storey below it, on the side where the ground falls away, and its pattern on that side |
| `over` | `1`, together with `lift` and `ground_floor`: a storey that stands back on the roof of another building |
| `ridge`, `hip`, `pitch` | `front` or `deep`: a gabled roof runs along the street or away from it; heading of the one end that slopes; how steep it is |
| `chimney` | `0` for none, or its place, size, height and colours, with `flared` for one with a wider top |
| `level` | Metres east and north of the library: the heights of all drawn sides count from the ground at that place. With `=` before it, a height above the sea, from which walls and roof of all sides count |
| `ground_floor` | Height above the sea of the ground floor. Without it the program takes it from the ground before the front |
| `crown` | Corners of the tiled roof, metres east and north of the library, where it covers only part of the building; the rest is flat |
| `fall` | A roof with a single slope: heading in which it falls, and by how many metres |
| `plant` | `none`: no machines, no head of a staircase on a flat roof, because the aerial photo shows none |
| `planes`, `soffit` | A roof told plane by plane: the corners of each as `u,w,z`, along the front from its left end, into the depth of the house and above the level its heights count from; planes are kept apart by `;` and may begin with `metal#…`, `concrete#…` or `panel#…`. The walls rise to the tiles. Colour underneath and thickness of the roof |
| `yard`, `plot` | What parts the garden from the street, in the words of a `fence`, with `gate`, `door` and `side` for the walls towards the neighbours, or `none` where everything before the house is drawn by hand; what lies in the garden: `lawn`, `paved` or `none` |
| `row` | Houses with the same word share one roof |

A balcony written as `B5!` has a tray of concrete above it, the shape of the balcony once more.

### Fronts drawn piece by piece

165 outlines follow `data/fronts.txt` instead of such notes: thirteen houses on the west side of Praça da República, from the
pharmacy to the pastry shop at the northern corner, eleven on its east side, from Edifício Gomes to Praça 5 de Outubro, and
fifteen on the east side of Praça 5 de Outubro, from the corner opposite the filling station to Beco da Oliveira; the block on
Rua 24 de Outubro opposite the town hall, on all four sides; seven houses on the west side of Rua 25 de Abril, from the corner of Rua Primeiro
de Maio to Foto Felicidade, and the three after it on the south side of Avenida Prof. Machado Vilela; four buildings in the west of that avenue, with
the restaurants Camada and Letraria; the station of the GNR and the former primary school on Rua dos Bombeiros; the corner house with Damabrigo
and Flor de Lis and 82 more in the quarter east of the centre, where some houses are made of two or three parts;
the three parts of the gym on Avenida Prof. Machado Vilela; six buildings at the upper end of Avenida Dr. Bernardo Brito Ferreira; the two
blocks of flats near the secondary school; the House of Toys and the chapel of Santa Engrácia. There every
frame, leaf, railing, step, gutter and lantern has its own place in metres: first along the front from its left end, then above
the pavement. A building takes a front with the property `drawn0` = its name, for the first side of its outline, `drawn1` for
the second and so on, and `drawnA` for the top floor that stands back; the other sides and the roof keep their notes.
`src/elevation.cpp` draws it.

The sizes come from street pictures: those of May 2024 for the west side, those of June 2022 and June 2024, in which the sun
does not stand behind the houses, for the east side, and for Praça 5 de Outubro those of June 2022 from the lane and of June
2026 from the main road, which show the whole row across the square. Edges that are known to be level or upright, or to repeat,
gave the place, the direction and the height of the camera, and with those a point of the picture becomes metres on the wall.
Two or three pictures of each front, taken a few steps apart, are solved together, so that a corner seen in all of them is one
point. They agree to about 10 cm.

Edifício Gomes, numbers 28 to 44, was finished after those pictures were taken. Its old granite front was kept and is measured on
them. The brown storeys above it and the side in Rua Maria do Céu Vilhena da Cunha come from the picture of the finished building that its
builder shows, [Construções Vilaverdense](https://construcoes-vilaverdense.com/imovel/edificio-gomes/), measured with the old front
as the ruler; the outline of its roof is that of the aerial photo of 2025. Details may have been built differently.

The block on Rua 24 de Outubro was measured on pictures of May 2024 and June 2026 from sixteen places round it, four of them for its
backs, which are seen from Rua do Município and from the lane behind. Dirt that has run down from the balconies is drawn where the
pictures show it.

Praça 5 de Outubro is shown as it was in June 2026, when numbers 84 to 90 had just been restored: dark green tiles between frames
of clean granite, a storey of ribbed metal and a roof terrace behind them. The corner house opposite the filling station stood
under scaffolding that month and is shown as it was in June 2022.

The gym on Avenida Prof. Machado Vilela was measured on pictures of May 2024 from five places. Earlier versions had taken its terrace of artificial
grass for a playing field on the ground. The platform of the flats by the roundabout near the hospital, with its eleven steps, comes from pictures
of May 2024 from two places, the aerial photo and the laser survey.

The upper end of Avenida Dr. Bernardo Brito Ferreira, from the old school to the roundabout, was measured on pictures of June 2026 from four
places along the avenue and on the aerial photo of 2025: the low shop with the hall behind it, the corner house with the restaurant and its
side in the lane, the flats with small glazed tiles, the long house of shops across the avenue, the old house of granite and the flats at the
roundabout. The same edges seen from two places agree to about 15 cm. The old school itself, now the Centro de Dinamização Artesanal, is a model of its own, `src/artisans.cpp`: its front, the garden wall
with the iron fence, the gate, the stairs and the letters along the lane. The two sides that no street has a view of are estimated.

The two blocks of flats in Rua Prof. Dr. José Bacelar e Oliveira, with the study academy, were measured on pictures of May 2024 from four
places round them: the shops, the glazed corner, the round balconies like bowls, the painted panel. Their east sides are seen by no street and
are drawn like the west sides. The front of the academy, with its boards, the films on the glass and the ribbed panel, was drawn again for version
3.9.0 from two of those pictures and two photos by Joel Azevedo.

The House of Toys (Casa do Brinquedo e da Brincadeira) was measured again for version 3.15.0 on two pictures of June 2026, from the south-west
and from the west: the windows between slabs of granite, the arch of the door, the medallion, the flagpole, the name on the side, the height of the
eaves. The medallion of the patron is of our own design, a head without features. The chapel of Santa Engrácia follows one picture of May 2024. Both
stand where the aerial photo has them.

The west side of Rua 25 de Abril, a street without cars, was last seen by the camera car in March 2010: its upper floors come from those pictures,
the ground floors with their boards from visitors' pictures of 2024, the terrace, the beds and the pergola in front from the aerial photo of 2025.
The party walls were put right with the line of the eaves on that photo. Avenida Prof. Machado Vilela, numbers 17 to 79, was measured on pictures of
May 2024 from two places. All of this is good to about 30 cm.

Foto Felicidade, on the corner of that street and the avenue, was measured again for version 3.9.0 on four street pictures, solved together with the
aerial photo: the glass corner, the band with its name, the balconies with their shades, the kerb, the posts and the lamps of the junction. They
agree to about 10 cm. Two photos by Joel Azevedo show what stands in its windows.

Camada, number 162, has the corner of the brick flats in the west of the avenue. The newest street pictures, of May 2024, are from before it opened:
the front, the deck and the sails above it are measured on them and on the aerial photo, its door and the board beside it follow a photo by Joel
Azevedo of December 2026. Letraria, number 147, is the front
of the brewery's hall; no street picture shows it, so it follows pictures of its terrace and the aerial photo.

The corner house in Rua Luís Vaz de Camões, numbers 21 and 22, with Damabrigo and Flor de Lis under wide eaves, was measured on pictures of May
2024 from four places round it and on the aerial photo, to about 10 cm: both fronts, the terrace with its hut, the wall of black tiles, plants, posts
and signs. Until version 3.8.4 it had a front that belongs to another house.

The station of the Guarda Nacional Republicana on Rua dos Bombeiros was measured on pictures of May 2024 from four places: walls of grey-beige
brick below white plaster, the bands of grey metal, the louvres of brick before the windows, the porch, the garage, the garden, the flagpoles. Only what
anybody sees from the street is drawn, and its arms are left out.

The former primary school beside it, today the Centro de Promoção de Gastronomia e Ciências Gastronómicas, was measured on pictures of May 2024 from
seven places and on the aerial photo, to a few centimetres where two of them see the same edge: two white wings with ribs that go on over the roof,
the glazed arcade, the beams of steel over the square, the letters on the wall. The lawns, the bench, the cycle path with its marks and the setts of
Rua Primeiro de Maio come from the same pictures. The north sides, and a part of the upper floor in the east that trees hide, are drawn like the
sides that can be seen.

The Aldi with its car park, the two blocks of flats beside its way in, the house of green tiles and the white one next to it, all on Avenida Dr.
Bernardo Brito Ferreira, were measured on pictures of June 2026 from five places, the supermarket also on some of May 2024. The two halls of the
padel club Great Padel have their outline from the aerial photo of 2025 and their fronts after public photos of 2023.

The sports ground Cruz do Reguengo and the municipal stadium beside it were measured on pictures of May 2024 and June 2025 from eighteen places and
on the aerial photo of 2025: the whitewashed wall with its boards, the gate of bricks, the green screens, the masts, the dark carpet of the second
ground, the frame of concrete at the way in, the wall with the letters. The boards along the wall are left blank. The same goes for Avenida Cruz do
Reguengo with its 107 parking bays, the cycle path, the raised crossings and the roundabout in the south.

Quinta da Praia Verde, the place for weddings by the river Homem, was measured on pictures of May 2024 from four places. The same corner seen from two
of them agrees to about 10 cm. What faces the river is seen from above only, and the walls there are estimated.

The grounds of the municipal pools come from the aerial photo of 2025: both pools, the paving round them, the lawn, the sand court, the hedge. The
wall along the street with its white railing, the ten poles, the lamps and the trees before it were measured on pictures of May 2024 from three places,
which agree to about 10 cm. The building with its forecourt, the gatehouse and the tall sign follow the aerial photo, corrected for the lean of its
roofs; their heights were measured on the same pictures, and the sides that no street shows are drawn after public photos of the council. It is white,
as it has been since the works of 2024 and 2025. The emblems and photos on the sign are left out.

The Intermarché on the N101 was measured on pictures of May 2024 from five places and on the aerial photo of 2025: the store, the filling station, the
roofs of solar cells over the parking places, the walls and banks, the painted lines. The same corner seen from two places agrees to about 15 cm. The
name stands in plain letters, without the emblem. The house of the Aliança Artesanal was measured again on pictures of June 2026 taken right before it;
its door and windows had stood 40 cm too high. Behind it the white pavilion with the name Namorar Portugal and the halls beside it come from the same
pictures; their backs are seen from above only, and the walls there are estimated.

The secondary school has its plan from the aerial photo of 2025 and its heights from seven street pictures of May 2024. Corners seen from up to four of
them agree to between 5 and 10 cm. The court behind the gate was drawn after press photos, two of them taken from the air, which were looked at only;
from where they were taken was worked out from points that the street pictures give. The fronts towards the inner yards and the north are drawn like those
that can be seen, and the covered ways are taken to be 3 m high, after their shadows. The sculpture in the western court is left out.

The Centro Escolar has its plan from the aerial photo of 2025, corrected for the lean of its roofs, and its heights and openings from four street
pictures of May 2024 and two of September 2010; corners agree to about 10 cm. The yard with its games, which no street shows, follows the aerial photo.
Avenida Dr. João Lobo with its bays, trees and lamps, the square, the roundabout and Rua Dr. Francisco Prieto with its car park come from the same
pictures. On the roundabout stands a plain pillar in the place of a sculpture, whose author is living.

The Santa Casa da Misericórdia, which is the schools, the unit of continued care, the home, the haemodialysis, the bakery and the hospital, was measured on
pictures of May 2024 and June 2026 from eight places and on the aerial photo; the same corner seen from two of them agrees to about 15 cm. Backs and
inner courts are seen from above only, and their walls are drawn like the sides that can be seen. Crests, telephone numbers and the faces painted on
a wall are left out, and the bust before the hospital is nobody's portrait.

The Escola Básica (EB 2,3) was measured on pictures of May 2024 from five places, which agree to about 20 cm, and compared with published photos. The
blocks behind it, the sports hall and the yards follow the aerial photo, and so does every tree of its ground, crown by crown. Walls that no picture
shows are drawn like the others. Banners with politics, faces or telephone numbers are left out.

Avenida Dr. António Ribeiro Guimarães, from the roundabout below the Escola Básica to the top of its climb, was measured on pictures of May 2024 from
some twenty places and on the aerial photo of 2025: houses, walls, gates, gardens, pavements, signs and trees. Rua Padre Manuel Machado Vilela followed
from fifteen places, and the first stretch of Rua Professor Luís António de Oliveira Ramos, with the corner house, from three. The place that a picture
states for its camera is up to 80 cm out here, and was put right by corners that two or three pictures share. The climb is that of the laser survey: from
66.2 to 111.2 m over 552 m, 12.1 % where it is steepest. Gardens stand higher than these streets, and a grid of 2.5 m mixes the two; so the even surface of the
street goes on up to its walls, and the gardens lie behind them as terraces, at heights taken from the pictures. Backs are seen from above only. One house with
its gate, which the pictures blur, keeps plain walls. The great pine at the mouth of Rua Padre Manuel Machado Vilela stands on the pictures of 2024 and
no longer on the aerial photo, so it is left out.

Rua Cidade de Lugo was measured on pictures of May 2024 from seven places and on the aerial photo of 2025: the six modern houses and the one on the
corner, the grey house opposite, walls, gates, pavement, bays, and the junction and the square at its upper end.

The western side of Avenida António Sérgio, from the arch to the roundabout by the Pingo Doce, was measured on pictures of June 2026 from 23 places
and, for the restaurant at its southern end, of May 2024 from one. Corners that two pictures share agree to about 20 cm with each other and with
the aerial photo. In June 2026 the long flats on the corner by the filling station stood behind scaffolding, with their southern side already finished in
white; the whole building is drawn in that white, as it will look after the works. Trade names stand in plain letters, without the
marks of the brands; names of persons, telephone numbers and advertising flags are left out. Lamps, trees and signs stand where two
pictures put them. The eastern side is still drawn by rule.

The quarter east of the centre lies between Avenida Marechal Humberto Delgado, Rua Fausto Feio, Rua Rainha Santa Isabel, Rua Dr.
Domingos da Silva Pereira, Cachada and Cagide. Its fronts were measured on pictures of May 2024, most of them on two or three taken
from different places. They are good to about 30 cm. The place that a picture states for its camera is not exact: in Rua Prof. José
Bento de Morais Soares all of them are 1.3 m out in the same direction. Such an error shows when the same window is measured from two
places, or when doors come out lower than doors are, and was put right before anything was drawn. One house at 94 Avenida do
Autarca, one in Beco da Cachada and one in Rua de Fáfias are blurred in the pictures and keep plain walls. The old house at 746 Rua
António Augusto Costa is shown as it stands, with part of its roof gone.

#### Shops

More than 50 shops, cafés, restaurants, banks and pharmacies of the centre stand in these fronts as street pictures of May 2024 to June 2026 show
them: name and trade on the board in the colours of the house, awnings, blinds, posters, plants, menus and what is put out on the pavement. For
the letters the closest of fourteen cuts of free typefaces was taken, so they come close to the real ones and are not the same. Marks that are logos are
left out, posters are drawings of our own with dashes for words, and names of persons, telephone numbers and addresses on the boards are left out as well.
A shop that has closed or changed since then is still shown as it was: the bookshop Livraria Rainha shut for good at the end of April 2026, and
its windows stay dark.

What is behind the glass is made up. A `room` gets floor, walls, ceiling, lamps and goods by its trade: `clothes`, `bridal`, `books`, `optician`,
`pharmacy`, `butcher`, `jewels`, `restaurant`, `cafe`, `bar`, `bank`, `office`, `hair`, `flowers`, `furniture`, `appliances`, `children`, `photo`,
`goods` or `empty`. `src/shopfit.cpp` puts them there. Daylight falls in through the window and fades towards the back, and the lamps count for more after dark.
On phones, and everywhere from far away, a painted window takes the place of the room.

The lamps of a shop burn while it is open. A line `hours` in `data/fronts.txt` gives the opening hours of the shops after it, written as in
OpenStreetMap: `hours "Mo-Fr 09:00-12:30,14:00-19:00; Sa 09:00-13:00"`; without words it brings back the usual hours of each trade, which
`src/hours.cpp` lists. Thirty shops have the hours that they, the marketplace of the municipality or OpenStreetMap published, looked up on 31 December
2026. The day of the week is that of the present year. On public holidays, and on 13 June, the holiday of Vila Verde, a shop keeps the hours of a
Sunday. One in twelve leaves a small light on when it shuts. In homes the lamps go out late: four in ten are lit at nine in the evening, one in
forty at three in the night.

| Word | What it makes |
|---|---|
| `front NAME LENGTH` | Begins a front: `top`, the height of its walls; `foot`, how far it reaches below the pavement; `wear` |
| `skin u0 u1 z0 z1 o FACE` | A wall: from where to where, how high, how far it stands out. Openings are cut out of it by themselves |
| `window`, `door`, `shop`, `shutter`, `vent`, `void`, `hole` | An opening `u0 u1 z0 z1`. `in` is how deep it sits, `trim` the width of its frame of stone, `proud` how far that stands out; `rise` makes an arch, `cols`, `rows`, `fan`, `bars` divide it, `blind` closes part of it, `leaves` and `panels` belong to doors, `look` and `kind` choose what is behind the glass. A `void` with `open` = `l`, `r` or `lr` has no wall on that side |
| `slats`, `open` on a `shop` | A blind behind the glass, its colour and how far it is up |
| `box`, `plate`, `mould`, `knob` | A block, which with `joint` = height, length and `1` shows joints between its stones, unbonded; a flat piece with a free outline, torn if it has `rag`; a profile that runs along the front, such as a cornice; a turned stone ball or button |
| `course z0 z1 FACE : a,b …` | A row of single stones from `a` to `b`, each with a shade of its own and uneven edges |
| `balcony`, `rail` | A slab with its profile and railing; a railing alone. `round` takes the corners off a slab, `way` gives its outline corner by corner, `open` leaves a gap in its railing from here to there, `horn` and `swell` bend a railing outwards |
| `mosaic u0 u1 z0 z1 FACE …` | Square tiles of several colours, mixed by chance, over a wall of their mean colour: `size` of a tile, `of` the share of each colour. Only from close by |
| `grime u0 u1 z0 z1 FACE` | Dirt that runs down a wall from an edge: its two colours, `much` of it, and in how many `runs`; `grime` on a balcony does it for its slab |
| `iron NAME`, `stroke` | The pattern of a railing, one cell of it, as strokes of flat iron |
| `letters` | Words: `font` chooses one of the cuts in `data/fonts/signs`, `wide` gives their length in metres, `thick` how far they stand out, `slant` leans them, `tilt` lays them back on an awning, `stack` sets them one under the other |
| `awning`, `lamp`, `leaf`, `cooler` | Awnings, with `stripes` if they have some; lanterns on a bracket, or with `spot` a small lamp under a ceiling; louvred shutters that stand open; air conditioners |
| `pane`, `room`, `trade` | A shop window one can look through; the room behind it, from where to where, how high and how deep; what a front with ordinary shop windows sells, so that each of them gets such a room. `film` on a `pane` is a sheet of that colour behind the glass, which glows while the lamps are on |
| `hours` | When the shops after it are open |
| `wing u0 o0 u1 o1 of=NAME` | Another front of the file on a wall that leads away from this one: between two points, each told by how far along and how far out it is |
| `gown`, `suit`, `frock`, `rack`, `seat`, `desk`, `drape`, `photo`, `plant`, `shrub`, `cask` | Single things in a window or before the door |
| `blade`, `fin`, `board`, `bill`, `glow`, `neon` | A sign that stands out from the wall and reads from both sides; a flat board square to the wall; a board that lies on the wall; a poster; a sign with light in it; a cross or a line of light |
| `balls`, `barrow`, `broom` | What an ironmonger or a toy shop puts out on the pavement |
| `pipe`, `gutter`, `tiles`, `wire`, `tube` | Downpipes; gutters; a row of roof tiles; cables from one point to another; a round bar from one point to another, which may lead away from the wall |
| `lean` | A flat piece that leans: at its foot it stands `o` metres out from the wall, at its top `to` |
| `stone`, `joinery`, `doors`, `irons`, `pointing`, `wear` | What the pieces after them are made of |
| `plane` | Moves the pieces after it in or out |
| `again N du= dz= { … }` | Repeats what stands in the braces, one step further each time |

A FACE is a material and a colour, such as `granite#c0bbb0`. The materials are those of `walls`, and besides them `rosette`,
`lozenge`, `dotted` (three patterns of old wall tiles), `standing` and `slim` (glazed bricks set upright), `roughcast`, and `blocks` and `bigblocks`, squared granite in uneven
courses.

### Streets and gardens

| Kind | What it does |
|---|---|
| `street` | Changes an OpenStreetMap way: `width` of the carriageway, `walk` of the pavement, `bays` such as `left 5 18 144` (side, depth, from and to in metres along the way; `5.4/33` lets the bays slant by 33 degrees, `@2.8` sets the distance from one to the next), `surface`, `laid` for the direction of the setts, `moved` if the line itself, with all its corners, replaces the mapped one (where it ends before the street does, the rest stays as mapped), `posts` = `0` if the program puts no lamps there, `a` behind the depth of a bay for bays of asphalt with painted lines, `middle` = `solid` for an unbroken line in the middle |
| `cubes` | Shade of the granite cubes on the pavements inside it; more than 900 m from the library pavements are of cubes only inside such an area |
| `paved`, `bed`, `island`, `mark` | Yards of concrete, tiles, setts or asphalt, with `look` = `blocks` of small blocks of concrete whose long side lies at the compass heading `turn`; where two overlap the first in the file counts; small lawns with an edge, with `rim` one of granite as wide as it says, and with `look` = `soil` bare earth; traffic islands; painted lines with a `dash` |
| `inset`, `sign` | Cubes of another colour let into a street, for crossings, or other paving: `look` is `white`, `concrete`, `slabs`, `asphalt` or `cubes`; the sign beside a crossing, with `look` = `zebra lamp` on a post with a lamp |
| `redo`, `noarea` | Nothing that follows from the map is drawn here: a junction that is drawn by hand instead (`lines` = `0`: the painted lines that the program found on the photo are left out too); the car park or pitch of the map that holds this point is left out |
| `roundabout` | Where the map has a mere point: a ring `radius` metres round its island, to which the streets that end at the map point `node` are led |
| `court` | Playing field with the lines of its game: `sport` is `soccer`, `handball`, `basketball`, `tennis` or `none`; `colour` |
| `lane`, `pavement` | The carriageway and the raised pavements of such a junction |
| `terrace`, `pit` | Ground raised or sunk to the height `level`, with its walls. `tilt` lets it slope: by how many per cent it rises towards the east and towards the north, such as `-8 -14.2` for the way down to the car park under Praça do Município; `level` is then the height in its middle, and the walls of a `pit` hold the ground beside it. `kerb` is how thick the paving on a `terrace` is, `look` what its walls are made of, such as `rubble #857f74` |
| `ground` | A yard between a bank, a wall and a house, where the laser survey runs from one to the other. `heights` gives the height above the sea at each corner of the outline, one after the other; between them the ground goes on evenly. `reach` is how far beyond its edge it runs into the ground beside it |
| `steps` | Broad steps along the edge of a `terrace`, which is the line, with the terrace on its left. `top` is the height above the sea of the first, `count` how many there are, each `rise` metres lower and `tread` metres further out than the one before; `look` is their stone |
| `zebra` | A crossing from kerb to kerb: `length` along the street, `step` from stripe to stripe, `stripe` its width, `turn` its heading; `count` how many there are; `ramps` the two rows of squares before and behind a raised crossing, for each side the distance of the nearer row from the middle, the place of the first square, and the numbers of the first and the last; `part` = `1` for a piece of a crossing that is drawn already; `paint` = `0` if the stripes are of white cubes, drawn as `inset` |
| `fence` | A garden wall, railing or clipped hedge with its gates, or `chain`: posts of rough granite with a chain between them. The railing may be one of those in `data/fronts.txt`; `over` lets brambles or vines lean over the wall; `top`, such as `84.8 83.9`, gives the heights above the sea of the upper edge at the two ends, where it does not follow the ground. `src/yards.cpp` lists the words |
| `litter` | Trodden earth under old trees, with leaves on it |
| `tree` | `species` and `crown` in metres; `cedar` is a true cedar; `umbrella`, `ball` and `cone` are clipped trees; `ginkgo` may have a trunk clad in ivy up to `ivy` metres and a `hedge` round its foot; `plum` has purple leaves; `pollard` is cut back to its stumps every year; `birch` has a white stem and hanging twigs; `crape` is a small street tree with a light crown; `dome` is cut into half a ball on one stem, `cloud` into `pads` on bare branches. `silk tree`, `golden` (an arborvitae), `stone pine`, `oleander`, `pin oak` and `fruit` (an orange or lemon tree of a garden, ragged and close to the ground) are further species. A tall `palm` stands `lift` metres above the ground, on a `palm trunk` of its own. `foot` is how high the crown begins, `pit` = `grass` puts the tree into a round patch of grass without a rim, `pit` = `none` leaves the ground as it is |
| `planting`, `inlay`, `lowwall` | On Praça do Município only: clipped hedges (a line with its `width`), beds of flowers (an area) and round bushes (a point with its `size`), each of a `plant`; what is let into the slabs, by its `look`: `brick`, `soil`, `buff`, `slot` for a gutter, `grate`; low walls and stone benches |
| `lawn`, `verge` | Grass, with an edge of granite where a pavement meets it; a strip of it beside a carriageway. `look` = `worn` lets bare soil show; `edge` = `sharp` cuts a narrow strip out exactly, where the picture of the ground with its cells of 1 m would blur it; `tint` is its colour on the photo |
| `platform` | A raised floor at `top` metres above the sea, or `rise` metres above the ground, on a wall of `look`; `rail` lists the edges that have a railing |
| `beam` | Beams along a line, `deep` by `wide`, their upper edge at `top` metres above the sea, with posts as thick as `post` at the distances listed in `posts` |
| `roofbox`, `solar`, `roofwall`, `pool`, `canopy` | What stands on a roof, with its `height`, and with `look` = `dome` a dome of glass; a `roofbox` less than 5 cm high is a strip of clear sheets, flat on the slope; solar panels, which lie flat on a sloping roof and may also stand on the roof over a car park; walls between the terraces on a roof, with their `height` and `colour`; swimming pools, with `up` = `1` on such a terrace; roofs on posts |
| `monument` | Something with a model of its own, `model`, that looks to the compass heading `turn`: `war memorial`, `fountain`, `doll`, `woven fountain`, `old gateway`, `flower bowls` (two bowls of geraniums on a bar across a lamp post, at `height`), `fireman`, `post box`, `flight` (an outside stair, `turn` is the way up, `up` the height at which it begins, `wall` the side with a wall), `glass terrace`, `rope terrace`, `corner awning` (sheets on a frame that goes round the corner of a house, with the tables below it), `zone sign`, `name board`, `way signs`, `finger post` (boards that point their own way: `text` holds heading, height and words of each), `arrow sign`, `way board` (a board with an arrow and a `text`, read from both sides), `cabinet` (an electricity box, `width` by `height`, with the widths of its `doors`), `crossing light`, `twin lamp`, `phone box`, `waste drum`, `no entry`, `stairwell` (steps down along `line` to `depth`, with a railing), `tables` (café tables with their chairs), `drum bin`, `sign post` (traffic signs one below the other, `text` names them: `no entry`, `crossing`, `hump`, `parking zone`, `advice 30` and others), `way boards`, `board box` (a glass box for menus), `block` (a low stone with a plate), `slotted post`, `white post`, `arbour`, `shrub box`, `round hut`, `yucca tree`, `flower trolley`, `granite table`, `notice pillar`, `old steps`, `lady fountain`, `plate` (a sign, or letters on a wall if its `colour` is `none`), `lattice mast`, `granite post` `floodlight` (a mast of a playing field, `height`), `pair lamp` (two lamps on one mast, the `low` one for the pavement), `mast lamp`, `wooden mast`, `chevron board` (`to` = `left` or right), `hedge box`, `glass screen` and others at the end of `src/park.cpp`, `src/street.cpp`, `src/kerbside.cpp`, `src/station.cpp` and `src/alivio.cpp`; a `flagpole` may have a `flag`, whose colours go from the pole outwards, `drop` metres long; `src/school.cpp` has what stands on and between schools, such as `climbing net`, `toy slide` and `goal`, `src/forecourt.cpp` what stands before a hospital or a gate: `arm barrier`, `glass booth`, `leaning board`, `room board`, `bust`, `post lantern` and `wood pole`. What stands in car parks and at filling stations is in `src/carpark.cpp`: `sail row` (cloth over a row of parking places: `units` are the lengths along it, `ground` the heights of its posts, `double` two rows back to back), `trolleys`, `wheel stops`, `fuel roof` (with its `pillars` and `names`), `fuel pump`, `tall board` (a sign, from the ground or on legs: `fields` are strips of colour, `words` lines of plain letters, `prices` digits, `upright` a word read from the foot to the top), `striped bollard`, `height bar`, `pergola`, `play house`, `wash bays` (`posts` tells where the posts of unequal bays stand, `room` which bay is closed), `white tank`, `hydrant`, `road mirror`, `palm trunk`, `flax`, `glass wall` (panes between slim posts along `length`), `solar roof` (a flat roof with solar cells over parked cars, on `posts` that `lean` outwards in front; `cells` tells how much of it they cover), `hooped roof` (blue sheets over hoops, `spans` side by side), `wash vaults` (such roofs over the places where cars are washed), `air pipes`, `bare frame` (the posts and beams that a sign has left) and `post boards`. A `fuel roof` may follow an `outline` of its own, with a `line` of colour round its edge and `round` pillars. What belongs to a school is in `src/school.cpp`: `passage` (a covered way or a bridge, `length` by `width`, its underside at `height`, on `posts`; `panels` names the sides that are closed with sheets, in the colour `panel`), `air duct` (along a `path` on a roof), `air machine`, `saw roof` (skylights, `rows` of them one behind the other) and `turnstile`. The places in these notes count from the middle of the thing, along it and across it |
| `hedge`, `shrubs`, `lilies`, `flowers` | Clipped hedges, along a line or over a whole area; loose bushes, each of a `plant` such as `green`, `gold`, `lavender`, `photinia` or `juniper`, with `bloom` = `spikes` acanthus; beds of flowers, with `plant` = `pansies` and their `height` |
| `path` | A path `width` metres wide along a line; with a `look` it is paved so, and `raised` = `1` lays it as high as a kerb |
| `lamp`, `bench`, `bin`, `cable` | Single lamps, benches and bins; slim posts with a wire between them. A lamp's `look` is `tall`, `flat`, `globe` (a ball of glass, silvered above) or, without the word, the one with two discs. `height` makes it higher or lower than usual. The model `saucer lamp` is a flat disc on a bent arm, `reach` metres out |
| `poles` | Concrete poles from one to the next with their cables: `lamps` and `posts`, a 0 or 1 for each, tell which carry a lamp and which are left out because the line ends on a house, at `ends` metres; `turn`, the heading of the lamps; `wires`, how many |
| `vineyard` | Rows of vines; `row` is their angle, counted from east against the clock |
| `traced` | An area in which only traced and mapped buildings count, none of the machine-traced outlines |
| `noway`, `nosign`, `nocar` | No street, no sign and no bus stop, or no parked car (within `radius` metres) is put here by the program |
| `node` | Moves a point of the map |

A building with the property `landmark` is drawn by a model of its own instead of its notes: `wayside` is the chapel of
Senhor do Ribeiro, `academy` the music academy, `pavilion` the café and tourist office, `knowledge` the House of Knowledge.
`fire hall`, `fire entrance`, `fire tower` and `fire new hall` are the four parts of the fire station, `avenue white` and
`avenue arcade` the two buildings opposite the hospital, `bank corner` the building with the bank on Praça do Município, and
`artisans` the house of the Aliança Artesanal.

### Praça do Município and the town hall

The square was surveyed again for version 3.1.0. Six street pictures of June 2026 along the avenue agree among themselves to
about five centimetres on where they were taken, so the place of a thing is the point where the lines of sight from two to four
of them cross: the corners of the town hall, the stair, walls, benches, trees, lamps, letters and signs. Beds, hedges and gutters were read
from close-ups of the aerial photo of 2025, which lies 30 cm west and 60 cm south of the pictures; everything was brought
to its position. The outline of the town hall had stood up to 1.7 m too far north and the library one metre too far south.

The square lies in a grid of its own, `u` northwards along the avenue at 17.28 degrees and `v` eastwards, in metres from the
library; `src/square.cpp` and `src/townhall.cpp` use it. The kerb is one straight line at `v` = 18.5. The ground was read from
the same pictures: it rises by about 40 cm from the kerb to the foot of the town hall. Heights on the building agree to 10 cm
from place to place. The grounds behind it, with the plums, the hedges, the path between them, the cycle path and the
parking bays, come from eight pictures of May 2024 and the aerial photo, to about half a metre.

The way down to the car park under its western corner, with the concrete shelter, the stairs and the sunken garden, was added for
version 3.3.0 from three street pictures of May 2024, whose places follow from the corners of the library and of the town hall. The slope of the
ramp, 16 per cent, and the level of the garden come from the laser survey, the crowns and trunks of its five birches from the pictures and the
aerial photo. Sizes agree to about 20 cm.

### The plane avenue and the park

No photo from the air shows the ground of the avenue, because the crowns close over it. It was measured on eleven street
pictures of June 2026, whose places are known. Their camera stands 1.8 m above the road; the width of cars, the stripes of the
crossings and the distance between two pictures agree on that. The carriageway is 8.2 m wide, the grass strip in the west 3.9 m,
the promenade behind it 5.3 to 5.8 m; versions before 3.8.3 had 7.6, 4.2 and 6.5 m. The trunks of the 61 planes, the crossings, lamps, benches, hedges and the slim posts over the road
were read from the same pictures, to about half a metre.

The crowns and the trees beside the promenade come from close-ups of the aerial photo, one by one. The two agree: three
trees that the street pictures show clearly stand within a metre of their crowns in the photo.

### Praça da República

The one-way street before the houses was measured on the aerial photo of 2025 and on some twenty street pictures of May 2024, taken
from nine places along it. The carriageway is 4.8 m wide, between two flush lines of granite slabs. On the side of the houses cars
stand in a row, on the side of the park nose first in bays that slant by 33 degrees, two to five of them between one tree and the
next. The eleven planes stand at uneven distances in beds of trodden earth with granite kerbs. The path for bicycles behind them
runs round the lawn at the northern end. Trunks, beds and lines are within about half a metre.

### Praça 5 de Outubro and the way north

The main road, the taxi lane beside it, the strip between them, the stair and the kerbs before the houses were measured on
street pictures of June 2026 from thirteen places. Where each was taken was worked out from the houses, or, at the mouth of Beco
da Oliveira, from the paint of the crossing, which the aerial photo shows too. The places that the pictures give for themselves
are off by a metre and a half to the north-west there. The N101 is 7.3 m wide. South of the arm that comes from the west it lies
1.0 to 1.3 m further west than versions before 2.13.0 had it, north of it up to 2 m further east; the houses moved 1 to 2 m east,
and the two buildings of Avenida Dr. Bernardo Brito Ferreira 1.8 m south-east. Kerbs, posts and signs are within about 20 cm near
the road and half a metre further away.

In version 3.8.3 the trees of both rows, the lamps, benches, bins, signs and the electricity box along the main road were measured once
more, on thirteen street pictures of June 2026 from seven places. The lines of sight from two to five of these places cross within 1 to
10 cm. The phone box, the shadows of a lamp and the paint of the crossing on the aerial photo say that the pictures place themselves 35 cm too
far east and 60 cm too far north, as they do on Praça do Município. Some things had stood up to 4 m off.

### Junctions

The map gives a street as a line. Where two lines meet, the program rounds the corners, and that is often not what is there. The
junctions of the centre were therefore drawn by hand, some forty of them, on the aerial photo of 2025 at 25 cm a point, and so
were the N101 from the southern crossroads to the town hall and the streets behind it. Where trees or shadows
hide the ground, street pictures of 2024 and 2026 were used. The place where such a picture says it was taken is off by one or
two metres; it was corrected with kerbs and stripes that the photo from the air shows as well. What is hidden on both was
continued in line with what can be seen. The error is about 30 cm in the open and up to a metre under the trees.

### Streets, crossings and painted lines on the photo

For version 3.8.3 everything within a kilometre of the library that lies on a street was compared with the aerial photo of 2025, by a program and
then by eye. `data/photo.txt` holds what came out of it, one row for each:

| Row | Meaning |
|---|---|
| `n` point east north | A point of the map and how far it was moved, in centimetres |
| `w` street width | The width of a street in decimetres |
| `m` street | A street whose course was compared with the photo, so that nothing else moves it |
| `l` width east north ... | A painted line: its width, its first point, and from there the way to each next one, in centimetres |
| `x` point | A crossing of the map that is not painted on the ground |
| `z` distance, `b` rectangle | So far from the library, in metres, no crossing and no line is painted by rule; two corners that the photo does not reach are left out |

180 pedestrian crossings were measured one by one: place, direction, number of stripes, and the squares on the ramps of the raised ones.
The kerbs beside them reach as far as the stripes do. For the lines along the streets a program straightened each street on the photo
and looked for narrow bright lines that keep their place across it. Each dash lies where it lies on the photo; those that a parked car
or a tree hides were filled in, in the measure of their neighbours. The stop lines before the crossings were found in the same way, and each was
looked at. Streets without lines on the photo have none.

Avenida Marechal Humberto Delgado between Praça da República and Rua Luís Vaz de Camões was drawn again from five street pictures of May 2024
and the photo: a carriageway of 3.75 m, a strip of granite, parking bays 2.35 m deep, and pavements of 2.7 m in the south and 2.1 m in the north.

Junctions that had been drawn by hand on an aerial viewer turned out to be turned by 0.2 degrees about the library, because the north of the
national map grid was taken for true north. At 500 m that is 1.75 m. 4,820 points, lines and areas were turned back.

### Between the streets

The rest of the centre was gone through in squares of 70 to 200 m, each beside the aerial photo of 2025: gardens, yards, drives,
kitchen gardens, sheds, greenhouses, pools, solar panels and 2,084 trees, one by one. Sheds and annexes of which no street has a
view stand with the outline and the roof that the photo shows; their height was judged by eye. Species of trees inside
the plots are guesses after the shape and colour of the crown.

### Buildings that no list had

The outlines come from sources of several years, and some houses are in none of them. On 31 December 2026 the whole circle was searched on the
aerial photo of 2025 in two ways: by program for everything that has the colour of tiles or of pale sheets, bears no plants and lies in no
outline, and for whatever throws a straight shadow at least 1.8 m deep where the model had nothing. The 400 places that came out were looked at one
by one; fields, pools, yards and parked cars were left aside. What remained was drawn:

- the blocks of flats at the roundabout of the Pingo Doce, the long building of shops behind them, the dental clinic, the car dealer and the
  Kingdom Hall opposite the paint shop, the quarter between the shops and Rua da Carvalhosa, the row in Travessa do Bom Retiro and some twenty other
  houses, front by front after street pictures of 2024 and 2026, as described above;
- 200 roofs with the note `roof25`, most of them farther out or away from the streets. Their outline and colour are those of the photo, to
  about half a metre. How high they are and what their walls look like is estimated.

What was built after the summer of 2025 can only be in the model where a street picture shows it.

### The filling station

The canopy measures 15.0 by 7.0 m, with 4.3 m of clear height, and its long side runs to 15.7 degrees east of north. Its four
corners were found on six street pictures of 2024 and 2026 at once and checked against the aerial photo. The pumps, the kiosk, the
price board and the smaller things around them were placed from the same pictures.

### The sanctuary of Alívio

The church was measured on street pictures from eight places round it and on two round pictures that visitors took in its yard. Where
each was taken was worked out from the front, whose corners the aerial photo of 2025 shows as well. The front is 22 m wide and 33 m
high with the crosses; readings from two places agree to about 15 cm at its foot and 30 cm on the towers. Plan, buttresses,
transept, lantern and the low wings round the chancel follow the aerial photo. The yard with its balustrade, its obelisks and stairs, the
chapel with its bell tower, the fountain, the avenue of planes, the car park, the garden and the picnic park were read from the same
pictures, tree by tree and table by table, and stand to about half a metre. The ground was judged on them at 120 places: the main
yard is 75.1 m above the sea, the car park before it three metres lower.

The image of Our Lady on the gable and the one at the fountain are figures of our own (`madonna` in `tools/make_figures.py`), not
copies. What is behind the building, as far as no picture shows it, and everything inside is a guess.

## Ground

`data/ground.bin` holds how high the bare earth lies, everywhere in the model's circle. It comes from the laser survey (LiDAR) that the
Direção-Geral do Território had made of mainland Portugal: an aircraft measures the distance to the ground by laser, and from the
points that came back from the earth itself the office makes a *Modelo Digital do Terreno*, without houses, trees or cars. It is open data
under CC BY 4.0, at [cdd.dgterritorio.gov.pt](https://cdd.dgterritorio.gov.pt). It was read here from the tiles of
[Mapterhorn](https://mapterhorn.com), .89 m from one pixel to the next, and put on two grids by `tools/make_ground.py`:

| Grid | Reaches | Evened out over | Rounded to |
|---|---|---|---|
| every 2.5 m | 900 m from the library | 0.8 m | 1 cm |
| every 5 m | from 880 to 2,800 m | 1.6 m | 5 cm |

The head of the tool explains the file. The editions for phones take only the part they need out of it, with `tools/light_data.py`.

**The council's survey.** `data/heights.csv` has 787 heights: longitude, latitude, metres above the sea and the scale of the map they come
from. They were read by eye from a survey at 1:1,000 by Infoportugal, approved by the Direção-Geral do Território on 16 June 2017, on
the plans of the detailed plan for the area of the fire station (*Plano de Pormenor da área envolvente ao Quartel dos Bombeiros*). It
states an accuracy of 0.30 m in plan and 0.40 m in height. These points no longer shape the ground; they check it. In the middle, the laser
lies 16 cm above them, for which no reason was found. All levels that had been worked out on street pictures hang on these points, so
the laser's heights were lowered by those 16 cm. After that half of the points are met within 12 cm by the finished model and nine in
ten within 54 cm. The largest difference, 3.8 m, is where something has been built since the survey.

Up to version 3.2.0 the centre was laid through these points and through some 1,250 more, read from the council's map at 1:10,000 or judged
on street pictures, and around it stood what satellites had measured, corrected with the same heights. Compared with the laser, half of that
ground was more than half a metre off within 300 m of the library, one place in ten more than two metres, and in the woods between 2 and
2.75 km half of it more than two metres.

**Streets.** The survey still shows cars, and walls and banks close to a street pull its edges up or down. So each street is read every two
metres in the middle of its carriageway: its height, and how much it falls to one side. Streets that go on into each other on the map are
read as one. Through the readings of some twelve metres before and behind each place goes a curve, and what lies far off from the others
counts for little. The pavement goes on from the edge of the carriageway, a kerb higher; a bank or a wall begins behind it. Paved
squares and yards lie in small planes, as long as those stay within some ten centimetres of the survey.

**Walls.** A grid of 2.5 m cannot follow a wall. Beside the terraces of the church, the chapels, the courthouse and the sanctuary, and beside
raised pavements and sunken yards (`terrace` and `pit`, see below), the ground takes the height that the survey shows some steps away from the
wall. Under a house, where nobody sees it, it takes the height before the nearest free wall. Low buildings between two blocks, which the survey
took for ground, are houses in the model.

Within 400 m of the library, 81 % of the places one can set foot on are within 10 cm of the laser survey and 94 % within 20 cm.

**Beyond the circle** three plain ESRI grids, which any GIS program opens, give the relief, each wider and coarser than the one before:

| File | Reaches | A point every | Source |
|---|---|---|---|
| `relief_near.asc` | 7 km | 23 by 31 m | EU-DEM v1.1 |
| `relief_mid.asc` | 24 km | 69 by 93 m | NASA SRTM, 1 arc-second, tile N41W009 |
| `relief_far.asc` | 72 km | 280 by 370 m | the same |

`tools/clip_region.py dem` cuts them. EU-DEM is a model of the Copernicus programme with a point every 25 m: *produced with funding by the
European Union, © European Union, Copernicus Land Monitoring Service, European Environment Agency (EEA)*. SRTM is in the public domain.
Satellites see tree tops and roofs, so their heights are some metres off. At the edge of the circle they are bent to meet the laser's
heights, and the difference fades out behind it.

The heights were compared with known places in the same tile: the library is at 81.5 m, Bom Jesus do Monte at 413 m, Sameiro
at 564 m and Braga cathedral at 192 m.

## Google Maps and photographs

Google Maps was used for looking, with the satellite view and Street View pictures taken between June 2022 and June 2026 (for Rua 25 de Abril
also March 2010), together with photographs found on the web. They decided:

- the shape, heights and materials of the landmarks, listed below;
- the fronts of the buildings around Praça da República, along the avenue, round the library and in the larger blocks
  further out, and of the whole quarter east of the centre: floors, openings, colours, tiles, balconies, shops, wear;
- what the streets and pavements of the centre are made of, how the stones are laid, kerbs, parking bays and markings;
- garden walls, stairs, lamps, benches, hedges and the kinds of trees in the squares, along the avenue and round the library;
- the outline of the chapel of Santo António, its yard and stairs, and that of the granite manor beside it;
- the sanctuary of Alívio with everything round it;
- the monuments, fountains, beds and the playground of the park, and the small chapel of Senhor do Ribeiro.

For the landmarks and the fronts drawn piece by piece, the same view was drawn with the program and compared with the street
picture side by side. Names on shops come from OpenStreetMap, but for the shops of the centre described [above](#shops), where they are those on
the boards in the pictures.

Google Maps also gave the positions of five places to check that the model lines up: the library, the town hall, the new
and the old parish church, and Quinta da Praia Verde. No Google image, map tile or 3D model is in the repository.

## Materials

Everything in `data/textures` was made with `tools/make_textures.py` from photo scans:

- [ambientCG](https://ambientcg.com), CC0: Asphalt010, Asphalt026C, Bricks029, Bricks076C, Concrete032,
  Concrete034, Grass004, Gravel004, Ground003, Ground026, Ground037, Ground042, Marble001, Metal002,
  Plaster002, Plaster003, Rock034, RoofingTiles013A, Shells001, Tiles101, Wood049;
- [ez-tree](https://github.com/dgreenheck/ez-tree) by Daniel Greenheck, MIT licence: bark and twigs.

Portuguese pavings, rubble walls and most leaves are arranged by the script out of pieces of these scans. Setts and paving
cubes are laid stone by stone, each with its own size, shade and tilt. For every picture of a twig the script makes a second
one that says which way each leaf faces and how much light it lets through; the tilt of the leaves is made up.

## People

`data/people.bin` and the pictures `data/textures/folk_*.jpg` were made with `tools/make_people.py` from the
[Microsoft Rocketbox Avatar Library](https://github.com/microsoft/Microsoft-Rocketbox) (© 2020 Microsoft, MIT licence; see
[LICENSE-DATA.md](../LICENSE-DATA.md)). The library is described in M. Gonzalez-Franco et al., *The Rocketbox library and the utility of freely
available rigged avatars*, Frontiers in Virtual Reality, 2020, [10.3389/frvir.2020.561558](https://doi.org/10.3389/frvir.2020.561558). None of the
people stands for anybody of the town.

| | |
|---|---|
| Figures | 24: twelve men, ten women, a girl and a boy, all in everyday or working clothes |
| Models | Three of each: 7,000 to 9,000 triangles close by, 2,300 a few steps away, 900 further off |
| Pictures | Skin, clothes and hair of a figure on one picture of 1,024 pixels, the face larger than the rest; a second one marks skin, cloth and hair, a third the folds and wrinkles |
| Bones | 26 of the 80 in the library; the fingers are bent once, as in a hand at rest |
| Movements | 23 recordings of real people: walking, waiting, looking around, talking, listening, sitting, a phone call |

Cloth and hair can be dyed: the program takes the brightness from the picture and the colour from a list, so that the same figure does not come round
twice. It works out how far a step leads from the recording, blends one movement into the next, sets each foot on the slope or the step that is there,
sits people on the seat that is there, and turns the heads towards whoever speaks. Hands of drivers follow the steering wheel.

`data/driver.bin` and `data/textures/driver_*.jpg` are the arms of the visitor at the wheel. `tools/make_driver.py` cuts them out of one of the same
figures, makes them finer, keeps every joint of the fingers and closes the hands round the rim of the wheel.

What they do is not based on any count: where they go, how many there are at each hour and who sits outside which café is made
up by the program.

## Statues and reliefs

`data/figures.bin` was made with `tools/make_figures.py`. Each figure is a body from MakeHuman (CC0), bent into its pose, with robes,
hair and the things it holds modelled round it as distance fields; the whole is then turned into one skin and thinned out. With `--look --only=NAME`
it makes a single figure and shows it. How open
to the sky each point lies is stored with it, and the shader uses that for the patina of the bronze and the dirt in the folds. Heads
and hands are worked out by themselves on a finer grid and stored as parts of their figure, such as `suitor.head`.

The doll of the playground comes from the same script. Her paint, `data/textures/doll_c.jpg` and `dollback_c.jpg`, is drawn by it too:
each flower, heart, bird or key is laid on the curved skin where it belongs, so that nothing is stretched, and only then unrolled
into the picture. The motifs are old ones of the lovers' handkerchiefs; these drawings were made for this model.

## The opening screens

`data/start.txt` holds the needlework: 22,300 stitches, each with its place, its length, its colour and its kind of thread, in the order in
which they are sewn. `tools/make_start.py` designs it. The handkerchief has a map of the streets round the library, 2 km wide and
1.1 km high, from OpenStreetMap: main streets are dark stems, the others light ones, and the brook, the ribeiro de Pedome, is the blue line. Below
it stands a verse, in which every word has a colour of its own, as on the old handkerchiefs; the lighter threads are laid a little thicker, so
that they are easy to read. The heart is the library, and the flowers stand at places from `data/stories.json`. A street is sewn after those between it and the library, so the map grows from the heart
outwards while the model loads. Birds with letters, hearts, keys, grapes and flowers are old motifs of the lovers' handkerchiefs of Vila Verde;
these were drawn for this model, and the verse was written for it. The words follow Playwrite Portugal by TypeTogether, the handwriting that is
taught in Portuguese schools.

`src/needle.cpp` for the program, and `web/index.html` for the page, lay each stitch as a thread with fibres, sheen and shadow, as fine as the
screen shows it. There are no pictures of the embroidery in the repository. The picture that a message or a post shows for the address of the
page, `docs/images/preview.jpg`, was sewn with the same tools under a picture of the model.

The icon is the heart that stands for the library on that map. `web/icon.svg` draws it plainly, with a seam, for small sizes;
`tools/make_icon.py` makes the other icons of the page and that of the Windows program, the large ones out of the stitches themselves.

The texts on these screens are set in Linen Serif, `data/linen/`: the Latin letters of Lora by Cyreal in three weights, under a name of their
own as the licence asks.

## Centre and scale

The centre is the middle of the library's outline (OpenStreetMap way 347382497), at 41.64925280 N, 8.43605065 W. East,
north and up are the axes, in metres. The projection is a flat plane that touches the WGS84 ellipsoid at the library.

## Landmarks

Outlines are mapped unless the table says otherwise. Heights were worked out from street pictures: with the position and
height of the camera, an angle gives a height. Expect them to be within half a metre near the ground and within one or two
metres on the towers.

| Landmark | Follows the pictures | Guessed |
|---|---|---|
| Municipal library, in the former town hall | North front measured on two pictures of June 2026 and one of April 2015 that agree to about 10 cm: granite centre with three arches and arched leaves, long iron balcony, door with its fan, steps and ramp, parapet with the arms in a round gable; eight windows a floor on the long sides; tile picture, lantern, dormer | Exact shape of the arms, sides seen only from afar |
| Court | Sizes from ten street pictures of 2010, 2015, 2024 and 2026 and the aerial photo: seven bays with balconies above barred windows, entrance with the great window, pilasters with obelisks, north block with its window and arms, open gallery with tiles and dark beams, west wing, steps and ramp; the roof of dark slate, the chimney and the letters over the door as pictures of 2024 and the aerial photo of 2025 show them | The rear, seen only in part; the relief of grey granite, which has its real place, size and theme but a composition of our own: a veiled woman with the balance and a book, a young man with a shield and a scroll |
| Café and tourist office | Thin roof, glass walls, timber block, louvres, letters, parasols and steps, placed with two pictures of May 2024 and the aerial photo | The glass rooms on the side of the park |
| Statue of Professor Machado Vilela | Place, height, dress, pedestal and inscription, from pictures of 2024 and 2026 | The figure itself, which is our own |
| Town hall | All sides, measured on street pictures of June 2026 and May 2024 to about 10 cm: three wings of pale granite with ribbons of green glass, white north block, drums of dark metal at both ends with their box windows, glass tower and granite polygon in the south-west, offices behind louvres on two sides; canopy, stair of 13 steps that goes round its corner, wall of veined marble with the map of the parishes and the name | The bird by the door, whose paint is our own; roof equipment; what stands behind the glass |
| Granite manor beside the chapel | Corners, openings and heights from nine pictures taken from five places in May 2024 and June 2026, which agree to about 10 cm: tower with a cornice, four pinnacles and a window that goes round the corner; door 120; flat-arched windows; porch with two arches behind eight steps with a scroll of stone; slanting buttress; wing with six sash windows, three doors and three windows below; arched gate with its lattice; every wall laid stone by stone | Which stone lies where; the garden side, of which one picture shows a part; the porch inside |
| Chapel of Santo António | White front between granite corners with pinnacles and a cross, broken pediment with its volutes, four-lobed openings, nave and lower chancel in rubble granite; the raised yard with its walls, stone balls and fan of six steps. Every corner of the outline was seen in street pictures under the right angle to a few centimetres | The side towards the houses |
| Chapel of Senhor do Ribeiro | Porch on six granite columns, window and door behind it, bell gable with the bell, iron cross, small curved niche on the roof, annexe with its door, street walls and gates; sizes from three pictures of 2024 that agree to about 30 cm | The rear, the inside |
| Music academy, the old jail | Yellow panels in granite, portal with its round pediment, two barred round windows, coat of arms, the roof that comes down at its left end, the street wall with its square holes and purple gate | What the worn arms show; the sides and the halls behind |
| Old gateway | Place, length 6.7 m and height 5.3 m from the bearings of two pictures of June 2026; frame, sweeping walls, lintel, crest with four scrolls and a groove, courses of stone, spout, bowl and stain, the broken wall beside it from a close picture of June 2022; the two stone troughs; the lamp before it with its two bowls of geraniums | The rear; where it once stood, for which no source was found |
| Fountain of the roundabout | Place, size, round basin, stepped pillars, the idea of a cloth of steel bands | How the bands are woven, which is our own |
| Fireman | Place, size, granite block with its words, dress of the old brigades, axe | The figure itself, which is our own |
| War memorial | Square plinths, crosses of the Order of Christ, engraved lines, ribbed dome | The wording of the lines, which cannot be read in the pictures |
| Granite fountain, iron fountain, tall cross, shrine | Shape and size from pictures of 2024 and 2026 | The picture in the shrine, which is replaced by a plain cross over flames |
| Playground | Doll to climb in, 7.1 m high, whose skirt is a heart: four heart-shaped openings with scalloped frames, two tube slides with their course and posts, small open slide; swings, spring toys, low white wall | What is painted on the doll and her face, which are our own; the floors inside |
| Bronze couple | Place, size, dress and pose, white slab and bench, from pictures of 2024 and 2026 | The figures themselves, which are our own |
| Handkerchief memorial | Place, size and the idea of the handkerchief | Its embroidery |
| New parish church | Front with tiles in navy frames, stone portal and triple window; tower with clock stage, gabled belfry and octagonal spire, 31.8 m with the cross; nave with round windows, gabled chapels, lantern; terrace with both stairs, walls, ramp, lawns, lamps and saint | The rear; how far the front stands from the map outline, about 2 m |
| Praça do Município | Platform, granite slabs with their gutters and gratings, the labyrinth of hedges with its heart of wire, beds bush by bush, low walls, benches, ginkgos, lamps with geraniums, light portals, flagpoles, letters of the town's name, tower of petunias, two steel palms, three stairs to the car park, the way down for cars with its shelter, stairs and garden, signs; most of it to about 10 cm | Exact species of the plants; the embroidery on the letters, which is our own |
| Building with the bank, Praça do Município | The front on the square, the corner with its teeth and the side, from five places in June 2026 to about 10 cm: piers of grey granite, two parapets of granite slabs, red bay window, pergola, attic under an edge of raw concrete; shops, awnings and boards, with trades in plain letters | What stands behind the glass; the back, known only from the air |
| Thirteen houses on the west side of Praça da República | Every opening, frame, balcony, railing, gutter, step, awning and lantern, measured on street pictures of May 2024 to about 10 cm: the pharmacy in blue and white tiles, the flats with the bank, the white and the red house, the front of wooden slats, the houses with rough-cast and orange tiles, the flats with red balconies, the shops and the supermarket, the flats at the corner; the glass room of the restaurant and the deck of the pastry shop | What stands behind the glass; the backs |
| Eleven houses on the east side of Praça da República | Every opening, frame, balcony, railing, sign and awning, measured on street pictures of June 2022 and June 2024 to about 10 cm: the two jewellers, the bookshop with the granite stair beside it, the bank, the residence of the Misericórdia, the pastry shop with the awning round its corner, the white corner block with its glass balconies, the tavern of big granite blocks, the optician, the flats behind it; the kept front of Edifício Gomes | What stands behind the glass; most backs; the new storeys of Edifício Gomes, known only from the picture of its builder and from the air |
| Fifteen houses on the east side of Praça 5 de Outubro | Every opening, frame, balcony, railing, sign and awning, measured on street pictures of June 2022 and June 2026 to about 10 cm, from the white corner house to the one with the metal letters and its side in Beco da Oliveira, among them the pink house with the dark attic, the ochre one, the pharmacy, the restored house in green tiles, the house whose plaster falls off, the granite house beside the stair, the bazaar and the house in dotted tiles with its arches; the stair and the porch at its top; phone box, signs, ticket machines, containers | What stands behind the glass; the backs, which are known only from the air |
| Block on Rua 24 de Outubro opposite the town hall | All four sides, measured on street pictures of May 2024 and June 2026 to about 10 cm: the building with glazed bricks and small tiles at the eastern corner, the three white houses with their long balconies, the recesses between them, the end walls, the backs with their balconies, doors and gates; the tiled roof and the flat lids over the stairs; the street before it with bays, beds, crossing, café tables, lamps and the stair to the basement | What stands behind the glass; the yard behind, seen only in part |
| More than 70 buildings of the quarter east of the centre | Every opening, frame, balcony, railing, roof edge and gate that the pictures show, measured on street pictures of May 2024 to about 30 cm: the flats and terraces of Rua Fausto Feio and Rua António Augusto Costa, the ochre building on the bend of the avenue, the health centre and the parish council, the rows of brick houses, the houses of Cachada and Cagide, the terrace and the villas of Rua Prof. José Bento de Morais Soares; poles, lamps, garden walls and gates | Rear sides, and what hedges and trees hide; the lettering behind glass |
| Plane avenue | Two rows of old plane trees on grass verges, carriageway of setts 8.2 m wide, crossings of red and light cubes, promenade of slabs, hedges, lamps, benches | Shape of each single tree |
| Old church of São Paio | Front of big irregular blocks under a gable edged with round tiles, green panelled door, window with a flat arch, tower with corner piers, belfry with its bell and yoke, stone spire with a weathercock, low chancel, sacristy; the terrace with its wall, lamps and setts; from pictures of May 2024 taken from two places in the lane | The sides that no picture shows; the inside |
| House of Knowledge | Long skin of dark green glass, zinc band that rises towards the east, vines on wires, doors, courtyard with its tree, from two pictures of May 2024 and the aerial photo | The rear; what stands behind the glass |
| Fire station | Four parts, measured on thirty pictures of May 2024 taken from fourteen places: old hall with seven gates between fins of concrete, keyhole windows and a heavy edge with seven arches; white and ochre block with the entrance, its balcony and the letters; training tower with its open stair; new hall with a skin of red, orange and wine-coloured panels. Backs from the aerial photo | The crest on the balcony, which is left as a plain ring; what stands behind the gates |
| Two buildings opposite the hospital | From pictures of June 2026 taken from seven places, whose positions were corrected with the paint on the road: the white one with its leaning end wall, three boxes of dark metal, storeys that turn away from each other, canopy on one column and slate stair tower; the arcade with eight bays of dark glass that step back one after the other between black posts | The backs, of which only the aerial photo shows something; what the shops sell |
| Hospital | Four blocks with heights of their own, worked out from pictures taken on three sides; the white fins before the upper windows, the canopy on the east side and the forecourt | The inner sides |
| Bus station | Three volumes of raw concrete, the letters on the wall, the long canopy on round columns, the bays; from two pictures and the aerial photo | The inside; the side towards the fairground |
| Fairground | The pattern of light cubes, the stone house with its yard, the masts and the rows of cars, from the aerial photo and pictures of 2024 | The stalls of the fair, which are not there |
| Steel blades by the secondary school | Place, height, rusted steel, the idea of tall blades that hold pierced shapes | The shapes themselves, which are our own |
| Sanctuary of Alívio | Front between two towers with their clocks, bells and spires, portal, rose window and lancets, gable with its shield and statue; nave with buttresses and pinnacles, transept, white octagonal lantern, low wings with their doors; every dressed stone of the front laid by itself; the chapel with its bell tower; yard with balustrade, obelisks and three stairs; see [above](#the-sanctuary-of-alívio) | The rear of the wings in part; the exact shape of the carved shield; the images of Our Lady, which are our own |
| Church of Barbudo | White with granite, tower towards the rear with a bulb-shaped top | Height, sides |

The descriptions come from the municipality's website, cm-vilaverde.pt, and from visitors on Google Maps.

Works of living or recent artists are stand-ins on purpose, not copies: the handkerchief memorial by Maciel Cardeira on Praça do
Município, the bronze couple beside it, the relief on the courthouse, the statue of Professor Machado Vilela, the doll in the
playground with her paintings, the woven steel fountain of the roundabout, the fireman, the steel blades at the roundabout by the
secondary school (*Tradição em Movimento* by João Sotero) and the picture in the shrine. The war memorial of 1931 follows the
original; its architect, Ernesto Korrodi, died in 1944.

## Stories of the places

`data/stories.json` holds the thirty-nine places with a marker, the most important first, each with its events in English and in
Portuguese. `at` is where the marker stands, in metres east and north of the library, `up` its height, and `view` the place and
the target of the camera. To add a place, copy an entry, here and in `web/pages/places.json`. Only what a source says is told; where sources disagree or say nothing,
the text says so.

| Place | Sources |
|---|---|
| Library | Azevedo 1958; [Library](https://www.cm-vilaverde.pt/living/biblioteca-municipal/historia/?lang=en); [Machado Vilela](https://www.cm-vilaverde.pt/living/biblioteca-municipal/sobre-o-patrono/?lang=en); the newspaper of 1886 from [AquaLibri](http://hdl.handle.net/20.500.12940/13262) |
| Town square | Azevedo 1958; [Municipality](https://www.cm-vilaverde.pt/visitar/cultura/historia/?lang=en); Library; [RTP/Lusa, 7 May 2005](https://www.rtp.pt/noticias/cultura/sete-escultores-fazem-pecas-ao-ar-livre-para-implantar-no-concelho-de-vila-verde_n153671); the name of Rua 24 de Outubro on OpenStreetMap |
| New parish church | Azevedo 1958 |
| Old church | Azevedo 1958; [municipality](https://www.cm-vilaverde.pt/locais/igreja-velha-igreja-de-sao-paio), which dates it to the 18th century; the list of heritage in annex V of a plan of the Comunidade Intermunicipal do Cávado (cimcavado.pt), which tells of a rebuilding in the 16th |
| Sanctuary of Alívio | [Wikipedia](https://pt.wikipedia.org/wiki/Nossa_Senhora_do_Al%C3%ADvio) (1790, 18 August 1794, 7 September 1798) and [Vila Verde](https://pt.wikipedia.org/wiki/Vila_Verde) (24 April 1846); [All About Braga, 2 August 2022](https://allaboutbraga.wordpress.com/2022/08/02/santuario-de-nossa-senhora-do-alivio/); [Portugal Num Mapa](https://www.portugalnummapa.com/santuario-do-alivio/) (the first chapel still stands behind the church; the building was finished late in the 20th century); [SIPA 21743](http://www.monumentos.gov.pt/Site/APP_PagesUser/SIPA.aspx?id=21743) (the offering of 1818, the first stone); [Press Minho](https://www.pressminho.pt/jiboias-crocodilos-mocas-e-vestidos-de-noiva-nos-caminhos-da-fe/) on the snake skins; [Música Portuguesa](https://www.musica-portuguesa.com/oh-senhora-do-alivio-daniel-cristo-musica-tradicional/) (front, towers and nave done by about 1930); the council's page on the pilgrimages. An information panel at the place says that building began in 1813, against all the others; the story leaves that out |
| Chapel of Santo António | [Wikipedia](https://en.wikipedia.org/wiki/Vila_Verde); [Chapel](https://www.cm-vilaverde.pt/locais/capela-de-santo-antonio/?lang=en); Azevedo 1958; *O Vilaverdense*, 22 November 1964 |
| War memorial | Azevedo 1958; what the street pictures show |
| Praça da República | Azevedo 1958; the names of both squares from OpenStreetMap; the planes were counted on street pictures of 2024 and on the aerial photo |
| Praça 5 de Outubro | Azevedo 1958, which gives both 28 May and 28 December 1941. That the tall cross is the Cross of Independence of the book follows from the [municipality's list of what to see in the parish](https://www.cm-vilaverde.pt/locais/vila-verde/). The celebrations of 1940 after a page about the like cross of Mesão Frio |
| Granite manor | What street pictures of June 2026 show; no source with its name or age was found |
| House of Knowledge | [Municipality: concept](https://www.cm-vilaverde.pt/living/conhecimento/conceito/?lang=en) and [origin](https://www.cm-vilaverde.pt/living/conhecimento/?lang=en); street pictures of 2024 |
| Chapel of Senhor do Ribeiro | The names of the street and of the brook from OpenStreetMap; street pictures of 2024; no source on its age was found |
| Tradição em Movimento | [RTP/Lusa, 7 May 2005](https://www.rtp.pt/noticias/cultura/sete-escultores-fazem-pecas-ao-ar-livre-para-implantar-no-concelho-de-vila-verde_n153671); street pictures of 2024 |
| Abbot of Priscos | [Municipality](https://www.cm-vilaverde.pt/?p=22792) (born and buried in Turiz, died at Casa do Reguengo); [Interpretive centre of Priscos](https://centrointerpretativopriscos.com/o-abade-cozinheiro/) (baptism on 2 April 1834 and first mass on 27 January 1861 in the church of Turiz); the avenue with his name from OpenStreetMap. His marker stands before that church |
| Vilaverdense FC | Azevedo 1958 (founded on 18 January, office with the firemen); [Sofascore](https://www.sofascore.com/en-us/football/team/lank-fc-vilaverdense/81835) (25 January); [RTP, 22 October 2023](https://www.rtp.pt/noticias/futebol-nacional/lank-vilaverdense-abate-farense_d1523548) on the cup match, played at Campo da Cruz do Reguengo; [zerozero](https://www.zerozero.pt/stadium.php?id=949) on the ground, which opened in 2005; the words at its entrance from street pictures of 2024; its place from OpenStreetMap |
| Sweetheart handkerchiefs | [Mostra de Vila Verde](https://fbb.pt); [Council of Europe](https://www.coe.int/en/web/interculturalcities/vila-verde); [Government of Portugal](https://portugal.gov.pt/pt/gc25/comunicacao/noticias/lencos-de-namorados-do-minho-recebem-protecao-de-indicacao-geografica-na-ue) |
| Granite fountain | *O Vilaverdense*, 4 April 1971. It tells of the fountain of 1865 and where it was to go; that the one in the park is the same is likely but not stated |
| Fairground | Its present name from OpenStreetMap; Azevedo 1958; [municipality](https://www.cm-vilaverde.pt/visitar/cultura/patrimonio-imaterial/festas-romarias-e-feiras/feiras/) (in turn with Pico de Regalados); [Infopédia](https://www.infopedia.pt/$vila-verde); the programme of the harvest festival of 2024 on cm-vilaverde.pt |
| Court | [SIPA 16392](http://www.monumentos.gov.pt/Site/APP_PagesUser/SIPA.aspx?id=16392) |
| Music academy | The arms on its front: [municipality](https://www.cm-vilaverde.pt/visitar/cultura/heraldica/) and a street picture of 2024; [SIPA 11872](http://www.monumentos.gov.pt/Site/APP_PagesUser/SIPA.aspx?id=11872); [Music academy](https://acmvv.pt/wp-content/uploads/2022/01/PROJETO-EDUCATIVO-2020-2023-Atualizado-19.01.2022.pdf) |
| Hospital | *O Vilaverdense*, [27 May 1956](https://aqualibri.cimcavado.pt/bitstream/20.500.12940/7702/1/O%20Vilaverdense_0006_1956-05-27.pdf) and [7 January 1962](https://aqualibri.cimcavado.pt/bitstream/20.500.12940/8764/1/O%20Vilaverdense_0147_1962-01-07.pdf) |
| Adega Cultural | [Municipality, 9 August 2018](https://cm-vilaverde-pro.skillmind.pt/lancamento-da-1-a-pedra-da-adega-cultural-de-vila-verde-adega-convertida-em-moderno-centro-de-artes-e-espetaculos/) and [7 June 2023](https://www.cm-vilaverde.pt/concluidos-trabalhos-de-reabilitacao-do-edificio-da-adega-cultural-de-vila-verde/) |
| Espaço Jovem, the former primary school | Street pictures of October 2010 (walls of granite blocks, the fence); [municipality, 4 February 2020](https://www.cm-vilaverde.pt/camara-municipal-avanca-com-a-requalificacao-do-edificio-da-antiga-escola-primaria-de-vila-verde/) and [January 2021](https://www.cm-vilaverde.pt/ministra-da-coesao-territorial-lancou-a-1a-pedra-do-centro-de-promocao-da-gastronomia-e-ciencias-gastronomicas-de-vila-verde/); [ArchDaily, 2022](https://www.archdaily.com/pt/984963/centro-de-promocao-gastronomica-e-ciencias-gastronomicas-de-vila-verde-luis-peixoto); [Semanário VOX, 26 October 2026](https://semanariovox.org/2026/10/26/vila-verde-ocupa-centro-de-ciencias-gastronomicas-com-espaco-jovem/). No source was found for the year in which the school was built |
| GNR station | [Municipality, 22 September 2016](https://www.cm-vilaverde.pt/novo-quartel-da-gnr-de-vila-verde-em-fase-de-conclusao-num-investimento-superior-a-1me/); [O Minho, 26 August 2017](https://ominho.pt/antonio-vilela-entrega-chaves-do-novo-quartel-gnr-vila-verde/); [O Vilaverdense, 18 June 2018](https://ovilaverdense.pt/ministro-da-administracao-interna-inaugura-novo-quartel-da-gnr-de-vila-verde/); street pictures of 2024 |
| Fire station | Azevedo 1958; the statue from the [municipality's list](https://www.cm-vilaverde.pt/locais/vila-verde/) and street pictures of 2024 |
| Aliança Artesanal | [AquaLibri 13071](http://hdl.handle.net/20.500.12940/13071) (the sampler of 1944, the founding in 1988); [municipality](https://www.cm-vilaverde.pt/locais/centro-de-dinamizacao-artesanal-alianca-artesanal/), page of 18 September 2026; [marketplace of Vila Verde](https://marketplace.vilaverde.pt/listagem/ponto-espaco-namorar-portugal/) (2015); street pictures of 2026 |
| Professor Machado Vilela | [Library](https://www.cm-vilaverde.pt/viver/biblioteca-municipal/sobre-o-patrono/); [marketplace of Vila Verde](https://marketplace.vilaverde.pt/listagem/ponto-estatua-machado-vilela/) (the farm, the group that founded the Misericórdia, the handkerchiefs) |
| Parla! | [RTP/Lusa, 7 May 2005](https://www.rtp.pt/noticias/cultura/sete-escultores-fazem-pecas-ao-ar-livre-para-implantar-no-concelho-de-vila-verde_n153671); [marketplace of Vila Verde](https://marketplace.vilaverde.pt/listagem/ponto-parla-arte-silencio/) (the twin towns too). The stones in the model are a design of our own |
| The name Vila Verde | Azevedo 1958 (the deed of 1089, the inquiries of 1258); *A Folha de Villa Verde*, [no. 54 of 11 July 1886](http://hdl.handle.net/20.500.12940/13262), which reprints the page of *O Minho Pittoresco* |
| Casa Gomes | *O Vilaverdense*, 15 September 2026; [Construções Vilaverdense](https://construcoes-vilaverdense.com/imovel/edificio-gomes/) |
| Paço de Alvim | Wikipedia in Portuguese: [Vila Verde](https://pt.wikipedia.org/wiki/Vila_Verde), which quotes Pinho Leal, *Portugal Antigo e Moderno*, vol. 11 (1886), and [Leonor de Alvim](https://pt.wikipedia.org/wiki/Leonor_de_Alvim); the names of the streets from OpenStreetMap. The marker stands beside the street of that name |
| Rua de Fáfias, Conde do Casal | Wikipedia in Portuguese: [Vila Verde](https://pt.wikipedia.org/wiki/Vila_Verde) |
| Ao Autarca | The [municipality's list of what to see in the parish](https://www.cm-vilaverde.pt/locais/vila-verde/) |
| Castro de Barbudo, Santa Engrácia | The municipality's [list of archaeological places](https://www.cm-vilaverde.pt/visitar/cultura/patrimonio-material/arqueologico/) and [legends](https://www.cm-vilaverde.pt/visitar/cultura/patrimonio-imaterial/lendas-e-tradicoes/lendas/), retold in short; the chapel from a street picture of 2024 |
| River Homem | The municipality's [legends](https://www.cm-vilaverde.pt/visitar/cultura/patrimonio-imaterial/lendas-e-tradicoes/lendas/), retold in short; the river beach from OpenStreetMap |
| House of Toys | Correio do Minho, [19](https://correiodominho.pt/noticias/vila-verde-inaugurou-casa-do-brinquedo-e-da-brincadeira/89375) and [20 September 2015](https://correiodominho.pt/noticias/vila-verde-casa-do-brinquedo-e-da-brincadeira-da-vida-a-antiga-escola-primaria/89377); [O Vilaverdense, 22 October 2022](https://ovilaverdense.pt/casa-da-brincadeira-e-porta-de-entrada-para-uma-viagem-ao-mundo-encantado-dos-brinquedos/); [Diário do Minho, 3 July 2025](https://www.diariodominho.pt/opiniao/2025-07-03-casa-do-brinquedo-e-da-brincadeira-em-vila-verde-686559780f366); [Portuguese network of UNESCO clubs](https://www.rpcu.pt/clubes-unesco/clube-para-a-unesco-do-brinquedo-e-da-brincadeira/); [Brincar na Cidade Educadora](https://brincarnacidadeeducadora.pt/projetos/casa-do-brinquedo-e-da-brincadeira-centro-unesco-para-a-defesa-do-patrimnio/); the founder's [thesis of 2011](https://hdl.handle.net/1822/13904) at the University of Minho; [Municipality](https://www.cm-vilaverde.pt/locais/casa-do-brinquedo-e-da-brincadeira/), page of 1 October 2026 |
| Old gateway | Street pictures of June 2022 and 2026; it is missing on the [municipality's list of what to see in the parish](https://www.cm-vilaverde.pt/locais/vila-verde/) and on the [list of the parish council](https://www.freguesiavilaverdeebarbudo.pt/index.php/about/assembleia), both read on 1 January 2027; no source on its age or its house was found |

*O Vilaverdense* is the town's paper; its old issues are in the digital library of the Cávado, that of 1964 under the number
20.500.12940/11890 and that of 1971 under 20.500.12940/11571. SIPA is the heritage register of the Portuguese state.

`tools/places.py` makes a page of its own out of each story, in both languages, for [vilaverde3d.com](https://vilaverde3d.com/places/), and a
[list of all dates](https://vilaverde3d.com/history/). `web/pages/places.json` gives it the full names of the places and of the sources.

That list begins with the history told in one piece, from `web/pages/tale.json`: Correia de Azevedo's monograph of 1958, the article on
[Vila Verde](https://pt.wikipedia.org/wiki/Vila_Verde) in the Portuguese Wikipedia for what came before the first deed, the census of 2021 and the
number of parishes, and the [plan of the municipality](https://www.cm-vilaverde.pt/vila-verde-contas-certas-geram-mais-9-milhoes-e-para-investir/)
of 20 November 2026 for what is to come. The drawing beside it, `web/pages/vila-verde-1887.jpg`, is an
[engraving of Vila Verde](https://commons.wikimedia.org/wiki/File:Gravura_de_Vila_Verde_1887.png) after João de Almeida, from *O Minho Pittoresco*,
1887, and in the public domain.

### Photos of the inside

The cards of three places show photos of the inside, which `photos` in `data/stories.json` names, with what is on them and by whom they are. They lie in
`data/photos/`, 900 by 540 pixels and about 100 KB each. In a browser a photo is fetched only once somebody opens the card, so they cost nothing before.
All nine are by [Joseolgon](https://commons.wikimedia.org/wiki/User:Joseolgon) on Wikimedia Commons, under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), cut to the shape of the card and made smaller; the card names the author and the licence.

| File | What it shows | Photo | Taken |
|---|---|---|---|
| `alivio-nave.jpg` | Sanctuary of Alívio, the nave | [Igreja do Alívio (1)](https://commons.wikimedia.org/wiki/File:Igreja_do_Al%C3%ADvio_%281%29.jpg) | 2 March 2025 |
| `alivio-altar.jpg` | The chancel | [Igreja do Alívio (3)](https://commons.wikimedia.org/wiki/File:Igreja_do_Al%C3%ADvio_%283%29.jpg) | 2 March 2025 |
| `alivio-dome.jpg` | The dome | [Igreja do Alívio (4)](https://commons.wikimedia.org/wiki/File:Igreja_do_Al%C3%ADvio_%284%29.jpg) | 2 March 2025 |
| `alivio-window.jpg` | A round window | [Igreja do Alívio (6)](https://commons.wikimedia.org/wiki/File:Igreja_do_Al%C3%ADvio_%286%29.jpg) | 2 March 2025 |
| `igreja-altar.jpg` | New parish church, the high altar | [Igreja de Vila Verde (1)](https://commons.wikimedia.org/wiki/File:Igreja_de_Vila_Verde_%281%29.jpg) | 31 March 2024 |
| `igreja-nave.jpg` | The nave | [Igreja de Vila Verde (3)](https://commons.wikimedia.org/wiki/File:Igreja_de_Vila_Verde_%283%29.jpg) | 31 March 2024 |
| `igreja-font.jpg` | The font | [Igreja de Vila Verde (5)](https://commons.wikimedia.org/wiki/File:Igreja_de_Vila_Verde_%285%29.jpg) | 31 March 2024 |
| `capela-nave.jpg` | Chapel of Santo António, the nave | [Capela de Santo António Vila Verde (2)](https://commons.wikimedia.org/wiki/File:Capela_de_Santo_Ant%C3%B3nio_Vila_Verde_%282%29.jpg) | 13 October 2024 |
| `capela-altar.jpg` | The altarpiece | [Capela de Santo António Vila Verde (4)](https://commons.wikimedia.org/wiki/File:Capela_de_Santo_Ant%C3%B3nio_Vila_Verde_%284%29.jpg) | 13 October 2024 |

## History on the start screen

`data/history.json` holds the facts that the start screen shows while the town loads, each in English and in Portuguese. Both
versions of the program read that file. To add a fact, copy an entry, keep it to one or two short sentences so that it can be
read in a few seconds, and note its source below.

| Year | What the source says | Source |
|---|---|---|
| 1089 | A deed of sale places the village below the hill of Barbudo, with its waters running to the Homem. The author identifies it with the present town. | Azevedo 1958 |
| 1258 | The royal inquiries: *Sancti Pelagii de Vila Verde* is a couto and pays no dues to the king. | Azevedo 1958 |
| 1706 | 68 households and a fair on the 13th of each month, after Father Carvalho da Costa. | Azevedo 1958 |
| 13 June | Municipal holiday; feast of Santo António; baroque chapel in the centre of the town. | [Wikipedia](https://en.wikipedia.org/wiki/Vila_Verde), [Chapel](https://www.cm-vilaverde.pt/locais/capela-de-santo-antonio/?lang=en), Azevedo 1958 |
| 1834–1930 | Manuel Joaquim Machado Rebelo, born in Turiz on 29 March 1834, died in the parish of São Paio de Vila Verde. | [Abbot of Priscos](https://www.cm-vilaverde.pt/?p=22792), [Wikipedia](https://en.wikipedia.org/wiki/Manuel_Joaquim_Machado_Rebelo) |
| 1855 | Decree of 24 October; first session of the council on 5 December. | Azevedo 1958, [Municipality](https://www.cm-vilaverde.pt/visitar/cultura/historia/?lang=en) |
| 1871 | Álvaro da Costa Machado Vilela, born in Barbudo on 20 August 1871, judge at the Mixed Courts of Egypt from 1922 to 1938. | [Machado Vilela](https://www.cm-vilaverde.pt/living/biblioteca-municipal/sobre-o-patrono/?lang=en) |
| 1876–1887 | The council approved the building of the town hall on 16 March 1876; the work stood still for a time; it was finished in 1887. | Azevedo 1958, [Library](https://www.cm-vilaverde.pt/living/biblioteca-municipal/historia/?lang=en) |
| 1885 | On 12 February the council asked the government for a telephone or telegraph line. | Azevedo 1958 |
| 1908 | Work on the new church began on 9 March 1908 on the fairground; worship was allowed from 7 December 1913. | Azevedo 1958 |
| 1915 | The volunteer fire brigade was created on 15 August. | Azevedo 1958 |
| 1931 | The war memorial, a project of Ernesto Korrodi, was inaugurated on 15 November. | Azevedo 1958 |
| 1953 | Vilaverdense Futebol Clube, founded in January: on the 18th after the book, on the 25th after the others, so the start screen names only the month. | Azevedo 1958, [Wikipedia](https://en.wikipedia.org/wiki/Vilaverdense_F.C.), [Sofascore](https://www.sofascore.com/en-us/football/team/lank-fc-vilaverdense/81835) |
| 1957 | Restoration of the old church, with the discovery of the frescoes. | Azevedo 1958 |
| 1985–1986 | The council left the old town hall in 1985; the library opened there in April 1986. | [Library](https://www.cm-vilaverde.pt/living/biblioteca-municipal/historia/?lang=en) |
| 2026 | *Lenços de Namorados do Minho*, protected geographical indication in the European Union from 26 May 2026. | [Government of Portugal](https://portugal.gov.pt/pt/gc25/comunicacao/noticias/lencos-de-namorados-do-minho-recebem-protecao-de-indicacao-geografica-na-ue) |

Azevedo 1958 is Correia de Azevedo, *Monografia do Concelho de Vila Verde*, May 1958, in the
[digital library of the Cávado](https://aqualibri.cimcavado.pt/bitstream/20.500.12940/7203/1/Monografia%20do%20Concelho%20de%20Vila%20Verde.pdf).
Several facts rest on this book alone. The sources disagree on when the chapel of Santo António was built, so the start screen
gives no year for it.

## How houses are estimated without the outlines

This only runs when `data/buildings.geojson` is missing.

1. Shops, cafés and offices that are on the map as points get a building around them, since one must be there.
2. The program walks along both sides of each street. Near the centre it builds continuous fronts, with shops below and
   flats above. Farther out it places houses in gardens, and fewer of them the farther they are from a hamlet.
3. A house is only placed where there is free ground: never on a street, a stream, a mapped area or another building.

The result is the same each time the program runs. The number of houses is plausible, but none of them should be taken as
a real one.
