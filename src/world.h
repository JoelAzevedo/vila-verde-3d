// The town: everything the generator derives from the map and hands to the renderer.
#pragma once
#include <map>

#include "cars.h"
#include "footprints.h"
#include "geojson.h"
#include "solid.h"
#include "terrain.h"

namespace vv {

constexpr float CH = 128;                             // the town is drawn in chunks of 128 m,
constexpr int NCH = sideways(MODEL_RADIUS + 60, CH);  // so many on each side
constexpr float CH0 = -NCH * CH / 2;
constexpr float OUTLINE_DX = 1.3f;  // mapped building outlines are moved this far east, see parseBuildings

enum class RC : uint8_t {
    Primary,
    Secondary,
    Tertiary,
    Residential,
    Unclassified,
    Living,
    Service,
    Track,
    Cycle,
    Foot,
    Path
};
enum class Surf : uint8_t { Asphalt, Sett, Paver, Dirt };
inline bool drivable(RC c) { return c <= RC::Service; }

struct RoadVert {
    vec2 p;
    float h = 0, h0 = 0;
    int deg = 0;
    float maxHw = 0;
    bool bridge = false;
};
struct Road {
    int64_t id = 0;
    RC cls = RC::Residential;
    Surf surf = Surf::Asphalt;
    std::vector<int> v;
    vec2 lo, hi;  // the box round it
    std::string name, ref;
    std::vector<std::pair<float, std::string>> later;  // from that many metres on the street has another name
    const std::string& nameAt(float s) const {
        const std::string* n = &name;
        for (auto& k : later)
            if (s >= k.first) n = &k.second;
        return *n;
    }
    float hw = 3, walk = 0, len = 0;  // usual half width, pavement on each side, length
    std::vector<float> w;             // half width at each vertex, less where a building stands close
    struct Bay {
        float side, depth, from, to;  // 1 left, -1 right; metres, the last two along the street
        float lean = 0;               // slanting bays: metres along the street for each metre away from it
        float each = 0;               // from one bay to the next, where it was measured
        bool tar = false;             // asphalt with painted lines instead of setts and pale stones
        float step() const { return each > 0 ? each : depth < 3 ? 5.6f : 2.45f * std::sqrt(1 + lean * lean); }
    };
    std::vector<Bay> bays;  // parking between the carriageway and the pavement
    bool across = false;    // setts laid straight across the street, not in a herringbone
    bool posts = true;      // lamp posts at the kerb, where none is drawn by hand
    bool solid = false;     // the line along its middle has no gaps
    int lanes = 0;
    bool oneway = false, bridge = false, roundabout = false, urban = false, closed = false;
};
struct Lane {  // a straight stretch of a street: paving follows it
    Ring l;
    vec2 lo, hi;
    float angle = 0, half = 0, reach = 0;
    bool across = false;
};
struct Stream {
    std::vector<vec2> p;
    std::vector<float> h;
    float width = 3;
    bool river = false, culvert = false;
    std::string name;
};

enum class AK : uint8_t {
    Parking,
    Pitch,
    Pool,
    PoolComplex,
    Garden,
    Park,
    Playground,
    Grass,
    Cemetery,
    School,
    Civic,
    Platform,
    Square,
    Water,
    Beach,
    Stadium,
    Retail,
    Wood,
    Scrub,
    Meadow,
    Tank,
    Town,
    Forecourt
};
struct Area {
    AK kind;
    Poly p;
    int64_t id = 0;
    std::string name;
    Tags tags;
    vec2 c;
    float area = 0;
    Surf surf = Surf::Asphalt;  // car parks
};

enum class BK : uint8_t {
    House,
    Row,
    Apartment,
    Market,
    Industrial,
    Public,
    School,
    Hall,
    Church,
    Canopy,
    Ruin,
    Substation,
    Shed,
    Frame,       // under construction
    Greenhouse,  // plastic tunnel
    Stand,       // covered seating beside a sports ground
    Landmark
};
enum class RK : uint8_t { Hip, Gable, Flat, None };
enum : uint16_t {
    BF_SHOPS = 1,
    BF_STONE = 2,
    BF_TILED = 4,
    BF_BALCONY = 8,
    BF_OLD = 16,
    BF_GARAGE = 32,
    BF_CHIMNEY = 64,
    BF_QUOINS = 128,
    BF_MODERN = 256,
    BF_WING = 512,
    BF_NOWINDOWS = 1024,
    BF_SHEET = 2048,  // roof of metal sheets
    BF_GLASS = 4096   // glazed fronts
};
// What a wall is faced with, and the kinds of balcony.
enum class Skin : uint8_t { Plaster, Granite, Azulejo, Tiles, Brick, Bands, Mosaic, Panels, Concrete, Metal, Wood };
enum class Balcony : uint8_t { None, Iron, Slab, Box, Round, Glass };
struct Building {
    Ring fp;
    BK kind = BK::House;
    RK roof = RK::Hip;
    int levels = 2;
    float levelH = 2.9f, base = 0, zmin = 0, pitch = .47f;
    uint64_t seed = 0;
    bool real = true;
    int64_t id = 0;
    std::string name;
    int front = 0;
    Color wall, trim, roofCol, shutter, door;
    uint16_t flags = 0;
    vec2 c;
    float rad = 0;
    int chunk = 0;
    int landmark = 0;
    bool traced = false, wallSet = false, roofSet = false;  // from traced.geojson; colours that must stay
    bool seen = false;  // its front is known from the street; else only the outline and the roof, from the air
    Skin skin = Skin::Plaster, groundSkin = Skin::Plaster;
    Balcony balcony = Balcony::None;
    Color ground, accent;                       // walls of the ground floor; bands, panels and balcony fronts
    bool frontSet = false;                      // skin, balconies and accent come from the traced file
    struct RoofBox {
        Ring r;
        Color c;
        float h = 0;        // 0: a room with a roof of its own; else a machine so many metres high
        bool dome = false;  // a skylight of clear plastic
    };
    std::vector<RoofBox> boxes;                 // rooms and plant on top of the roof
    std::vector<Ring> solar;                    // fields of solar panels on the roof
    std::vector<Ring> pools;                    // on a roof terrace
    struct Screen {
        std::vector<vec2> line;
        float h;
        Color c;
    };
    std::vector<Screen> screens;               // walls that part the terraces on a roof
    std::map<std::string, std::string> notes;  // the surveyed front, see front.h
    float eave() const { return base + levels * levelH; }
};
struct Lot {
    Ring r;
    vec2 o, t, n;
    float w = 0, d = 0;
    uint64_t seed = 0;
    int building = -1;
    float gate = 0;
    bool urban = true;
    float drive = 0;
};

struct Yard {
    Ring r;
    vec2 c, t, n;
    float w, d;
    bool paved;
};

struct Label {
    std::string text;
    vec3 p;
    int kind = 0;
    float prio = 0;
    float clear = 0;  // as with the markers of the stories
    double drawn = 0;
    const struct Trade* trade = nullptr;  // what a business is
    std::string also = {};                // other words for the search
};  // 0 landmark, 1 place, 2 business, 3 water
struct Sign {  // name of a shop on its front
    std::string text;
    vec3 p, along;  // middle of the board; reading direction
    float width = 3, height = .5f;
    bool board = true;  // on a coloured board, else on the bare wall
};
struct StreetLabel {
    std::string text;
    vec2 p, dir;
    float h = 0;
    float size = 3;
};

enum IT : int {
    I_OAK,
    I_PLANE,
    I_PINE,
    I_EUCALYPT,
    I_OLIVE,
    I_CYPRESS,
    I_PALM,
    I_LIME,    // limes, maples: dense, egg-shaped
    I_ORANGE,  // small round street trees
    I_GINKGO,
    I_AVENUE,     // old plane tree of the avenue
    I_CEDAR,      // large conifers with hanging branches
    I_LINDEN,     // limes that were kept low and grew wide
    I_SAPLING,    // a young plane with a bare stem
    I_PLUM,       // purple-leaved plums, cut into broad low crowns
    I_POLLARD,    // street trees cut back to stumps every year: a thick forked trunk, a few feathery sprays
    I_BIRCH,      // silver birches: a white stem, a light crown of hanging twigs
    I_CRAPE,      // little trees by the kerb: a thin stem, a few long branches, leaves that let the sky through
    I_PINOAK,     // young oaks and sweet gums along a street: a pointed crown that lets the sky through
    I_SILK,       // silk trees: a flat, wide crown of feathered leaves on a few crooked branches
    I_GOLDEN,     // golden arborvitae: yellow sprays round a dark stem
    I_STONEPINE,  // stone pines: a broad dome of needles low over a thick trunk
    I_OLEANDER,   // oleanders: several thin stems, narrow leaves, pink flowers at the ends of the twigs
    I_FRUIT,      // orange and lemon trees and the like in gardens: a short stem, a ragged crown close to the ground
    I_SHRUB,      // the last of them: all before it are drawn from afar as pictures of themselves, bushes are left out
                  // there
    I_TREES,
    I_VINE = I_TREES,
    I_LAMP,
    I_LAMP2,
    I_POLE,
    I_TOWER,
    I_LAMP3,     // slim post with one flat head
    I_POST,      // concrete pole of the low-voltage lines in the streets
    I_POSTLAMP,  // the same with a lamp on an arm
    I_CARS,      // eleven models in the order of cars.h
    I_VAN = I_CARS + CAR_VAN,
    I_COACH = I_CARS + CAR_COACH,
    I_BENCH,
    I_BINS,
    I_BUSSTOP,
    I_HEDGE,
    I_MAST,
    I_TOMB,
    I_ZEBRA,      // sign at a pedestrian crossing
    I_YIELD,      // give way
    I_TERRACE,    // table, chairs and a parasol outside a café
    I_LITTER,     // small bin
    I_GLOBE,      // slim post with a globe of glass, silvered above
    I_ZEBRALAMP,  // dark post at a crossing with a lamp and the sign
    I_COUNT
};
inline bool isCar(IT t) { return t >= I_CARS && t < I_CARS + CAR_TYPES; }
struct Inst {
    vec3 p;
    float s = 1;
    float yaw = 0, tint = 0, a = 0, b = 0;
};  // 32 bytes, fed to the GPU as is
struct Mover : Inst {
    Was was;
};
struct Range {
    uint32_t first = 0, count = 0;
};

struct Chunk {
    bool used = false;
    vec2 lo, hi;    // the square of ground
    vec2 from, to;  // what stands in it may reach over its edge
    float zlo = 1e9f, zhi = -1e9f;
    std::vector<int> buildings, lots, fences;              // the last are numbers of drawn features
    Range terrain, surf, over, always, far, water, glass;  // the last: balustrades one can see through
    // The squares of these, see sliced() in mesh.h, and for phones their thicker triangles in one piece.
    std::vector<Slice> alwaysIn, farIn, surfIn, overIn, landIn;
    Whole alwaysAll, farAll, surfAll;
    std::array<Range, I_COUNT> inst{};
};
struct TerrainVertex {
    vec3 p;
    int8_t nx, ny, nz, pad;
};
struct WireVertex {
    vec3 p;
};

enum Occ : uint8_t {
    OC_ROAD = 1,
    OC_WALK = 2,
    OC_BUILD = 4,
    OC_LOT = 8,
    OC_WATER = 16,
    OC_AREA = 32,
    OC_PATH = 64,
    OC_TREE = 128
};
enum GroundClass : uint8_t {
    G_MEADOW,
    G_LAWN,
    G_DRY,
    G_FOREST,
    G_SOIL,
    G_CROP,
    G_GRAVEL,
    G_PAVED,
    G_VINE,
    G_BANK,
    G_SCRUB,
    G_MAIZE,
    G_STUBBLE,
    G_ORCHARD,
    G_ASPHALT,
    G_SLABS,  // concrete, flags, pale paving
    G_CLASSES
};
inline bool isPaved(int c) { return c == G_PAVED || c == G_ASPHALT || c == G_SLABS; }
// What the aerial photo shows on the ground, a byte for each cell: data/ground_near.png and data/ground_wide.png, see
// docs/DATA.md. The kind is in the low four bits (0: nobody knows), how lush or how pale it is in the next three; the
// highest bit is set where the crown of a tree hides it.
struct SeenGround {
    struct Map {
        int n = 0;
        float cell = 1;
        std::string file;
        std::vector<uint8_t> d;
    };
    std::array<Map, 2> maps;  // of the town, and of everything
    void unpack();
    void forget() {
        for (Map& m : maps) m.d = {};
    }
    uint8_t at(vec2 p) const {
        for (const Map& m : maps) {
            const float half = float(m.n) * m.cell / 2;
            if (m.d.empty() || std::fabs(p.x) >= half || std::fabs(p.y) >= half) continue;
            return m.d[size_t((half - p.y) / m.cell) * size_t(m.n) + size_t((p.x + half) / m.cell)];
        }
        return 0;
    }
};
// Land use from the official map (COS2025), grouped by how it is drawn.
enum LandUse : uint8_t {
    U_NONE,
    U_TOWN,
    U_HOUSES,
    U_SPARSE,
    U_INDUSTRY,
    U_PUBLIC,
    U_BARE,
    U_GREEN,
    U_CROPS,
    U_PASTURE,
    U_VINES,
    U_ORCHARD,
    U_ORCHARD_ROWS,
    U_OLIVES,
    U_GREENHOUSE,
    U_FARMED_TREES,
    U_OAKS,
    U_EUCALYPT,
    U_ACACIA,
    U_MIXED,
    U_PINES,
    U_SCRUB,
    U_WATER
};
struct LandPatch {
    LandUse use;
    Poly p;
    OBB box;
};
struct Field {  // one field, garden or vineyard parcel of a land-use area
    vec2 c, u;
    float hu, hv;
    int patch;
    GroundClass type;
    float r;
};
struct Drawn {  // a feature of data/traced.geojson in map coordinates
    std::string kind;
    const GeoFeature* f;
    Ring r;
    vec2 c;
};

struct Berth;     // of a parked car, see cars.h
struct Crossing {  // a zebra crossing: its middle, the direction of the street and half the width of that
    vec2 p, d;
    float half;
};

struct Stats {
    int seen = 0, aerial = 0, trees = 0;  // buildings whose front is known, and those only seen from the air
    double roadKm = 0, pathKm = 0;
    int crossings = 0, chunks = 0;
    size_t tris = 0, bytes = 0;  // of all that stays on the graphics card
};

class World {
public:
    struct Step {
        const char* name;
        float seconds;  // that it takes on an ordinary computer
        std::function<void()> run;
    };
    bool load(std::string& err);  // read data files
    std::vector<Step> steps();    // generation, split so a loading bar can be drawn between steps
    void packSurfaces();          // of the streets; pack() does it as well, if nobody asked before
    // Adds a part of the close-up geometry of a chunk, which is made on demand: false when there is no such part.
    bool detailPart(int chunk, size_t part, Mesh& out) const;
    mutable std::vector<uint8_t>
        tooMuch;    // houses with more detail than a phone has room for, known from the first time
    struct Thing {  // something that stands there and does not come from `inst`
        enum : uint8_t { KEPT, HOUSE, LOT, FENCE } kind;
        int n;
    };
    std::vector<Thing> thingsIn(vec2 lo, vec2 hi) const;   // all that reach into a box, for solid.h
    const Mesh& plain(const Thing& t, Mesh& own) const;    // the plain shape of one, made in `own` unless it is kept
    // For squares of `side` metres, `n` by `n` of them from `lo` on: no floor there or close beside lies higher.
    std::vector<float> ceilings(vec2 lo, float side, int n) const;
    std::string streetAt(vec2 p) const;
    std::string parishAt(vec2 p) const;
    // Points of the ground that stand out of all that lies round them, with the height of that.
    std::vector<std::pair<vec2, float>> highPoints(float much) const;
    const Building* buildingAt(vec2 p, float within) const;
    Solid solid;                          // what one cannot walk through
    bool sees(vec3 from, vec3 to) const;  // true when no building stands between two points
    float groundAt(vec2 p) const;         // terrain, or bridge deck where there is one
    float platform(vec2 p) const;         // height of the raised square in front of the town hall
    float floorAt(vec2 p) const;          // terrain, or the slabs of that square
    float paveAt(vec2 p) const;           // the same with the pavements and forecourts, a kerb higher than the street
    float footAt(vec2 p) const;           // what one stands on: pavement, step, bridge or ground
    static constexpr float WADE = .55f;   // nobody goes deeper into a river
    float river(vec2 p) const;            // its surface; where there is none, far below everything
    bool deep(vec2 p) const { return river(p) > groundAt(p) + .3f; }  // too deep for a car
    float dry(vec2 p) const { return std::max(land(p), river(p)); }   // the ground, or the water over it
    Mask raised;  // the ground that is paved at the height of a kerb

