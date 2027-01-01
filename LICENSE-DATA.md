# Licences of the data

The program and everything else that was made for this repository is under the MIT licence, see [LICENSE](LICENSE). The data it is
built from, and the parts of other projects in it, keep licences of their own. Whoever passes on the model, a version of it, or
pictures and films made with it has to keep the credits of this list.

| Files | Licence | Credit |
|---|---|---|
| `data/vila_verde.osm`, `data/parishes.geojson`, `data/cover_near.png`, `data/cover_far.png` | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) |
| `data/names.txt` | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright); streets compared with the list of the postal service CTT, republished by [Central de Dados](https://github.com/centraldedados/codigos_postais) under the PDDL |
| `data/buildings.geojson` | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | [Overture Maps Foundation](https://overturemaps.org), with data from Microsoft ML Buildings; moved onto their roofs, and roofs and missing houses read from the orthophoto of 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY 4.0 |
| `data/photo.txt` | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | Corrections to points and streets of the map, © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright); the places and the painted lines were measured on the orthophoto of 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY 4.0 |
| `data/landuse.geojson` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Carta de Uso e Ocupação do Solo 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt); cut and simplified |
| `data/traced.geojson` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Joel Azevedo, drawn by eye over the orthophoto of 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY 4.0 |
| `data/ground_near.png`, `data/ground_wide.png` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Joel Azevedo, what covers the ground, worked out by a program from the orthophoto of 2025 in colour and in infrared, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY 4.0 |
| `data/gaps.bin` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Joel Azevedo, worked out from the streets and walls of the model and checked with the orthophoto of 2025 in infrared, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY 4.0 |
| `data/ground.bin` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Digital terrain model of the laser survey (LiDAR) of mainland Portugal, © [Direção-Geral do Território](https://cdd.dgterritorio.gov.pt), read from the tiles of [Mapterhorn](https://mapterhorn.com); put on a coarser grid, lowered by 16 cm |
| `data/heights.csv` | MIT, like the program | Read by eye from public planning documents of the [town council of Vila Verde](https://www.cm-vilaverde.pt) |
| `data/relief_near.asc` | Free to use with this credit | EU-DEM v1.1, produced with funding by the European Union, © European Union, Copernicus Land Monitoring Service, European Environment Agency (EEA) |
| `data/relief_mid.asc`, `data/relief_far.asc` | Public domain | NASA SRTM |
| `data/people.bin`, `data/driver.bin`, `data/textures/folk_*.jpg`, `data/textures/driver_*.jpg` | MIT | [Microsoft Rocketbox Avatar Library](https://github.com/microsoft/Microsoft-Rocketbox), © 2020 Microsoft, notice below; the figures simplified, their pictures laid out anew, the movements kept for 26 bones; the arms of the driver cut out of one of them and refined |
| `data/textures/`, all others | [CC0](https://creativecommons.org/publicdomain/zero/1.0/); bark and twigs MIT | [ambientCG](https://ambientcg.com); bark and twigs from [ez-tree](https://github.com/dgreenheck/ez-tree), notice below |
| `data/start.txt` | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | The map in it: © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The words follow [Playwrite Portugal](https://github.com/TypeTogether/Playwrite) by TypeTogether, SIL Open Font License 1.1; the letters themselves are not in the file |
| `data/figures.bin` | MIT, like the program | The bodies come from [MakeHuman](https://github.com/makehumancommunity/makehuman), CC0 |
| `data/fonts/`, `data/linen/` | SIL Open Font License 1.1 | Inter, and subsets of Playfair Display and of Lora under names of their own; the licences lie beside them |
| `data/fonts/signs/` | SIL Open Font License 1.1 | The letters of the shop signs: subsets of Montserrat, Barlow Condensed, Oswald, Playfair Display, Josefin Sans, Quicksand, Lobster Two and Dancing Script under names of their own; the licence with the notices of all eight lies beside them |
| `data/photos/` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Nine photos of the inside of three churches by [Joseolgon](https://commons.wikimedia.org/wiki/User:Joseolgon), from Wikimedia Commons: Igreja do Alívio (1), (3), (4) and (6), Igreja de Vila Verde (1), (3) and (5), Capela de Santo António Vila Verde (2) and (4); cut to 5:3 and made smaller. Links in [docs/DATA.md](docs/DATA.md#photos-of-the-inside) |
| `web/pages/vila-verde-1887.jpg` | Public domain | Vila Verde in 1887, engraving after João de Almeida in José Augusto Vieira, *O Minho Pittoresco*, from [Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Gravura_de_Vila_Verde_1887.png) |
| `third_party/` | Boost, ISC, MIT and public domain | Clipper2, Earcut, stb, glad; the licences lie beside them |

The tone curve in `src/shaders_post.h` is AgX by Troy Sobotka, in the short form published by Benjamin Wrensch, MIT licence.

## ez-tree

MIT License

Copyright (c) 2024 Daniel Greenheck

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Microsoft Rocketbox Avatar Library

MIT License

Copyright (c) 2020 Microsoft

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