    static bool in(vec2 p, float margin = 0) { return dot(p, p) < (MODEL_RADIUS - margin) * (MODEL_RADIUS - margin); }
    static bool meets(const Ring& r);  // whether any of it lies inside
    static bool still(const Area& a) { return a.kind == AK::Pool || a.kind == AK::Water; }  // nobody walks on it
    float land(vec2 p) const;          // height of the ground, also beyond the grid
    float bare(vec2 p) const;          // the same before streets, squares and streams were laid
    float levelOf(const Ring& r, float rim, const std::function<bool(vec2)>& counts = {}) const;
    float seenFromSpace(vec2 p) const;
    Projection proj;
    OsmData osm;
    std::vector<Footprint> outlines;                    // building outlines, see footprints.h
    std::vector<GeoFeature> landuse, traced, parishes;  // the .geojson files of these names in data/
    std::string surveyed;  // data/heights.csv: longitude, latitude, metres, scale of the map
    struct Height {
        vec2 p;
        float h;
    };
    std::vector<Height> measured;
    std::vector<LandPatch> patches;
    std::vector<Field> fields;
    std::vector<Drawn> drawn;
    Paths tracedZone;  // everything in here comes from traced.geojson
    bool isTraced(vec2 p) const;
    struct Scan {  // heights from a laser survey, on a grid round the library
        float cell = 0;
        int half = 0;  // points on each side of the one in the middle
        std::vector<float> z;
        float at(vec2 p) const;
    };
    std::vector<Scan> scans;    // data/ground.bin, the finest first
    std::array<Dem, 3> relief;  // heights measured by satellites, each file wider and coarser than the one before
    std::vector<float> rim;     // how far these are off all round the edge of the survey
    float edge = 0;             // its distance from the library
    Terrain ter;
    Stats stats;
    std::vector<RoadVert> rv;
    std::vector<Lane> laneRuns;
    std::vector<Road> roads;
    std::vector<Stream> streams;
    std::vector<Area> areas;
    std::vector<Building> buildings;
    std::vector<Lot> lots;
    std::vector<Yard> yards;
    std::vector<Label> labels;
    std::vector<OsmData::Door> doors;  // where one arrives from the search
    std::vector<StreetLabel> streetLabels;
    std::vector<Sign> signs;
    std::vector<Crossing> crossings;
    std::vector<int> spans;  // roads that are bridges
    Poly town;
    Ring plaza, square;
    std::vector<float> slab;  // heights of its paving, on a grid
    float terrace = 0;        // height of the ground round the parish church
    std::vector<Chunk> chunks;
    std::vector<TerrainVertex> tv;
    std::vector<uint32_t> ti;
    Range horizon;  // the ground beyond the grid, all round and in sectors
    std::vector<Slice> horizonIn;
    MeshList surf, stat, water;
    std::vector<Inst> inst;
    std::vector<WireVertex> wires;
    Sheets<uint8_t> occ{0, 2};
    // The country round the model, in two pictures of colour and share of wood: 8 km across, and 72.
    static constexpr int FAR_N = LIGHT ? 512 : 1024;
    static constexpr float FAR_CELL[2] = {8000.f / FAR_N, 72000.f / FAR_N};
    std::array<std::string, 2> farCover;  // data/cover_near.png and data/cover_far.png
    std::array<std::vector<uint8_t>, 2> farRGBA;
    std::vector<uint8_t> heights;
    struct Ground {                 // what grows and what is paved on one sheet
        Raster<uint8_t> use;        // LandUse
        Raster<uint32_t> field;     // index + 1 into fields
        std::vector<uint8_t> rgba;  // colour and shade
        std::vector<uint8_t> cls;   // GroundClass and the direction of the rows; 128 is added near hard ground
        std::vector<uint8_t> own;   // 1 where the ground was traced from the photo
        std::vector<uint8_t> kind;  // for the graphics card: class, direction of the rows, share of paving
        explicit Ground(const Sheet& s) : use(s.n, s.cell, 0, s.mid), field(s.n, s.cell, 0, s.mid) {}
    };
    std::vector<Ground> grounds{std::begin(SHEETS), std::end(SHEETS)};
    SeenGround seenGround;
    const Ground& groundOf(vec2 p) const { return grounds[size_t(sheetAt(p))]; }
    struct Mini {  // the small map: of the town, and of everything
        int n;
        float half;
        std::vector<uint8_t> rgba;
    };
    std::array<Mini, 2> minis{Mini{SHEET_N / 2, TOWN_HALF, {}}, Mini{SHEET_N, WIDE_HALF, {}}};
    struct Gap {  // paving that goes up to the wall beside a street: data/gaps.bin, made by tools/gaps.py
        int kind;  // 0 pavement, 1 setts, 2 asphalt
        Clipper2Lib::Path64 p;
        vec2 lo, hi;
    };
    std::vector<Gap> gaps;
    bool seeking = false;  // looks for the gaps itself, which takes a second or two, and does without the file

    // helpers shared by the generator modules
    static int chunkOf(vec2 p) {
        int i = clampv(int((p.x - CH0) / CH), 0, NCH - 1), j = clampv(int((p.y - CH0) / CH), 0, NCH - 1);
        return j * NCH + i;
    }
    // Calls f for each square with what lies in it, for several of them at once.
    void perChunk(const Paths& p, const std::function<void(int, const Polys&)>& f) const;
    void drapeAll(const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift = 0) const;
    // What is paved in a box, one on top of the other; for subtract(), which does not mind.
    enum : int { STREETS = 1, WALKS = 2, PARKING = 4, HOUSES = 8 };
    Paths paving(int which, vec2 lo, vec2 hi) const;
    Ring wayRing(const OsmWay& w) const;
    bool freeRect(vec2 c, vec2 u, float hu, float hv, uint8_t mask) const;
    void mark(const Ring& r, uint8_t bit, float grow = 0);
    vec2 roadPoint(const Road& r, float s, vec2* dir = nullptr, float* h = nullptr, float* half = nullptr) const;
    int nearestRoad(vec2 p, float maxDist, float* s = nullptr, bool named = false) const;
    void add(IT t, vec2 p, float scale, float yaw, float tint = 0, float a = 0, float b = 0, float lift = 0);
    struct Beside {  // where something stands along a street
        float off = 0, half = 0;  // from its middle; half its width there
        vec2 u, out;              // the way it goes; from its middle to the thing
    };
    bool streetBy(vec2 p, float reach, const Road& r, Beside& o) const;  // see aside.cpp
    bool aside(IT t, float scale, vec2& p) const;
    vec2 setBack(const Berth& b) const;
    bool leavesRoom(const Berth& b) const;
    Mask lanes;  // the carriageways, with the bays beside them that were drawn as one with them
    void addAt(IT t, vec3 p, float scale, float yaw, float tint = 0, float a = 0, float b = 0);
    float distTo(vec2 p) const { return length(p); }
    int addBuilding(Building b);
    void finishBuilding(Building& b) const;  // derived values: base height, front edge, centre
    void styleBuilding(Building& b) const;   // colours and flags from kind and seed

    std::vector<Mesh> cSurf, cOver, cAlways, cFar, cWater;
    std::vector<Mesh> kept;  // of cAlways what somebody might run into or stand on
    std::array<std::vector<Inst>, I_COUNT> cInst;
    Paths circle, pCarriage, pSett, pWalk, pDirt, pFoot, pCycle, pPark, pIsland, pBed, pBuild, pDrive, pYard, pApron,
        pLawn, pRide, pRedo;

private:
    Paths gardensDrawn() const;
    struct Redo {  // the rings of pRedo
        Ring r;
        vec2 lo, hi;
    };
    std::vector<Redo> redo;
    bool redrawn(vec2 p) const;
    void readRelief();
    bool readScans(const std::string& data);
    void readSurvey();
    std::vector<uint8_t> underHouses(float beside = 0) const;  // ground.cpp
    std::vector<uint8_t> pavedPoints(const std::vector<uint8_t>& streets) const;
    void evenOut(const std::vector<float>& top, const std::vector<uint8_t>& paved,
                 const std::function<float(size_t)>& much, std::vector<float>& to) const;
    void layPavements(const std::vector<float>& seen, const std::vector<uint8_t>& paved,
                      const std::vector<uint8_t>& streets, std::vector<float>& under);
    void clearHouses();
    void standFree(const Ring& r, float wide);  // ground beside a terrace
    void parseAreas();
    void parseBuildings();
    std::vector<vec2> settle();  // how far each corner of the streets has to move
    void narrow(Road& r) const;
    void parseRoads();
    void parseStreams();
    void shapeTerrain();
    void raisePlaza();    // square.cpp
    void raiseTerrace();  // parish.cpp
    void raiseYard();     // chapel.cpp
    void raiseCourt();    // court.cpp
    void layGround(const std::vector<uint8_t>& street);
    void raiseDrawn();
    void keepBeside(const Terrain::Deck& k);  // square.cpp
    void raiseAlivio();                       // alivio.cpp
    void pavePlaza(const Paths& ground);      // square.cpp
    Terrain deck() const;
    void layDeck(const Terrain& t, const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift) const;
    struct Tile {  // a piece of the model
        vec2 lo, hi;
        bool holds(vec2 p, float margin = 0) const {
            return p.x >= lo.x - margin && p.x < hi.x + margin && p.y >= lo.y - margin && p.y < hi.y + margin;
        }
        bool meets(vec2 a, vec2 b, float margin) const {  // the box round two points
            return std::max(a.x, b.x) > lo.x - margin && std::min(a.x, b.x) < hi.x + margin &&
                   std::max(a.y, b.y) > lo.y - margin && std::min(a.y, b.y) < hi.y + margin;
        }
        bool cuts(vec2 a, vec2 b) const {  // whether a line runs along its border
            auto on = [](float u, float v, float w) { return std::fabs(u - w) < .003f && std::fabs(v - w) < .003f; };
            return on(a.x, b.x, lo.x) || on(a.x, b.x, hi.x) || on(a.y, b.y, lo.y) || on(a.y, b.y, hi.y);
        }
    };
    static std::vector<Tile> tiles();
    void beginSurfaces();
    void surfaces(int go, int goes);
    void readGaps(const std::string& s);
    struct Laid {  // the streets of a piece
        std::vector<Mesh> surf, over;
        Paths island, bed, build, park, carriage, sett, walk, dirt, foot, cycle, ride;
        Polys raised;
        std::vector<Gap> gaps;
    };
    Paths leftOver(const Tile& tile, const std::vector<std::reference_wrapper<const Drawn>>& drawn, const Paths& paved,
                   const Paths& houses, const Paths& planted, const Paths& ways) const;
    void surfaces(const Tile& tile, Laid& out) const;
    // Lays stones along the streets: carriageways in a herringbone, bays and pavements in rows.
    void pave(const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift, bool carriageway) const;
    void paveCubes(Paths p, float lift, std::vector<Mesh>& out) const;
    void markings();
    void bridges();
    void waterMesh();
    void occupancy();
    void infill();
    void gardens();
    void drawnAreas();      // traced.cpp
    void drawnBuildings();  // traced.cpp
    void divideLand();      // landuse.cpp
    void farLand();
    void landCover();
    void crowns(const std::function<void(IT, vec2, float)>& plant, const std::function<bool(vec2)>& taken);
    void cover(Ground& g);
    void vegetation();
    void props();
    void power();
    void sports();
    void cemeteries();
    void labelsPass();
    void shopSigns();
    void minimap(Mini& mini);
    void finishGround(Ground& g);
    void buildFar();
    void pack();
};

// buildings.cpp / landmarks.cpp
void meshBuilding(const World& w, const Building& b, Mesh& m, bool detail);
bool garagePosition(const World& w, const Building& b, vec2& p,
                    vec2& out);  // middle of the garage door (or front door) and the outward direction
bool signPlace(const World& w, const Building& b, vec2 near, Sign& s);  // where a shop close to a point has its name
void meshLandmark(const World& w, const Building& b, Mesh& m);
void meshLot(const World& w, const Lot& l, Mesh& m, bool detail);
void hipRoof(Mesh& m, const Ring& fp, float overhang, float zEave, float pitch, float maxRise, Color tile,
             Color soffit);
void gableRoof(Mesh& m, vec2 c, vec2 u, float hu, float hv, float overU, float overV, float zEave, float pitch,
               Color tile, Color soffit, Color gableWall, Mat gableMat = M_PLASTER, int hipped = 0);
// `drawn`: a bit for each side with a front of its own, which has the edge in it already
void flatRoof(Mesh& m, const Ring& fp, float z, float parapet, Color wall, Color deck, uint32_t drawn = 0);

const Color SLABS(216, 214, 207, 200);  // granite slabs with fine joints: the shader knows them by the alpha value

// landmark numbers used by Building::landmark
enum {
    LM_NONE,
    LM_LIBRARY,
    LM_TOWNHALL,
    LM_COURT,
    LM_NEWCHURCH,
    LM_CHAPEL,
    LM_OLDCHURCH,
    LM_BARBUDO,
    LM_MANOR,
    LM_HALL,
    LM_RURALCHURCH,
    LM_WAYSIDE,
    LM_ACADEMY,
    LM_PAVILION,
    LM_KNOWLEDGE,
    LM_FIRE_HALL,  // the four parts of the fire station: firestation.cpp
    LM_FIRE_ENTRANCE,
    LM_FIRE_NEW,
    LM_FIRE_TOWER,
    LM_AVENUE_WHITE,  // two buildings opposite the hospital: avenue.cpp
    LM_AVENUE_ARCADE,
    LM_BANK,      // the corner of Praça do Município: bank.cpp
    LM_ARTISANS,  // where the lovers' handkerchiefs are sewn: artisans.cpp
    LM_ALIVIO,    // the sanctuary in Soutelo, and the old chapel behind it: alivio.cpp
    LM_ALIVIO_OLD
};

}  // namespace vv
