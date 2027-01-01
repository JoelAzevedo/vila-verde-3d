#include "renderer.h"

#include <utility>
#include "facade.h"
#include "hours.h"
#include "shaders.h"

#if !VV_ALONE
#include <thread>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace vv {

static constexpr int CROWD = 256;  // people that one picture can show
static const std::string LINE = "#define LINE " + std::to_string(BONES) + "\n";
static constexpr int ARMS_WIDE = SMALLEST ? 320 : 640;  // dots of the picture of the driver's arms

bool Renderer::init(std::string& err) {
    using namespace glsl;
    post.plain = q.spare > 0;
    sky.bare = q.spare > 1;
    pUi.start(UI_VS, UI_FS);  // the loading screen needs this one at once, the others follow
    if (!pUi.finish(err) || !gpuCheck(err)) return false;
    if (!text.init()) {
        err = "fonts not found in data/fonts";
        return false;
    }
    ui.font = &text;
    glGenVertexArrays(1, &vEmpty);
    glActiveTexture(GL_TEXTURE0);
    std::vector<uint8_t> n;
    makeNoise(256, n);
    TexSpec grainy = RGBA8;
    grainy.mips = grainy.repeat = true;
    tNoise = tex2D(grainy, 256, 256, n.data(), true);
    sky.share(tNoise);
    sky.configure(q.skyW, q.skyH, q.skySteps);
    uint8_t one[4] = {0, 0, 0, 0};
    tMini[0] = tex2D(RGBA8, 1, 1, one);
    TexSpec colour{GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true, true};
    tAlb = texLayers(GL_TEXTURE_2D_ARRAY, colour, q.tex, q.tex, TEX_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, true, true);
    tNrm = texLayers(GL_TEXTURE_2D_ARRAY, grainy, q.face(), q.face(), TEX_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, true, true);
    tLeaf = texLayers(GL_TEXTURE_2D_ARRAY, colour, q.tex, q.tex, LEAF_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    tLeafN = texLayers(GL_TEXTURE_2D_ARRAY, grainy, q.leafFace(), q.leafFace(), LEAF_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    tFolk = texLayers(GL_TEXTURE_2D_ARRAY, colour, q.folk, q.folk, FIGURES);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    if (!q.carFrom(Traffic::OWN)) {
        tArms = texLayers(GL_TEXTURE_2D_ARRAY, colour, ARMS_WIDE, ARMS_WIDE * 2, 1);
        texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    }
    if (q.relief) {
        TexSpec two{GL_RG8, GL_RG, GL_UNSIGNED_BYTE, true, true, false};
        tFolkN = texLayers(GL_TEXTURE_2D_ARRAY, two, 512, 512, FIGURES);
        texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
        tArmsN = texLayers(GL_TEXTURE_2D_ARRAY, two, ARMS_WIDE, ARMS_WIDE * 2, 1);
        texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    }
    // the shadow map is read in two ways: compared with a depth, and as plain depths
    TexSpec depth = LIGHT ? TexSpec{GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, false} : DEPTH;
    depth.linear = true;
    tShadow = texLayers(GL_TEXTURE_2D_ARRAY, depth, q.shadow, q.shadow, LIGHT && !q.soft ? 3 : 5);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenSamplers(1, &plainRead);
    glSamplerParameteri(plainRead, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(plainRead, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(plainRead, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(plainRead, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(plainRead, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glGenFramebuffers(1, &fShadow);
    if (q.probe) {
        glGenTextures(1, &tCube);
        glBindTexture(GL_TEXTURE_CUBE_MAP, tCube);
        for (int k = 0; k < 6; k++)
            glTexImage2D(GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + k), 0, GL_RGBA16F, q.cube, q.cube, 0, GL_RGBA,
                         GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        dCube = tex2D(DEPTH, q.cube, q.cube);
        glGenFramebuffers(1, &fCube);
        const GLuint old = drawnInto().frame;
        drawInto(fCube);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, dCube, 0);
        drawInto(old);
    }
    glGenVertexArrays(1, &gUi.vao);
    glBindVertexArray(gUi.vao);
    glGenBuffers(1, &gUi.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gUi.vbo);
    const GLsizei S = sizeof(UiVertex);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, S, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, S, (void*)8);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, S, (void*)16);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, S, (void*)20);
    glBindVertexArray(0);
    return true;
}

bool Renderer::startPrograms() {
    using namespace glsl;
    if (progStart > 7) return false;
    const std::string C = COMMON,
                      S = std::string(LIGHT ? "#define LITE\n" : "") + (post.plain ? "#define ONE\n#define PLAIN\n"
                                                                        : q.soft   ? "#define SOFT\n"
                                                                                   : ""),
                      F = S + (q.relief ? "#define RELIEF\n" : ""), M = std::string(q.probe ? "#define PROBE\n" : "");
    auto go = [&](Program& p) {
        waiting.push_back(&p);
        started++;
    };
    switch (progStart++) {
        case 0:
            pObj.start(OBJ_VS, C + LEAF_LIB + OBJ_FS, F + M);
            go(pObj);
            break;
        case 1:
            pObjI.start(OBJ_VS, C + LEAF_LIB + OBJ_FS, F + M + "#define INST\n#define MOVES\n");
            go(pObjI);
            break;
        case 2:
            pTer.start(TER_VS, C + MEADOW + TER_FS, S);
            go(pTer);
            break;
        case 3:
            pGrass.start(std::string(MEADOW) + GRA_VS, C + GRA_FS, S + "#define MOVES\n");
            pBake.start(OBJ_VS, C + LEAF_LIB + OBJ_FS, "#define BAKE\n#define ONE\n");
            go(pGrass);
            go(pBake);
            break;
        case 4:
            pImp.start(IMP_VS, C + IMP_FS, S);
            go(pImp);
            sky.start();
            for (Program* p : sky.programs()) go(*p);
            break;
        case 5:
            pSha.start(SHA_VS, SHA_FS);
            pShaI.start(SHA_VS, SHA_FS, "#define INST\n");
            pShaImp.start(IMP_VS, SHI_FS);
            pWire.start(WIRE_VS, WIRE_FS);
            pGlow.start(GLOW_VS, GLOW_FS);
            pGtxt.start(GTXT_VS, GTXT_FS);
            pSign.start(GTXT_VS, SIGN_FS);
            pPane.start(OBJ_VS, C + PANE_FS, M + "#define INST\n#define ONE\n");
            pRail.start(OBJ_VS, C + PANE_FS, M + "#define ONE\n");
            pFolk.start(FOLK_VS, C + FOLK_FS,
                        F + M + "#define MOVES\n" + LINE +
                            (post.plain ? "" : "#define BEFORE " + std::to_string(CROWD) + "\n"));
            pFolkDark.start(FOLK_VS, DARK_FS, LINE + "#define DARK\n");
            pTrees.start(OBJ_VS, std::string(LEAF_LIB) + PRE_FS, "#define INST\n#define MOVES\n");
            for (Program* p :
                 {&pSha, &pShaI, &pShaImp, &pWire, &pGlow, &pGtxt, &pSign, &pPane, &pRail, &pFolk, &pFolkDark, &pTrees})
                go(*p);
            break;
        case 6:
            post.start();
            for (Program* p : post.programs()) go(*p);
            surround.start();
            for (Program* p : surround.programs()) go(*p);
            break;
        case 7:
            if (!q.probe) break;
            pObjP.start(OBJ_VS, C + LEAF_LIB + OBJ_FS, "#define ONE\n");
            pTerP.start(TER_VS, C + MEADOW + TER_FS, "#define ONE\n");
            pImpP.start(IMP_VS, C + IMP_FS, "#define ONE\n");
            for (Program* p : {&pObjP, &pTerP, &pImpP}) go(*p);
            break;
        default: return false;
    }
    return true;
}
int Renderer::finishPrograms(std::string& err) {
    if (waiting.empty()) return 0;
    Program* p = waiting.front();
    const auto now = std::chrono::steady_clock::now();
    if (asked != p) askedFrom = now;
    asked = p;
    if (!p->done() && now - askedFrom < std::chrono::seconds(20))
        return 1;  // a driver that never answers must not stop us
    waiting.erase(waiting.begin());
    return p->finish(err) ? 1 : -1;
}

// ---------------------------------------------------------------- another level of quality while the town is in use
void Renderer::change(const Quality& to) {
    if (heir) heir->drop(), heir.reset();
    if (to.level == q.level && to.spare == q.spare) return;
    heir = std::make_unique<Renderer>();
    heir->q = to;
}
float Renderer::changeStep() {
    if (!heir) return 1;
    using Clock = std::chrono::steady_clock;
    const auto began = Clock::now();
    Renderer& r = *heir;
    const Easel old = drawnInto();
    std::string err;
    bool well = true, ready = false;
    if (!r.vEmpty) well = r.init(err);
    else if (r.startPrograms()) {
    } else if (!r.mixing) r.mixing = true, r.mix();
    else if (r.texStep < r.mixes() - 2) {
        while (r.texStep < r.mixes() - 2 && r.mixReady() && Clock::now() - began < std::chrono::milliseconds(4))
            r.textureStep();
    } else if (r.programsLeft()) well = r.finishPrograms(err) >= 0;
    else ready = !r.textureStep();  // pictures of the trees, then the clouds bit by bit
    goBack(old);
    glBindVertexArray(0);
    if (!well) logf("%s\n", err.c_str());
    else if (ready) take(r);
    const float share = .05f + .6f * float(r.texStep) / float(r.mixes()) + .35f * r.programsDone();
    if (!well || ready) r.drop(), heir.reset();
    bindTextures();
    return heir ? std::min(share, .99f) : 1;
}
void Renderer::take(Renderer& r) {
    for (auto p : LEVELLED) std::swap(this->*p, r.*p);
    for (auto t : {&Renderer::tAlb, &Renderer::tNrm, &Renderer::tLeaf, &Renderer::tLeafN, &Renderer::tNoise,
                   &Renderer::tImpA, &Renderer::tImpN, &Renderer::tShadow, &Renderer::fShadow, &Renderer::tCube,
                   &Renderer::fCube, &Renderer::dCube, &Renderer::tFolk, &Renderer::tFolkN, &Renderer::tArms,
                   &Renderer::tArmsN, &Renderer::plainRead})
        std::swap(this->*t, r.*t);
    std::swap(texAvg, r.texAvg);
    for (int t = 0; t < I_COUNT; t++) std::swap(props[t], r.props[t]);
    std::swap(sky, r.sky);
    std::swap(post, r.post);
    std::swap(q, r.q);
    for (Square& s : squares) s = {};  // shadows and mirror pictures begin anew
    cubeSide = cubeDone = 0;
    anew = true;
    post.forget();
}
void Renderer::drop() {
    allThere();
    for (auto p : LEVELLED) (this->*p).drop();
    pUi.drop();
    for (Program* p : surround.programs()) p->drop();
    sky.drop();
    post.drop();
    pane.free();
    for (GLuint* t : {&tAlb, &tNrm, &tLeaf, &tLeafN, &tNoise, &tMini[0], &tImpA, &tImpN, &tShadow, &tCube, &dCube,
                      &tFolk, &tFolkN, &tArms, &tArmsN, &text.atlas})
        dropTex(*t);
    for (GLuint* f : {&fShadow, &fCube}) glDeleteFramebuffers(1, f), *f = 0;
    glDeleteSamplers(1, &plainRead);
    for (Prop& p : props) {
        for (GpuMesh& m : p.lod) freeMesh(m);
        freeMesh(p.glass);
    }
    freeMesh(gUi);
    glDeleteVertexArrays(1, &vEmpty);
}

// The materials, the leaves, the things and the cars, one after the other. What needs no graphics card is made in
// make(), by other threads if there are some.
static const std::vector<IT>& things() {
    static const std::vector<IT> all = [] {
        std::vector<IT> o;
        for (int t = 0; t < I_COUNT; t++)
            if (!isCar(IT(t))) o.push_back(IT(t));
        return o;
    }();
    return all;
}
static constexpr int LEAVES = TEX_LAYERS + LEAF_LAYERS, DRIVER = LEAVES + FIGURES, PICTURES = DRIVER + 1;
int Renderer::mixes() const { return PICTURES + int(things().size()) + CAR_TYPES + 2; }
static void thin(const Mesh& m, float cell, Mesh& to) {
    to.clear();
    Afar(m, cell).add(0, m.i.size(), to);
}
Renderer::Mix Renderer::make(int k) const {
    Mix o;
    if (k < TEX_LAYERS) {
        makeTexture(k, q.tex, o.a, o.b, o.mean);
        if (const int n = q.face(); n < q.tex) {
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                    for (int c = 0; c < 4; c++) {
                        const size_t at = (size_t(y) * 2 * size_t(q.tex) + size_t(x) * 2) * 4 + size_t(c),
                                     row = size_t(q.tex) * 4;
                        o.b[(size_t(y) * size_t(n) + size_t(x)) * 4 + size_t(c)] =
                            uint8_t((o.b[at] + o.b[at + 4] + o.b[at + row] + o.b[at + row + 4] + 2) / 4);
                    }
            o.b.resize(size_t(n) * size_t(n) * 4);
        }
        return o;
    }
    if (k < LEAVES) {
        makeLeaf(k - TEX_LAYERS, q.tex, o.a);
        makeLeafFaces(k - TEX_LAYERS, q.leafFace(), o.b);
        return o;
    }
    if (k < DRIVER) {
        makePerson(k - LEAVES, q.folk, o.a, q.relief ? 512 : 0, o.b);
        return o;
    }
    if (k == DRIVER) {
        if (!q.carFrom(Traffic::OWN)) makeDriver(ARMS_WIDE, o.a, q.relief, o.b);
        return o;
    }
    if ((k -= PICTURES) < int(things().size())) {
        const IT t = things()[size_t(k)];
        if (t < I_TREES) {
            for (int l = 0; l < 3; l++) o.meshes.push_back(l == 0 && q.treeClose <= 0 ? Mesh() : propMesh(t, l));
            return o;
        }
        o.meshes = {propMesh(t, 0), propMesh(t, 1)};
        // masts and pylons stand out against the sky however far away they are
        const bool own =
            t == I_VINE || t == I_HEDGE || t == I_TOWER || t == I_MAST || t == I_POLE || t == I_POST || t == I_POSTLAMP;
        if (!own) thin(o.meshes[0], .25f, o.meshes[1]);
        return o;
    }
    if ((k -= int(things().size())) < CAR_TYPES)
        for (int l = q.carFrom(k); l < 4; l++) {
            CarMesh m = carMesh(CarType(k), l);
            o.meshes.push_back(std::move(m.body));
            if (l == 0) o.meshes.push_back(std::move(m.glass));
            if (l < 3) continue;
            for (float cell : {.45f, .95f}) {
                Mesh far;
                thin(o.meshes.back(), cell, far);
                o.meshes.push_back(std::move(far));
            }
        }
    return o;
}
void Renderer::mix() {
#if !VV_ALONE
    keepMaterials();
    const int cores = int(std::thread::hardware_concurrency()), threads = cores > 5 ? 3 : cores > 2 ? 2 : 1;
    mixer.open(mixes() - 2, threads, threads + 3, [this](int k) { return make(k); });
#endif
}
bool Renderer::mixReady() { return mixer.has(texStep); }
bool Renderer::textureStep() {
    int k = texStep++;
    if (k % 6 == 0) settle();
    if (k >= mixes() - 1) return sky.prepare();
    if (k == mixes() - 2) {
        bakeImpostors();
        return true;
    }
    const Mix o = mixer.take(k, [this](int i) { return make(i); });
    glActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    auto layer = [](GLuint to, int at, int n, const std::vector<uint8_t>& px) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, to);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, at, n, n, 1, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    };
    if (k < TEX_LAYERS) {
        texAvg[k] = o.mean;
        layer(tAlb, k, q.tex, o.a);
        layer(tNrm, k, q.face(), o.b);
        return true;
    }
    if (k < LEAVES) {
        layer(tLeaf, k - TEX_LAYERS, q.tex, o.a);
        layer(tLeafN, k - TEX_LAYERS, q.leafFace(), o.b);
        return true;
    }
    if (k == DRIVER) {
        if (o.a.empty()) return true;
        glBindTexture(GL_TEXTURE_2D_ARRAY, tArms);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, ARMS_WIDE, ARMS_WIDE * 2, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        o.a.data());
        if (!tArmsN) return true;
        glBindTexture(GL_TEXTURE_2D_ARRAY, tArmsN);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, ARMS_WIDE, ARMS_WIDE * 2, 1, GL_RG, GL_UNSIGNED_BYTE,
                        o.b.data());
        return true;
    }
    if (k < PICTURES) {
        layer(tFolk, k - LEAVES, q.folk, o.a);
        if (!tFolkN) return true;
        glBindTexture(GL_TEXTURE_2D_ARRAY, tFolkN);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k - LEAVES, 512, 512, 1, GL_RG, GL_UNSIGNED_BYTE, o.b.data());
        return true;
    }
    if (k == PICTURES)
        for (GLuint t : {tAlb, tNrm, tLeaf, tLeafN, tFolk, tFolkN, tArms, tArmsN}) {
            if (!t) continue;
            glBindTexture(GL_TEXTURE_2D_ARRAY, t);
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
    if ((k -= PICTURES) < int(things().size())) {
        const IT t = things()[size_t(k)];
        for (size_t l = 0; l < o.meshes.size(); l++) {
            const Mesh& m = o.meshes[l];
            if (m.v.empty()) continue;
            if (l == (t < I_TREES ? 1u : 0u)) {
                float h = 0, r = 0;
                for (auto& v : m.v) {
                    h = std::max(h, v.p.y);
                    r = std::max(r, std::hypot(v.p.x, v.p.z));
                }
                props[t].box = {std::max(h / 2, r) * 1.04f, h / 2};
                props[t].tall = h;
                props[t].wide = r;
            }
            props[t].lod[t >= I_TREES && l ? 4 : l] = makeMesh(m);
        }
        return true;
    }
    k -= int(things().size());
    Prop& c = props[I_CARS + k];
    size_t at = 0;
    for (int l = q.carFrom(k); l < MODELS; l++) {
        c.lod[l] = makeMesh(o.meshes[at++]);
        if (l == 0) c.glass = makeMesh(o.meshes[at++]);
    }
    const CarFacts& f = carFacts(CarType(k));
    c.wide = f.length / 2;
    c.tall = 1.5f;
    return true;
}

// Picture units: every sampler keeps its number in all programs.
enum {
    T_ALB,
    T_NRM,
    T_LEAF,
    T_SHADOW,
    T_LEAFN,
    T_LAMPS,
    T_FAR,
    T_NOISE,
    T_AUX,
    T_GROUND,
    T_CLASS,
    T_IMPA,
    T_IMPN,
    T_FONT,
    T_MINI,
    T_HGT,
    T_SHADOWZ,
    T_ENV,
    T_CUBE,
    T_SEEN,
    T_BOUNCE,
    T_CLOUD,
    T_GNDH,
    T_TOWN,
    T_MOVES,
    T_FOLK,
    T_FOLKN,
    T_PANE
};
void Renderer::bindTextures() const {
    holdTex(T_ALB, GL_TEXTURE_2D_ARRAY, tAlb);
    holdTex(T_NRM, GL_TEXTURE_2D_ARRAY, tNrm);
    holdTex(T_LEAF, GL_TEXTURE_2D_ARRAY, tLeaf);
    holdTex(T_LEAFN, GL_TEXTURE_2D_ARRAY, tLeafN);
    holdTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, tShadow);
    holdTex(T_NOISE, GL_TEXTURE_2D, tNoise);
    holdTex(T_LAMPS, GL_TEXTURE_2D, tLamps ? tLamps : tNoise);
    holdTex(T_FAR, GL_TEXTURE_2D_ARRAY, tFar ? tFar : tAlb);
    holdTex(T_AUX, GL_TEXTURE_2D_ARRAY, tAux ? tAux : tLeaf);
    holdTex(T_GROUND, GL_TEXTURE_2D_ARRAY, tGround ? tGround : tLeaf);
    holdTex(T_CLASS, GL_TEXTURE_2D_ARRAY, tClass ? tClass : tLeaf);
    holdTex(T_IMPA, GL_TEXTURE_2D_ARRAY, tImpA ? tImpA : tLeaf);
    holdTex(T_IMPN, GL_TEXTURE_2D_ARRAY, tImpN ? tImpN : tLeaf);
    holdTex(T_FONT, GL_TEXTURE_2D, text.atlas);
    holdTex(T_MINI, GL_TEXTURE_2D, tMini[tMini[1] ? ui.whole : 0]);
    holdTex(T_HGT, GL_TEXTURE_2D, tHgt ? tHgt : tNoise);
    holdTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, tShadow);
    glBindSampler(T_SHADOWZ, plainRead);
    holdTex(T_ENV, GL_TEXTURE_2D, sky.env ? sky.env : tNoise);
    holdTex(T_CUBE, GL_TEXTURE_CUBE_MAP, tCube);
    holdTex(T_SEEN, GL_TEXTURE_3D, surround.seen);
    holdTex(T_BOUNCE, GL_TEXTURE_2D_ARRAY, surround.bounce ? surround.bounce : tLeaf);
    holdTex(T_CLOUD, GL_TEXTURE_2D, sky.shadow ? sky.shadow : tNoise);
    holdTex(T_GNDH, GL_TEXTURE_2D_ARRAY, surround.ground ? surround.ground : tLeaf);
    holdTex(T_TOWN, GL_TEXTURE_2D, surround.town ? surround.town : tNoise);
    holdTex(T_MOVES, GL_TEXTURE_2D, tMoves[movesAt] ? tMoves[movesAt] : tNoise);
    holdTex(T_FOLK, GL_TEXTURE_2D_ARRAY, tFolk);
    holdTex(T_FOLKN, GL_TEXTURE_2D_ARRAY, tFolkN ? tFolkN : tLeafN);
    holdTex(T_PANE, GL_TEXTURE_2D, pane.tex[0] ? pane.tex[0] : tNoise);
}
static void samplers(const Program& p) {  // a program remembers them
    if (std::exchange(p.wired, true)) return;
    static const std::pair<const char*, int> S[] = {
        {"uAlb", T_ALB},       {"uNrm", T_NRM},         {"uLeaf", T_LEAF},     {"uLeafN", T_LEAFN},
        {"uShadow", T_SHADOW}, {"uNoise", T_NOISE},     {"uNoiseV", T_NOISE},  {"uAux", T_AUX},
        {"uGround", T_GROUND}, {"uGroundV", T_GROUND},  {"uClass", T_CLASS},   {"uClassV", T_CLASS},
        {"uImpA", T_IMPA},     {"uImpN", T_IMPN},       {"uFont", T_FONT},     {"uMini", T_MINI},
        {"uHgt", T_HGT},       {"uShadowZ", T_SHADOWZ}, {"uEnv", T_ENV},       {"uProbe", T_CUBE},
        {"uSeen", T_SEEN},     {"uBounce", T_BOUNCE},   {"uCloudSh", T_CLOUD}, {"uGndH", T_GNDH},
        {"uTown", T_TOWN},     {"uMoves", T_MOVES},     {"uLamps", T_LAMPS},   {"uFar", T_FAR},
        {"uFolk", T_FOLK},     {"uFolkN", T_FOLKN},   {"uPane", T_PANE}};
    for (auto& s : S) p.set(s.first, s.second);
    float metres[TEX_LAYERS], relief[TEX_LAYERS];
    for (int k = 0; k < TEX_LAYERS; k++) {
        metres[k] = texMetres(k);
        relief[k] = texRelief(k);
    }
    glUniform1fv(p.loc("uTexM"), TEX_LAYERS, metres);
    glUniform1fv(p.loc("uRelief"), TEX_LAYERS, relief);
}

void Renderer::bakeImpostors() {
    const int F = 4, n = q.impostor, kinds = I_SHRUB;  // bushes are never drawn as pictures
    TexSpec s = RGBA8;
    s.mips = true;
    glActiveTexture(GL_TEXTURE0);
    tImpA = texLayers(GL_TEXTURE_2D_ARRAY, s, n, n, kinds * F);
    tImpN = texLayers(GL_TEXTURE_2D_ARRAY, s, n, n, kinds * F);
    const GLuint old = drawnInto().frame;
    GLuint fb, rb;
    glGenFramebuffers(1, &fb);
    glGenRenderbuffers(1, &rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, n, n);
    drawInto(fb);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
    const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    pBake.use();
    bindTextures();
    bindTex(T_IMPA, GL_TEXTURE_2D_ARRAY, 0);  // they are being drawn
    bindTex(T_IMPN, GL_TEXTURE_2D_ARRAY, 0);
    samplers(pBake);
    pBake.set("uMode", 0);
    for (int t = 0; t < kinds; t++)
        for (int f = 0; f < F; f++) {
            for (int k = 0; k < 2; k++)
                glFramebufferTextureLayer(GL_FRAMEBUFFER, bufs[k], k ? tImpN : tImpA, 0, t * F + f);
            glDrawBuffers(2, bufs);
            setView(0, 0, n, n);
            const float c0[4] = {.2f, .26f, .12f, 0}, c1[4] = {.5f, .8f, .8f, 0}, d = 1;
            glClearBufferfv(GL_COLOR, 0, c0);
            glClearBufferfv(GL_COLOR, 1, c1);
            glClearBufferfv(GL_DEPTH, 0, &d);
            float el = f * PI / 6, r = props[t].box.x;
            vec3 C(0, props[t].box.y, 0), V(0, std::sin(el), std::cos(el)), R(1, 0, 0), U = cross(V, R);
            mat4 m;
            std::memset(m.m, 0, sizeof m.m);
            vec3 rows[3] = {R / r, U / r, V * (-1 / (4 * r))};
            for (int i = 0; i < 3; i++) {
                m.at(i, 0) = rows[i].x;
                m.at(i, 1) = rows[i].y;
                m.at(i, 2) = rows[i].z;
                m.at(i, 3) = -dot(rows[i], C);
            }
            m.at(3, 3) = 1;
            float b3[9] = {R.x, U.x, V.x, R.y, U.y, V.y, R.z, U.z, V.z};
            glUniformMatrix3fv(pBake.loc("uBake"), 1, GL_FALSE, b3);
            pBake.set("uVP", m);
            pBake.set("uEye", C + V * 100.f);
            glBindVertexArray(props[t].lod[1].vao);
            glDrawElements(GL_TRIANGLES, props[t].lod[1].count, GL_UNSIGNED_INT, nullptr);
        }
    drawInto(old);
    glDeleteFramebuffers(1, &fb);
    glDeleteRenderbuffers(1, &rb);
    for (GLuint t : {tImpA, tImpN}) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, t);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    }
}

static constexpr int LAMPS[] = {I_LAMP, I_LAMP2, I_LAMP3, I_POSTLAMP, I_GLOBE, I_ZEBRALAMP};
static vec3 lampHead(int t) {
    switch (t) {
        case I_LAMP: return {1.78f, 8.2f, 0};
        case I_LAMP3: return {.33f, 7.2f, 0};
        case I_POSTLAMP: return {1.6f, 8.25f, 0};
        case I_GLOBE: return {0, 4.1f, 0};
        case I_ZEBRALAMP: return {.6f, 4.7f, 0};
        default: return {.57f, 4.7f, 0};
    }
}
// Every spot asks for its four nearest street lamps.
void Renderer::placeLamps(const World& w) {
    constexpr int W = 512, LIST = 16;
    constexpr float reach = 30;
    std::vector<vec4> at;
    for (int t : LAMPS)
        for (auto& c : w.chunks)
            for (uint32_t i = c.inst[size_t(t)].first; i < c.inst[size_t(t)].first + c.inst[size_t(t)].count; i++) {
                const Inst& o = w.inst[i];
                const vec3 h = lampHead(t) * o.s;
                at.push_back({o.p.x + std::cos(o.yaw) * h.x, o.p.y + h.y - .1f, o.p.z - std::sin(o.yaw) * h.x,
                              t == I_LAMP2 || t == I_GLOBE || t == I_ZEBRALAMP ? 7.5f : 15.f});
            }
    for (auto& d : w.drawn)
        if (isStation(d)) stationLights(w, d, at);
        else if (d.f && (d.f->is("model", "saucer lamp") || d.f->is("model", "mast lamp") ||
                         d.f->is("model", "twin lamp") || d.f->is("model", "pair lamp"))) {
            const bool mast = d.f->is("model", "mast lamp"), high = mast || d.f->is("model", "pair lamp");
            const float t = d.f->num("turn", 0) * PI / 180;
            const vec2 p = d.c + vec2(std::sin(t), std::cos(t)) * (mast ? 0.f : .42f);
            const vec3 q = toWorld(p, w.floorAt(p) + (high ? d.f->num("height", 9.5f) - .3f : 4.4f));
            at.push_back({q.x, q.y, q.z, high ? 22.f : 8.f});
        }
    elevationLights(w, at);
    if (at.size() > size_t(W * LIST)) at.resize(size_t(W * LIST));
    std::vector<vec4> d(size_t(W) * (2 * W + LIST), vec4{-1, -1, -1, -1});
    std::copy(at.begin(), at.end(), d.begin());
    for (int sheet : {SHEET_TOWN, SHEET_WIDE}) {
        const float half = SHEETS[sheet].half(), cell = 2 * half / W;
        std::vector<vec4> away(size_t(W) * W, vec4{1e9f, 1e9f, 1e9f, 1e9f});
        for (size_t n = 0; n < at.size(); n++) {
            const vec2 p = toMap({at[n].x, at[n].y, at[n].z});
            const int i0 = int((p.x - reach + half) / cell), i1 = int((p.x + reach + half) / cell),
                      j0 = int((p.y - reach + half) / cell), j1 = int((p.y + reach + half) / cell);
            for (int j = std::max(0, j0); j <= std::min(W - 1, j1); j++)
                for (int i = std::max(0, i0); i <= std::min(W - 1, i1); i++) {
                    float far = length(vec2((float(i) + .5f) * cell, (float(j) + .5f) * cell) - vec2(half, half) - p);
                    if (far > reach + cell) continue;
                    float *f = &away[size_t(j) * W + size_t(i)].x,
                          *k = &d[size_t(j + LIST + W * sheet) * W + size_t(i)].x, who = float(n);
                    for (int s = 0; s < 4; s++)
                        if (far < f[s]) std::swap(far, f[s]), std::swap(who, k[s]);
                }
        }
    }
    tLamps = tex2D({GL_RGBA32F, GL_RGBA, GL_FLOAT, false}, W, 2 * W + LIST, d.data());
}

void Renderer::takeSurfaces(World& w) {
    if (!gSurf.vao) gSurf = makeMesh(w.surf);
}
void Renderer::takeTown(World& w) {
    takeSurfaces(w);
    if (gTer.vao) return;
    glGenVertexArrays(1, &gTer.vao);
    glBindVertexArray(gTer.vao);
    glGenBuffers(1, &gTer.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gTer.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.tv.size() * sizeof(TerrainVertex)), w.tv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 16, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, 16, (void*)12);
    glGenBuffers(1, &gTer.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gTer.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(w.ti.size() * 4), w.ti.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    w.tv = {};
    w.ti = {};
    gStat = makeMesh(w.stat);
    gWater = makeMesh(w.water);
}
void Renderer::upload(World& w) {
    for (int k = 0; uploadPart(w, k); k++) {}
}
bool Renderer::uploadPart(World& w, int k) {
    settle();
    switch (k) {
        case 0:
            hidden.build(w);
            takeTown(w);
            return true;
        case 1: placeThings(w); return true;
        case 2: placePeople(); return true;
        case 3: writeNames(w); return true;
        case 4: layGround(w); return true;
        case 5: {
            float tall[I_COUNT], wide[I_COUNT];
            for (int t = 0; t < I_COUNT; t++) tall[t] = props[t].tall, wide[t] = props[t].wide;
            surround.build(w, tall, wide, q.seen);
            return true;
        }
        default:
            placeLamps(w);
            farCountry(w);
            settle();
            return false;
    }
}
void Renderer::placeThings(const World& w) {
    glGenBuffers(1, &bInst);
    glBindBuffer(GL_ARRAY_BUFFER, bInst);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.inst.size() * sizeof(Inst)), w.inst.data(), GL_STATIC_DRAW);
    std::vector<Inst> trees;
    for (auto& c : w.chunks) {
        const uint32_t from = uint32_t(trees.size());
        for (int t = 0; t < I_SHRUB; t++)
            for (uint32_t i = c.inst[size_t(t)].first, e = i + c.inst[size_t(t)].count; i < e; i++) {
                trees.push_back(w.inst[i]);
                trees.back().a = 0;
                trees.back().b = float(t);
            }
        farTrees.push_back({from, uint32_t(trees.size()) - from});
    }
    glGenBuffers(1, &bFar);
    glBindBuffer(GL_ARRAY_BUFFER, bFar);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(trees.size() * sizeof(Inst)), trees.data(), GL_STATIC_DRAW);
    for (GLuint* b : {&bMove, &bPick, &bTile}) glGenBuffers(1, b);
    if (!std::exchange(peopled, true)) {
        traffic.build(w);
        walkers.build(w, people);
    }
    glGenBuffers(1, &bFolk);
}
void Renderer::placePeople() {
    glActiveTexture(GL_TEXTURE0);
    for (GLuint& t : tMoves)
        t = tex2D({GLenum(LIGHT ? GL_RGBA16F : GL_RGBA32F), GL_RGBA, GL_FLOAT, false}, BONES * 3,
                  post.plain ? CROWD : 2 * CROWD);
    auto send = [](GpuMesh& g, const std::vector<SkinVertex>& v, const std::vector<uint16_t>& i, size_t solid) {
        glGenVertexArrays(1, &g.vao);
        glBindVertexArray(g.vao);
        glGenBuffers(1, &g.vbo);
        glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(SkinVertex)), v.data(), GL_STATIC_DRAW);
        const GLsizei V = sizeof(SkinVertex);
        for (GLuint a : {0u, 1u, 2u, 3u, 4u, 8u}) glEnableVertexAttribArray(a);
        glVertexAttribPointer(0, 3, GL_SHORT, GL_TRUE, V, (void*)0);
        glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, V, (void*)8);
        glVertexAttribPointer(2, 1, GL_UNSIGNED_BYTE, GL_FALSE, V, (void*)6);
        glVertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, V, (void*)16);
        glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, V, (void*)20);
        glVertexAttribPointer(8, 2, GL_UNSIGNED_SHORT, GL_TRUE, V, (void*)12);
        glGenBuffers(1, &g.ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(i.size() * 2), i.data(), GL_STATIC_DRAW);
        g.count = GLsizei(i.size());
        g.glass = g.count - GLsizei(solid);
    };
    for (size_t f = 0; f < people.figures.size(); f++) {
        const Figure& w = people.figures[f];
        for (int l = 0; l < 3; l++) send(folk[f][l], w.v[l], w.i[l], w.solid[l]);
        if (w.who != Arms::WHO || q.carFrom(Traffic::OWN)) continue;
        // whoever drives the visitor's car: the same without arms, which are finer there
        driver = int(f);
        auto arm = [&](uint16_t k) {
            int much = 0;
            for (int b = 0; b < 4; b++) {
                const int n = w.v[0][k].bone[b];
                if ((n >= B_ARM_L && n <= B_HAND_L) || (n >= B_ARM_R && n <= B_HAND_R)) much += w.v[0][k].weight[b];
            }
            return much > 127;
        };
        std::vector<uint16_t> rest;
        size_t solid = 0;
        for (size_t t = 0; t < w.i[0].size(); t += 3) {
            const uint16_t* c = &w.i[0][t];
            if (!(arm(c[0]) && arm(c[1]) && arm(c[2]))) rest.insert(rest.end(), c, c + 3);
            if (t + 3 == w.solid[0]) solid = rest.size();
        }
        send(gTorso, w.v[0], rest, solid);
        send(gArms, arms.v, arms.i, arms.i.size());
    }
    arms.v = {}, arms.i = {};
    glBindVertexArray(0);
    for (auto& f : people.figures)
        for (int l = 0; l < 3; l++) f.v[l] = {}, f.i[l] = {};
}
void Renderer::writeNames(World& w) {
    glGenVertexArrays(1, &gWire.vao);
    glBindVertexArray(gWire.vao);
    glGenBuffers(1, &gWire.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gWire.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.wires.size() * 12), w.wires.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, (void*)0);
    gWire.count = GLsizei(w.wires.size());
    w.wires = {};
    // street names lie flat on the road
    struct T {
        vec3 p;
        float u, v;
    };
    std::vector<T> tv;
    for (auto& s : w.streetLabels) {
        float W = text.width(s.text, s.size);
        vec2 n = perpL(s.dir);
        text.glyphs(s.text, 0, [&](const Glyph& g, float pen) {
            if (g.w <= 0) return;
            auto P = [&](float x, float y) {
                vec2 m = s.p + s.dir * (x * s.size - W / 2) + n * (-y * s.size - s.size * .34f);
                return toWorld(m, w.ter.at(m) + .22f);
            };
            T q[4] = {{P(pen + g.x, g.y + g.h), g.u0, g.v1},
                      {P(pen + g.x + g.w, g.y + g.h), g.u1, g.v1},
                      {P(pen + g.x + g.w, g.y), g.u1, g.v0},
                      {P(pen + g.x, g.y), g.u0, g.v0}};
            for (int i : {0, 1, 2, 0, 2, 3}) tv.push_back(q[i]);
        });
    }
    auto letters = [](GpuMesh& g, const std::vector<T>& v) {
        glGenVertexArrays(1, &g.vao);
        glBindVertexArray(g.vao);
        glGenBuffers(1, &g.vbo);
        glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(T)), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(T), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(T), (void*)12);
        g.count = GLsizei(v.size());
        glBindVertexArray(0);
    };
    letters(gText, tv);
    tv.clear();
    for (bool board : {true, false}) {  // names of shops stand upright on their fronts
        for (auto& s : w.signs) {
            if (s.board != board) continue;
            const float one = std::max(.1f, text.width(s.text, 1)), size = std::min(s.height * .78f, s.width / one),
                        W = one * size;
            text.glyphs(s.text, 0, [&](const Glyph& g, float pen) {
                if (g.w <= 0) return;
                auto P = [&](float x, float y) {
                    return s.p + s.along * (x * size - W / 2) + vec3(0, -y * size - size * .34f, 0);
                };
                const T q[4] = {{P(pen + g.x, g.y + g.h), g.u0, g.v1},
                                {P(pen + g.x + g.w, g.y + g.h), g.u1, g.v1},
                                {P(pen + g.x + g.w, g.y), g.u1, g.v0},
                                {P(pen + g.x, g.y), g.u0, g.v0}};
                for (int i : {0, 1, 2, 0, 2, 3}) tv.push_back(q[i]);
            });
        }
        if (board) boards = GLsizei(tv.size());
    }
    letters(gSign, tv);
}
void Renderer::layGround(World& w) {
    glActiveTexture(GL_TEXTURE0);
    const int N = SHEET_N;
    tGround = texLayers(GL_TEXTURE_2D_ARRAY, {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true}, N, N, 2);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    tClass = texLayers(GL_TEXTURE_2D_ARRAY, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false}, N, N, 2);
    tAux = texLayers(GL_TEXTURE_2D_ARRAY, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false}, N, N, 2);
    auto layer = [&](GLuint t, int k, const std::vector<uint8_t>& d) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, t);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, std::min(k, SHEET_WIDE), SHEETS[k].n, SHEETS[k].n, 1, GL_RGBA,
                        GL_UNSIGNED_BYTE, d.data());
    };
    for (int sheet = 0; sheet < SHEET_COUNT; sheet++) {  // the small ones go into a corner of the wide one
        const int N = SHEETS[sheet].n;
        const World::Ground& gr = w.grounds[size_t(sheet)];
        layer(tGround, sheet, gr.rgba);
        layer(tClass, sheet, gr.kind);
        std::vector<uint8_t> aux(size_t(N) * N * 4, 0);
        Raster<uint8_t> prov(N, gr.use.cell, 0, gr.use.mid);
        for (auto& b : w.buildings) {
            Poly p;
            for (auto& r : toPolys(inflate({toPath(b.fp)}, 1.6f, true)))
                prov.fill(r, [&](uint8_t& c, int, int) { c = std::max<uint8_t>(c, b.seen || b.landmark ? 255 : 128); });
        }
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) {
                const size_t k = size_t(j) * N + size_t(i);
                if (!prov.d[k]) continue;
                aux[k * 4 + 1] = uint8_t(clampv(w.ter.at(prov.centre(i, j)) / 2, 0.f, 255.f));
                aux[k * 4 + 2] = prov.d[k];
            }
        layer(tAux, sheet, aux);
        // where blades can grow, a cell wider than the shader needs it, and the same in larger squares
        std::vector<uint8_t> can(size_t(N) * N, 0), a(size_t(N) * N, 0);
        static const bool GREEN[] = {true,  true, true, true, false, true,  false,
                                     false, true, true, true, true,  false, true};
        for (size_t k = 0; k < can.size(); k++) {
            const uint8_t* g = &gr.kind[k * 4];
            const size_t c = g[0] & 15;
            can[k] = c < std::size(GREEN) && GREEN[c] && g[2] < 235 && g[3] < 235;
        }
        for (int j = 1; j + 1 < N; j++)
            for (int i = 1; i + 1 < N; i++) {
                const size_t k = size_t(j) * N + size_t(i);
                a[k] = can[k] | can[k - 1] | can[k + 1] | can[k - size_t(N)] | can[k + size_t(N)];
            }
        auto& levels = turf[sheet];
        levels = {a};
        for (int n = N / 2; levels.size() < 4; n /= 2) {
            std::vector<uint8_t> b(size_t(n) * size_t(n));
            const std::vector<uint8_t>& f = levels.back();
            for (int j = 0; j < n; j++)
                for (int i = 0; i < n; i++) {
                    const size_t k = size_t(j) * 2 * size_t(n) * 2 + size_t(i) * 2;
                    b[size_t(j) * size_t(n) + size_t(i)] =
                        f[k] | f[k + 1] | f[k + size_t(n) * 2] | f[k + size_t(n) * 2 + 1];
                }
            levels.push_back(std::move(b));
        }
    }
    glBindTexture(GL_TEXTURE_2D_ARRAY, tGround);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    tHgt = tex2D({GL_RG8, GL_RG, GL_UNSIGNED_BYTE, false}, Terrain::N, Terrain::N, w.heights.data());
    dropTex(tMini[0]);
    TexSpec small = RGBA8;
    small.mips = true;
    for (size_t k = 0; k < 2; k++) tMini[k] = tex2D(small, w.minis[k].n, w.minis[k].n, w.minis[k].rgba.data(), true);
}
void Renderer::farCountry(World& w) {
    constexpr int F = World::FAR_N;
    tFar = texLayers(GL_TEXTURE_2D_ARRAY, {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true}, F, F, 2);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    for (int k = 0; k < 2; k++)
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, F, F, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        w.farRGBA[size_t(k)].data());
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    w.farRGBA = {};
    w.grounds.clear();
    for (auto& m : w.minis) m.rgba = {};
    w.heights = {};
}

Renderer::Planes Renderer::planesOf(const mat4& m) {
    Planes o;
    for (int i = 0; i < 6; i++) {
        int r = i / 2;
        float s = i & 1 ? -1.f : 1.f;
        o.p[i] = {m.at(3, 0) + s * m.at(r, 0), m.at(3, 1) + s * m.at(r, 1), m.at(3, 2) + s * m.at(r, 2),
                  m.at(3, 3) + s * m.at(r, 3)};
        o.len[i] = length(vec3(o.p[i].x, o.p[i].y, o.p[i].z));
    }
    return o;
}
bool Renderer::Planes::holds(vec3 c, float r, bool skipNear) const {
    for (int i = 0; i < 6; i++)
        if (!(skipNear && i == 4) && p[i].x * c.x + p[i].y * c.y + p[i].z * c.z + p[i].w < -r * len[i]) return false;
    return true;
}
bool Renderer::Planes::sees(vec3 lo, vec3 hi, bool skipNear) const {
    for (int i = 0; i < 6; i++) {
        if (skipNear && i == 4) continue;
        const vec4& q = p[i];
        if (q.x * (q.x > 0 ? hi.x : lo.x) + q.y * (q.y > 0 ? hi.y : lo.y) + q.z * (q.z > 0 ? hi.z : lo.z) + q.w < 0)
            return false;
    }
    return true;
}
static vec3 cLo(const Chunk& c) { return {c.from.x, c.zlo, -c.to.y}; }
static vec3 cHi(const Chunk& c) { return {c.to.x, c.zhi, -c.from.y}; }
static float distBox(vec3 e, vec3 a, vec3 b) {
    const vec3 d(std::max(0.f, std::max(a.x - e.x, e.x - b.x)), std::max(0.f, std::max(a.y - e.y, e.y - b.y)),
                 std::max(0.f, std::max(a.z - e.z, e.z - b.z)));
    return length(d);
}
static float distBox(vec3 e, const Chunk& c) { return distBox(e, cLo(c), cHi(c)); }
static float farBox(vec3 e, const Chunk& c) {
    vec3 a = cLo(c), b = cHi(c),
         d(std::max(std::fabs(a.x - e.x), std::fabs(b.x - e.x)), std::max(std::fabs(a.y - e.y), std::fabs(b.y - e.y)),
           std::max(std::fabs(a.z - e.z), std::fabs(b.z - e.z)));
    return length(d);
}

// Phones leave out what is thinner than this share of a point of the picture.
constexpr float THIN = .4f;
struct Runs {
    std::vector<Range> r;
    void add(Range x) {
        if (!x.count) return;
        if (!r.empty() && r.back().first + r.back().count == x.first) r.back().count += x.count;
        else r.push_back(x);
    }
    size_t draw() const {
        size_t n = 0;
        for (auto& x : r) n += x.count / 3;
        drawRanges(r.data(), r.size());
        return n;
    }
};

void Renderer::common(const Program& p, const mat4& vp, vec3 eye, const Env& e, float time, float number) const {
    p.use();
    samplers(p);
    // Places are counted from the eye before they are turned: far from the library the numbers of a graphics chip are
    // too coarse for two coats of paint that lie a finger's breadth apart.
    mat4 near = vp;
    for (int i = 0; i < 4; i++) near.m[12 + i] += vp.m[i] * eye.x + vp.m[4 + i] * eye.y + vp.m[8 + i] * eye.z;
    p.set("uVP", near);
    p.set("uFrom", eye);
    p.set("uEye", eye);
    p.set("uEyeV", eye);
    p.set("uSun", light.dir);
    p.set("uSunCol", light.colour);
    glUniform3fv(p.loc("uSH"), 9, &sky.air.sh[0].x);
    // sunlit and shaded walls around, seen where the sky is hidden
    p.set("uWallE", vec3(.42f, .39f, .34f) *
                        (light.colour * (.2f * std::sqrt(std::max(0.f, 1 - light.dir.y * light.dir.y)) + .05f) +
                         sky.air.skyE * .45f));
    p.set("uTime", time);
    p.set("uTimeV", time);
    p.set("uWas", was);
    p.set("uTimeWas", timeWas);
    p.set("uNight", night);
    if (const int at = p.loc("uOpen"); at >= 0) glUniform4uiv(at, 3, shopLamps);
    p.set("uHome", hours::awake(e.hours));
    p.set("uFrame", number);
    p.set("uMode", e.source ? 1 : 0);
    p.set("uProbeOn", q.probe && cubeDone >= 6 ? 1.f : 0.f);
    p.set("uProbeFine", std::log2(float(q.cube) / 192));
    p.set("uProbeC", cubeEye);
    glUniformMatrix4fv(p.loc("uShM"), 5, GL_FALSE, shM[0].m);
    p.set("uMove", moving);
    p.set("uBeams", int(beamAt.size()));
    if (!beamAt.empty()) {
        glUniform4fv(p.loc("uBeamP"), GLsizei(beamAt.size()), &beamAt[0].x);
        glUniform4fv(p.loc("uBeamD"), GLsizei(beamTo.size()), &beamTo[0].x);
    }
    p.set("uShTexel", vec4{shTexel[0], shTexel[1], shTexel[2], shTexel[3]});
    if (post.plain) p.set("uHaze", vec4{q.post.haze, q.post.hazeBase, q.post.hazeThick, q.post.hazeGlow});
    glUniform3fv(p.loc("uTexAvg"), TEX_LAYERS, &texAvg[0].x);
}
static_assert(sizeof(Mover) == 48 && sizeof(Inst) == 32);
// Where to repeat the shape that is bound now: the things of a list from the `first` on. The shape remembers in `fed`
// from what kind of list it has been fed, for only the places of the list change.
enum Fed : uint8_t { FED_THINGS = 1, FED_MOVERS, FED_FOLK };
static void instPointers(uint8_t& fed, GLuint buf, uint32_t first, size_t each = sizeof(Inst)) {
    const Fed now = each > sizeof(Inst) ? FED_MOVERS : FED_THINGS;
    const GLuint last = now == FED_MOVERS ? 7 : 6;
    const bool fresh = std::exchange(fed, now) != now;
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    for (GLuint a = 5; a <= last; a++) {
        glVertexAttribPointer(a, 4, GL_FLOAT, GL_FALSE, GLsizei(each), (void*)(size_t(first) * each + (a - 5) * 16));
        if (!fresh) continue;
        glEnableVertexAttribArray(a);
        glVertexAttribDivisor(a, 1);
    }
    if (now == FED_MOVERS) return;
    if (fresh) glDisableVertexAttribArray(7);
#ifdef __EMSCRIPTEN__
    static bool told = false;  // a browser keeps it; elsewhere it is lost when a list has been drawn from
    if (std::exchange(told, true)) return;
#endif
    glVertexAttrib4f(7, 0, 0, 0, 1e9f);  // it does not move
}

// The axles, for the wheels, and what the dials show in the car of whoever drives; nobody can read them in the others.
static void exact(const Program& p, const Traffic::Guest& g) {
    p.set("uMine", vec4{g.pose.wheel, g.pose.nod, g.pose.sway, carFacts(g.type).knob.y});
    p.set("uLever", g.lever);
}
static void turn(const Program& p, CarType t, const Traffic::Guest* g = nullptr) {
    const CarFacts& f = carFacts(t);
    p.set("uAxle", vec4{f.front, f.rear, f.radius, f.track});
    p.set("uColumn", f.wheel);
    const float kmh = g ? std::fabs(g->v) * 3.6f : 0, revs = g ? g->revs : 850;
    p.set("uTurns", vec3(STEERING, revs / 8000 * 1.5f * PI, std::min(kmh / 220, 1.f) * 1.5f * PI));
    if (g) exact(p, *g);
}
void Renderer::pick(const World& w, const std::vector<int>& vis, const Planes& pl, vec3 eye, For use, float far) {
    static std::vector<Inst> by[I_COUNT][MODELS], pictures;
    for (auto& t : by)
        for (auto& l : t) l.clear();
    pictures.clear();
    static Runs far_;
    far_.r.clear();
    const bool dark = use == For::Shadow, mirror = use == For::Mirror;
    struct Kind {
        float reach, up, wide, cut[MODELS];  // size, height of the middle, half the width, where each level ends
        bool tree, car;
    };
    Kind kind[I_COUNT];
    for (int t = 0; t < I_COUNT; t++) {
        Kind& k = kind[t];
        k.tree = t < I_TREES;
        k.car = isCar(IT(t));
        k.reach = std::hypot(props[t].tall / 2, props[t].wide) * 1.08f + .3f;
        k.up = props[t].tall / 2;
        k.wide = props[t].wide;
        const float end = std::min(propRange(IT(t)), dark ? 420.f : 1e9f);
        std::fill(k.cut, k.cut + MODELS, 0.f);
        k.cut[4] = k.cut[5] = end;
        if (t == I_SHRUB) k.cut[0] = q.treeClose, k.cut[1] = q.treeNear, k.cut[2] = end;
        else if (k.tree) k.cut[0] = std::min(far, q.treeClose), k.cut[1] = std::min(far, q.treeNear), k.cut[2] = far;
        else if (k.car)
            k.cut[0] = dark ? 0 : q.carClose, k.cut[1] = q.carNear, k.cut[2] = q.carMid, k.cut[3] = q.afar,
            k.cut[4] = q.afar * 2.4f;
        else k.cut[0] = std::min(end, q.afar);
        if ((mirror || (dark && (t == I_BENCH || t == I_TOMB || far <= 0))) && t >= I_SHRUB) k.cut[2] = k.cut[5] = 0;
    }
    for (int c : vis) {
        const Chunk& ch = w.chunks[size_t(c)];
        const float nearest = distBox(eye, ch);
        const bool away = nearest * .92f > far;  // nothing but pictures of its trees
        if (away) far_.add(farTrees[size_t(c)]);
        for (int t = away ? I_SHRUB : 0; t < I_COUNT; t++) {
            const Range& r = ch.inst[size_t(t)];
            const Kind& k = kind[t];
            if (!r.count || (t >= I_SHRUB && nearest * .92f > k.cut[5])) continue;
            for (uint32_t i = r.first; i < r.first + r.count; i++) {
                const Inst& o = w.inst[i];
                const float s = k.car ? 1.f : o.s, h = o.p.x * .37f + o.p.z * .71f;
                // neighbours do not change their level at the same step
                const float d =
                    std::max(length(o.p - eye) * (.92f + .16f * (h - std::floor(h))), k.tree ? 0.f : asFrom);
                int l = 0;
                while (l < (k.tree ? 3 : MODELS - 1) && d >= k.cut[l]) l++;
                if (l > 2 && t >= I_SHRUB && d > k.cut[5]) continue;
                if (!pl.holds(o.p + vec3(0, k.up * s, 0), k.reach * s, dark)) continue;
                if (use == For::Picture &&
                    hidden.post(toMap(o.p), k.wide * s * 1.05f + .15f, o.p.y + k.up * 2.1f * s + .2f))
                    continue;
                std::vector<Inst>& to_ = l == 3 && t < I_SHRUB ? pictures : by[t][l];
                to_.push_back(o);
                if (k.tree) to_.back().a = 0, to_.back().b = float(t);
                // where the next model of a tree takes over both are drawn for a few metres, each a part of the dots
                if (!k.tree || use != For::Picture || l > 2) continue;
                const float to = k.cut[l], part = (d / to - .88f) / .12f;
                if (part < .02f) continue;
                by[t][l].back().a = std::min(part, .98f);
                if (l == 2 && t >= I_SHRUB) continue;
                std::vector<Inst>& on = l == 2 ? pictures : by[t][l + 1];
                on.push_back(o);
                on.back().a = -std::min(part, .98f);
                on.back().b = float(t);
            }
        }
    }
    static std::vector<Inst> all;
    all.clear();
    if (!dark) {  // the near ones first: they hide others, which then cost nothing
        auto sort = [&](std::vector<Inst>& v) {
            std::sort(v.begin(), v.end(),
                      [&](const Inst& a, const Inst& b) { return length(a.p - eye) < length(b.p - eye); });
        };
        for (int t = 0; t < I_TREES; t++)
            for (auto& v : by[t]) sort(v);
        sort(pictures);
    }
    auto put = [&](const std::vector<Inst>& v) {
        const Range r{uint32_t(all.size()), uint32_t(v.size())};
        all.insert(all.end(), v.begin(), v.end());
        return r;
    };
    for (int t = 0; t < I_COUNT; t++) {
        for (int l = 0; l < MODELS; l++) picked.lod[t][l] = put(by[t][l]);
    }
    picked.near = put(pictures);
    picked.far = far_.r;
    if (all.empty()) return;
    stream(bPick, all);
}
void Renderer::instances(const Program& p, bool shadow, int kinds) {
    p.set("uLod", vec2(0, 1e9f));
    for (int t = 0; t < kinds; t++)
        for (int l = 0; l < MODELS; l++) {
            const GpuMesh& g = props[t].lod[l];
            const Range& x = picked.lod[t][l];
            if (!g.vao || !x.count) continue;
            const bool tree = t < I_TREES, car = isCar(IT(t));
            if (car) turn(p, CarType(t - I_CARS));
            p.set("uKind", car ? 1 : t == I_VINE || t == I_HEDGE ? 2 : tree ? 3 : 0);
            p.set("uSway", tree && l < 2 && !shadow ? 1.f : 0.f);
            glBindVertexArray(g.vao);
            instPointers(g.fed, bPick, x.first);
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(x.count));
            drawn++;
            trisDrawn += size_t(g.count) / 3 * x.count;
        }
}
void Renderer::impostors(const Program& p) {
    p.set("uLod", vec2(0, 1e9f));
    vec2 box[I_SHRUB];
    for (int t = 0; t < I_SHRUB; t++) box[t] = props[t].box;
    glUniform2fv(p.loc("uBox"), I_SHRUB, &box[0].x);
    glBindVertexArray(vEmpty);
    auto draw = [&](GLuint from, const Range& x) {
        if (!x.count) return;
        instPointers(fedEmpty, from, x.first);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(x.count));
        drawn++;
        trisDrawn += 2 * x.count;
    };
    draw(bPick, picked.near);
    for (const Range& x : picked.far) draw(bFar, x);
}
// Grass round the camera, in squares of eight by eight plants: only those that lie in the picture and on a lawn.
void Renderer::lawn(const World& w, const Camera& c, const Planes& pl, const View& v, float height) {
    // many fine blades around the feet, fewer and wider ones farther out
    struct Field {
        int blades;
        vec4 field;
    };
    static const Field usual[] = {{12, {.145f, 0, 10.4f, .003f}}, {6, {.45f, 9.f, 50.f, .0075f}}},
                       best[] = {{14, {.115f, 0, 11.2f, .0026f}},
                                 {7, {.38f, 10.f, 53.f, .0065f}},
                                 {4, {.95f, 50.f, 122.f, .02f}}};
    const vec3 look = c.dir();
    const vec2 ahead = normalize(vec2(look.x, -look.z) + vec2(1e-5f, 0)), here = toMap(c.eye);
    pGrass.set("uLook", vec4{ahead.x, ahead.y, look.y < -.8f ? 1e3f : 1.f + height * 1.2f, v.pixel});
    glBindVertexArray(vEmpty);
    std::vector<vec2> tiles;
    for (int k = 0; k < (q.level > 1 ? 3 : 2); k++) {
        const Field& g = q.level > 1 ? best[k] : usual[k];
        const float T = g.field.x * 8, half = T / 2 * 1.42f;
        const int R = int(std::ceil(g.field.z / T)), i0 = int(std::floor(here.x / T)), j0 = int(std::floor(here.y / T));
        auto grows = [&](vec2 a, vec2 b) {
            const int sheet = sheetAt(a) == sheetAt(b) ? sheetAt(a) : SHEET_WIDE;
            const float half = SHEETS[sheet].half();
            size_t level = 0;
            while (level < 3 && SHEETS[sheet].cell * float(1 << level) < T * .7f) level++;
            const float cell = SHEETS[sheet].cell * float(1 << level);
            a = a - SHEETS[sheet].mid, b = b - SHEETS[sheet].mid;
            const int N = SHEETS[sheet].n >> level, x0 = std::max(0, int((a.x + half) / cell)),
                      x1 = std::min(N - 1, int((b.x + half) / cell)), y0 = std::max(0, int((a.y + half) / cell)),
                      y1 = std::min(N - 1, int((b.y + half) / cell));
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++)
                    if (turf[sheet][level][size_t(y) * size_t(N) + size_t(x)]) return true;
            return false;
        };
        tiles.clear();
        for (int j = -R; j <= R; j++)
            for (int i = -R; i <= R; i++) {
                const vec2 a(float(i0 + i) * T, float(j0 + j) * T), mid = a + vec2(T / 2, T / 2);
                const float d = length(mid - here);
                if (d - half > g.field.z || d + half < g.field.y ||
                    !grows(a - vec2(.3f, .3f), a + vec2(T + .3f, T + .3f)))
                    continue;
                if (!pl.holds(toWorld(mid, w.ter.at(mid) + .6f), half + 1.4f)) continue;
                tiles.push_back({float((i0 + i) * 8), float((j0 + j) * 8)});
            }
        if (tiles.empty()) continue;
        stream(bTile, tiles);
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, sizeof(vec2), nullptr);
        glVertexAttribDivisor(5, 1);
        pGrass.set("uBlades", g.blades);
        pGrass.set("uField", g.field);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 64 * g.blades * 15, GLsizei(tiles.size()));
        drawn++;
        trisDrawn += tiles.size() * size_t(64 * g.blades * 5);
    }
}

std::vector<std::pair<float, int>> Renderer::around(const World& w, vec3 eye, float reach) {
    ordered.resize(w.chunks.size(), 0);
    weight.resize(w.chunks.size(), 0);
    std::vector<std::pair<float, int>> out;
    for (size_t c = 0; c < w.chunks.size(); c++) {
        const Chunk& k = w.chunks[c];
        if (!k.used || (k.buildings.empty() && k.lots.empty() && k.fences.empty())) continue;
        if (const float d = distBox(eye, k); d < reach) out.push_back({d, int(c)});
    }
    std::sort(out.begin(), out.end());
    return out;
}
// To a phone the shapes of a square go in small pieces, one with each picture: some of them are ten megabytes.
void Renderer::send() {
    constexpr size_t PIECE = 384 << 10;
    if (going.first < 0) {
        if (!tray.take(going)) return;
        if (made.count(going.first)) return void(going.first = -1);
        sent = 0;
        onWay = makeRoom(going.second.m);
        return;
    }
    if (!sendPart(onWay, going.second.m, sent, PIECE)) return;
    keep(going.first, going.second, std::exchange(onWay, GpuMesh()));
    going = {-1, Cut()};
}
void Renderer::keep(int chunk, Cut& c, GpuMesh there) {
    GpuMesh& g = made[chunk];
    if (g.vao) return freeMesh(there);
    g = there.vao ? std::move(there) : makeMesh(c.m);
    g.in = std::move(c.in);
    g.count -= GLsizei(c.clear);
    g.glass = GLsizei(c.clear);
    g.used = frame;
    g.bytes = c.m.v.size() * sizeof(Vertex) + c.m.i.size() * 4;
    madeBytes += g.bytes;
    weight[size_t(chunk)] = uint32_t(g.bytes);
}
// Parts are taken one after the other, the nearest first. `before` adds up what they need: true while there is room for
// all of them. Whatever lies further out is not even begun, or it would push out what is closer, which would be made
// again at once, and so on without end.
bool Renderer::fits(int chunk, size_t& before) const {
    return (before += weight[size_t(chunk)] ? weight[size_t(chunk)] : LIGHT ? 3u << 20 : 6u << 20) <= q.room();
}
size_t Renderer::prepare(const World& w, vec3 eye) {
    auto want = around(w, eye, q.detail + (q.level < 1 ? 0.f : 90.f));
    size_t sum = 0, n = 0;
    middle = eye;
    while (n < want.size() && fits(want[n].second, sum)) n++;
    want.resize(n);
    want.erase(std::remove_if(want.begin(), want.end(), [&](auto& k) { return made.count(k.second) > 0; }), want.end());
    std::vector<Cut> m(want.size());
    parallel(int(want.size()), [&](int k) {
        Cut& c = m[size_t(k)];
        for (size_t part = 0; w.detailPart(want[size_t(k)].second, part, c.m); part++) {}
        c.clear = c.m.glassLast();
        c.in = c.m.squares(c.m.i.size() - c.clear, 16);
        if (LIGHT) thickFirst(c.m, c.in);
    });
    for (size_t k = 0; k < want.size(); k++) {
        ordered[size_t(want[k].second)] = 1;
        keep(want[k].second, m[k]);
        m[k] = {};
    }
    return madeBytes;
}
Chore Renderer::next(const World& w, vec3 eye) {
    // as far ahead as somebody gets while a few of them are made
    size_t sum = 0;
    middle = eye;
    for (auto& [d, c] : around(w, eye, q.detail + (LIGHT ? 30.f : q.level < 1 ? 60.f : 260.f))) {
        if (!fits(c, sum)) return nullptr;
        if (std::exchange(ordered[size_t(c)], 1)) continue;
        return [this, &w, c = c, part = size_t(0), last = 0, m = std::make_shared<Cut>()]() mutable {
            if (!last) last = !w.detailPart(c, part++, m->m);  // and then some steps to sort what has been made
            else if (last == 1) last++, m->clear = m->m.glassLast();
            else if (last == 2) last++, part = 0, m->in = m->m.squares(m->m.i.size() - m->clear, 16);
            else if (LIGHT && part < m->in.size()) {
                size_t to = part;  // a page does this between two pictures: only so much at once
                for (size_t n = 0; to < m->in.size() && n < 6000 * 3; to++) n += m->in[to].count;
                thickFirst(m->m, m->in, part, to);
                part = to;
            } else {
                tray.put({c, std::move(*m)});
                return false;
            }
            return true;
        };
    }
    return nullptr;
}

void Renderer::updateDetail(const World& w, vec3 eye, float ground, bool all) {
    const float R = eye.y - ground > q.detail ? 0 : q.detail;
    if (all) prepare(w, eye);
    if (LIGHT) send();
    std::pair<int, Cut> t;
    for (size_t sent = madeBytes; !LIGHT && madeBytes - sent < 6u << 20 && tray.take(t);) keep(t.first, t.second);
    auto changed = [&](float away) {  // the shadows of that place are due again, in the squares that reach so far
        for (int k = 0; k < CLOSE; k++)
            if (away < squares[k].radius * 2 + 80) squares[k].stamp = 0;
    };
    for (auto& [d, c] : around(w, eye, R)) {
        const auto g = made.find(c);
        if (g == made.end()) continue;
        g->second.used = frame;
        if (detail.insert({c, g->second}).second) changed(d);
        else detail[c].used = frame;
    }
    for (auto i = detail.begin(); i != detail.end();) {
        if (i->second.used + 90 < frame) {
            changed(distBox(eye, w.chunks[size_t(i->first)]));
            i = detail.erase(i);
        } else ++i;
    }
    // what lies farthest away makes room
    while (madeBytes > q.room()) {
        auto old = made.end();
        float most = 0;
        for (auto i = made.begin(); i != made.end(); ++i)
            if (const float d = distBox(middle, w.chunks[size_t(i->first)]); d > most) most = d, old = i;
        if (old == made.end()) break;
        if (detail.erase(old->first)) changed(distBox(eye, w.chunks[size_t(old->first)]));
        madeBytes -= old->second.bytes;
        ordered[size_t(old->first)] = 0;
        freeMesh(old->second);
        made.erase(old);
    }
}

void Renderer::shadows(const World& w, const Camera& c, float ground, bool all) {
    const vec3 L = light.dir, up = std::fabs(L.y) > .98f ? vec3(0, 0, -1) : vec3(0, 1, 0);
    if (light.colour.y < .0004f) return;
    const float h = std::max(2.f, c.eye.y - ground);
    float r = 27;
    while (r < h * 1.5f) r *= 1.6f;
    const mat4 V = lookDir({0, 0, 0}, -L, up);
    const Easel old = drawnInto();
    int budget = all ? 4 : LIGHT ? 1 : 2;  // so many squares are drawn for one picture
    bool begun = false;
    // A phone has only one square less: drawing the third again and again while somebody walks took it too long.
    constexpr int LAST = LIGHT ? 2 : 3;
    if (LIGHT) {
        shM[3] = mat4();
        shM[3].m[0] = 0, shM[3].m[12] = 9;  // nothing lies in there
    }
    for (int k = 0; k <= LAST; k++, r *= LIGHT ? 4.6f : k == 3 ? 6.f : 3.9f) {
        const bool whole = r > 1100 || k == LAST;
        const float rad = whole ? MODEL_RADIUS + 40 : r;
        vec3 mid = whole ? vec3(0, w.ter.lo + 60, 0) : vec3(c.eye.x, ground + std::min(h, 12.f) * .5f, c.eye.z);
        const float step = rad * (LIGHT ? .18f : .12f);
        vec4 m = V.mul(mid);
        if (!whole) {
            m.x = std::round(m.x / step) * step;
            m.y = std::round(m.y / step) * step;
            m.z = std::round(m.z / step) * step;
        }
        const vec3 at(m.x, m.y, m.z);
        Square& s = squares[k];
        // the widest one shows everything that throws a shadow, so it takes its time while the clock runs
        const bool fresh = s.radius == rad && length(s.centre - at) < .01f && s.stamp &&
                           length(s.sun - L) < (k == LAST ? .002f : .00045f);
        if (fresh || (budget <= 0 && s.radius > 0)) continue;
        budget--;
        s.radius = rad;
        s.centre = at;
        s.stamp = 1;
        s.sun = L;
        if (!begun) {
            begun = true;
            drawInto(fShadow);
            setView(0, 0, q.shadow, q.shadow);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1.4f, 2);
            const GLenum none = GL_NONE;
            glDrawBuffers(1, &none);
            glReadBuffer(GL_NONE);
            bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, 0);
            bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, 0);
        }
        const float ext = rad + 420;
        shM[k] = ortho(m.x - rad, m.x + rad, m.y - rad, m.y + rad, -m.z - ext, -m.z + rad + 60) * V;
        shTexel[k] = 2 * rad / q.shadow;
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tShadow, 0, k);
        glClear(GL_DEPTH_BUFFER_BIT);
        Planes pl = planesOf(shM[k]);
        std::vector<int> vis;
        for (size_t i = 0; i < w.chunks.size(); i++)
            if (w.chunks[i].used && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i]), true)) vis.push_back(int(i));
        const float dot_ = 2 * rad / float(q.shadow);  // of the picture of shadows, metres
        const bool close = !whole && rad < 160;
        // Things need not be finer than they would be for an eye that sees dots as large as these.
        asFrom = LIGHT ? dot_ / .0013f : 0;
        pick(w, vis, pl, c.eye, For::Shadow, !close ? 0 : LIGHT && rad > 100 ? .01f : q.treeMid);
        asFrom = 0;
        pSha.use();
        samplers(pSha);
        pSha.set("uVP", shM[k]);
        // close by with every window sill, as it stands in the picture, further out the simple houses
        const bool fine = k < CLOSE && !whole;
        const float least = (dot_ > .1f ? 1 : THIN) * dot_;  // narrower things show there only close by
        Runs st;
        auto reach = [&](Runs& to, const std::vector<Slice>& in) {
            for (const Slice& p : in)
                if (pl.sees(p.lo, p.hi, true)) to.add({p.first, LIGHT ? enough(p.upTo, least) : p.count});
        };
        auto all_ = [&](const Range& r, const Whole& o) { st.add(LIGHT ? Range{o.first, enough(o.upTo, least)} : r); };
        for (int i : vis) {
            const Chunk& b = w.chunks[size_t(i)];
            if (whole) all_(b.always, b.alwaysAll);
            else reach(st, b.alwaysIn);
            if (fine && detail.count(i)) continue;
            if (whole) all_(b.far, b.farAll);
            else reach(st, b.farIn);
        }
        glBindVertexArray(gStat.vao);
        trisDrawn += st.draw();
        for (int i : vis) {
            const auto d = fine ? detail.find(i) : detail.end();
            if (d == detail.end()) continue;
            Runs near;
            reach(near, d->second.in);
            glBindVertexArray(d->second.vao);
            trisDrawn += near.draw();
        }
        if (close) {
            pShaI.use();
            samplers(pShaI);
            pShaI.set("uVP", shM[k]);
            pShaI.set("uEyeV", c.eye);
            instances(pShaI, true);
        }
        pShaImp.use();
        samplers(pShaImp);
        pShaImp.set("uVP", shM[k]);
        pShaImp.set("uEyeV", c.eye);
        pShaImp.set("uCamF", -L);
        pShaImp.set("uOrtho", 1);
        impostors(pShaImp);
    }
    if (!begun) return;
    glDisable(GL_POLYGON_OFFSET_FILL);
    goBack(old);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, tShadow);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, tShadow);
}

void Renderer::populate(const World& w, const Camera& c, const Env& e) {
#if !VV_ALONE
    if (std::exchange(peopled, true)) return;
    early = std::thread([this, &w, c, e] {
        traffic.build(w);
        walkers.build(w, people);
        if (e.traffic) go(w, c, e, 0, 1 / 60.f, false);
    });
#endif
}
void Renderer::allThere() {
#if !VV_ALONE
    if (early.joinable()) early.join();
#endif
}
void Renderer::pass(const World& w, const Camera& c, const Env& e, float time, float dt) {
    allThere();
    go(w, c, e, time, dt, false);
}
void Renderer::go(const World& w, const Camera& c, const Env& e, float time, float dt, bool still) {
    const vec2 me = toMap(c.eye);
    const float height = std::max(.5f, c.eye.y - w.ter.at(me));
    if (!e.traffic) return traffic.alone();
    traffic.step(w, c.eye, height, e.hours, dt, still, walkers.crossing);
    walkers.step(w, {c.eye, height, e.hours, time, dt, e.month, q.crowd, e.onFoot ? &me : nullptr, still},
                 traffic.bodies);
}

// Moves cars and people and draws what they shade.
void Renderer::drivers(const World& w, const Camera& c, const Env& e, float ground, float height, float time, float dt,
                       bool still) {
    moving = 0;
    beamAt.clear();
    beamTo.clear();
    for (auto& t : moved)
        for (auto& r : t) r = {};
    for (auto& r : shade) r = {};
    for (auto& a : shown)
        for (auto& f : a)
            for (auto& r : f) r = {};
    if (!e.traffic && !traffic.guest.on) return;
    allThere();
    go(w, c, e, time, dt, still);
    const float rad = 38;
    const vec3 d = c.dir(), at(c.eye.x + d.x * 27, ground, c.eye.z + d.z * 27);
    const Planes pl = planesOf(viewProj);
    std::vector<Mover> v;
    bool near = false;
    for (int t = 0; t < CAR_TYPES; t++) {
        const float reach = std::hypot(props[I_CARS + t].wide, 1.8f) + .4f;
        for (int l = 0; l <= MODELS; l++) {  // each level of the picture, then whatever throws a shadow there
            Range& r = l < MODELS ? moved[t][l] : shade[t];
            r.first = uint32_t(v.size());
            for (auto& i : traffic.cars[t]) {
                const float away = length(i.p - c.eye),
                            close = traffic.guest.on && t == Traffic::OWN && &i == &traffic.cars[t][0] && !q.carFrom(t)
                                        ? std::max(q.carClose, 16.f)
                                        : q.carClose;
                const int level = away < close           ? 0
                                  : away < q.carNear     ? 1
                                  : away < q.carMid      ? 2
                                  : away < q.afar        ? 3
                                  : away < q.afar * 2.4f ? 4
                                                         : 5;
                if (l < MODELS ? level != l || !pl.holds(i.p + vec3(0, .8f, 0), reach + 1) ||
                                     hidden.post(toMap(i.p), reach, i.p.y + 4)
                               : std::fabs(i.p.x - at.x) > rad * 1.6f || std::fabs(i.p.z - at.z) > rad * 1.6f)
                    continue;
                v.push_back(i);
            }
            r.count = uint32_t(v.size()) - r.first;
            near |= l == MODELS && r.count > 0;
        }
    }
    if (!v.empty()) stream(bMove, v);
    if (night > .02f && q.level > 0) {  // the nearest cars light up the road ahead
        std::vector<std::pair<float, const Mover*>> lit;
        for (auto& t : traffic.cars)
            for (auto& i : t)
                if (const float away = length(i.p + vec3(std::cos(i.yaw), 0, -std::sin(i.yaw)) * 12.f - c.eye);
                    away < 140)
                    lit.push_back({away, &i});
        std::sort(lit.begin(), lit.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < std::min<size_t>(lit.size(), 6); k++) {
            const Mover& i = *lit[k].second;
            const vec3 d(std::cos(i.yaw), 0, -std::sin(i.yaw)), at_ = i.p + d * 2.1f + vec3(0, .66f, 0);
            beamAt.push_back({at_.x, at_.y, at_.z, 170.f});
            beamTo.push_back({d.x, -(i.a * d.x + i.b * d.z) - .012f, d.z, 0});
        }
    }
    // somebody sits at the wheel
    if (!e.traffic)
        for (auto& f : walkers.shown) f.clear();
    for (auto& b : traffic.bodies) {
        const Mover& i = traffic.cars[b.type][size_t(b.number)];
        const float close = traffic.guest.on && !b.number && b.type == Traffic::OWN ? 16 : 0;
        if (b.empty || q.carFrom(b.type) || length(i.p - c.eye) > std::max(q.carClose, close) * 1.15f) continue;
        std::vector<size_t> grown;
        for (size_t f = 0; f < people.figures.size(); f++)
            if (!people.figures[f].child) grown.push_back(f);
        if (grown.empty()) break;
        const bool own = close > 0 && driver >= 0;
        const size_t who = own ? size_t(driver) : grown[size_t(b.who * 7919) % grown.size()];
        const Figure& f = people.figures[who];
        const CarFacts& facts = carFacts(b.type);
        const vec3 s = facts.seat;
        const float cs = std::cos(i.yaw), sn = std::sin(i.yaw), x = cs * s.x + sn * s.z, z = cs * s.z - sn * s.x,
                    size = looksOf(f, b.who).size;
        Shown o;
        o.p = i.p + vec3(x, s.y - (i.a * x + i.b * z), z);
        o.yaw = i.yaw + PI / 2;
        o.seed = b.who;
        o.pose.now = {people.of(f.woman, SITTING)[0], time / 40 + b.who};
        o.pose.drives = true;
        o.pose.stoop = -.08f;
        o.pose.wheel = vec3(0, facts.wheel.y - s.y, facts.wheel.x - s.x) / size;
        o.pose.rim = facts.rim / size;
        o.pose.steers = clampv(-b.wheel * STEERING, -1.1f, 1.1f);
        o.eyes = b.own;
        if ((o.pose.own = own)) {  // it leans on its springs with the car, as the shader has it
            o.pose.stoop = -.2f;
            const CarPose& pose = traffic.guest.pose;
            o.p.y += s.z * pose.sway - s.x * pose.nod;
            const float k = 1 / std::max(.3f, 1 - .5f * (i.a * i.a + i.b * i.b));
            climbs = {-pose.nod - (i.a * cs - i.b * sn) * k, -pose.sway + (i.a * sn + i.b * cs) * k};
            since = dt;
        }
        if (i.was.yaw < 1e8f) o.was = {o.p + i.was.p - i.p, i.was.yaw + PI / 2};
        walkers.shown[who].push_back(o);
    }
    const bool dark = q.soft && light.colour.y >= .0004f && height <= 45;
    crowd(c, at, dark ? rad * 1.5f : 0);
    if (!dark) return;
    for (auto& f : shown[1])
        for (auto& r : f) near |= r.count > 0;
    near |= own.count > 0;
    if (!near) return;
    const vec3 L = light.dir, up = std::fabs(L.y) > .98f ? vec3(0, 0, -1) : vec3(0, 1, 0);
    const mat4 V = lookDir({0, 0, 0}, -L, up);
    const vec4 m = V.mul(at);
    shM[4] = ortho(m.x - rad, m.x + rad, m.y - rad, m.y + rad, -m.z - 90, -m.z + 90) * V;
    const Easel old = drawnInto();
    drawInto(fShadow);
    setView(0, 0, q.shadow, q.shadow);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, 0);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, 0);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tShadow, 0, 4);
    glClear(GL_DEPTH_BUFFER_BIT);
    pShaI.use();
    samplers(pShaI);
    pShaI.set("uVP", shM[4]);
    pShaI.set("uEyeV", c.eye);
    movers(pShaI, true);
    pFolkDark.use();
    samplers(pFolkDark);
    pFolkDark.set("uVP", shM[4]);
    person(pFolkDark, true);
    goBack(old);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, tShadow);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, tShadow);
    moving = 1;
}
// Sorts the people by how closely they are looked at, leaves out those nobody sees, and moves the bones of the others.
struct FolkInst {  // 64 bytes: feet and direction, row of the bones, size, width, number; where it was; colours
    vec3 p;
    float yaw, row, size, wide, seed;
    Was was;
    uint8_t dye[4][4];
};
static_assert(sizeof(FolkInst) == 64);
void Renderer::crowd(const Camera& c, vec3 shadowAt, float shadowReach) {
    const Planes pl = planesOf(viewProj);
    std::vector<FolkInst> all, self;
    std::vector<std::array<std::vector<FolkInst>, 6>> by(people.figures.size());
    std::swap(bones, before.bones);
    std::swap(before.now, before.was);
    bones.clear();
    before.now.clear();
    int row = 0;
    for (size_t f = 0; f < by.size(); f++)
        for (auto& o : walkers.shown[f]) {
            const float d = length(o.p + vec3(0, 1, 0) - c.eye);
            const bool seen = pl.sees(o.p - vec3(.9f, .3f, .9f), o.p + vec3(.9f, 2.1f, .9f)) &&
                              !hidden.post(toMap(o.p), .9f, o.p.y + 2.1f),
                       dark = std::max(std::fabs(o.p.x - shadowAt.x), std::fabs(o.p.z - shadowAt.z)) <= shadowReach;
            if ((!seen && !dark) || row >= CROWD) continue;
            const Figure& fig = people.figures[f];
            Looks l = looksOf(fig, o.seed);
            if (o.pose.own) l.size = l.wide = 1, std::memset(l.dye, 0, 12), std::memset(l.dye[3], 128, 3);
            FolkInst i;
            i.p = o.p;
            i.yaw = o.yaw;
            i.row = float(row++);
            i.size = l.size;
            i.wide = l.wide;
            i.seed = o.eyes ? -1 : o.seed;
            i.was = o.was;
            std::memcpy(i.dye, l.dye, sizeof i.dye);
            bones.resize(size_t(row) * BONES * 12);
            people.pose(fig, o.pose, &bones[size_t(row - 1) * BONES * 12]);
            uint32_t own;
            std::memcpy(&own, &o.seed, 4);
            before.now[uint64_t(f) << 32 | own] = row - 1;
            if (o.pose.own && row + 2 <= CROWD) {  // the arms take the next two lines
                bones.resize(size_t(row + 2) * BONES * 12);
                atWheel(&bones[size_t(row - 1) * BONES * 12]);
                self = {i, i};
                self[1].row = float(row);
                for (uint64_t k : {1, 2}) before.now[k << 48] = row++;
                continue;
            }
            if (seen) by[f][d < q.folkClose ? 0 : d < q.folkNear ? 1 : 2].push_back(i);
            if (dark) by[f][d < 22 ? 4 : 5].push_back(i);
        }
    for (int s = 0; s < 2; s++)
        for (size_t f = 0; f < by.size(); f++)
            for (size_t l = 0; l < 3; l++) {
                const auto& some = by[f][size_t(s) * 3 + l];
                shown[s][f][l] = {uint32_t(all.size()), uint32_t(some.size())};
                all.insert(all.end(), some.begin(), some.end());
            }
    own = {uint32_t(all.size()), uint32_t(self.size())};
    all.insert(all.end(), self.begin(), self.end());
    if (all.empty()) return;
    stream(bFolk, all);
    movesAt = (movesAt + 1) % 3;
    holdTex(T_MOVES, GL_TEXTURE_2D, tMoves[movesAt]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tMoves[movesAt]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, BONES * 3, row, GL_RGBA, GL_FLOAT, bones.data());
    if (post.plain) return;
    std::vector<float>& old =
        before.lines;  // how everybody stood in the picture before, or stands now if nobody saw them then
    old = bones;
    for (auto& [who, line] : before.now)
        if (const auto was = before.was.find(who); was != before.was.end())
            std::memcpy(&old[size_t(line) * BONES * 12], &before.bones[size_t(was->second) * BONES * 12], BONES * 48);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, CROWD, BONES * 3, row, GL_RGBA, GL_FLOAT, old.data());
}
void Renderer::person(const Program& p, bool shadow) {
    auto draw = [&](const GpuMesh& g, const Range& r, size_t f, bool thin) {
        const GLsizei from = thin ? g.count - g.glass : 0, n = thin ? g.glass : g.count - g.glass;
        if (!r.count || !n) return;
        if (!shadow) {
            const Figure& w = people.figures[f];
            p.set("uFigure", float(f));
            p.set("uMean", vec3(w.mean[0], w.mean[1], w.mean[2]));
        }
        glBindVertexArray(g.vao);
        glBindBuffer(GL_ARRAY_BUFFER, bFolk);
        const GLsizei each = sizeof(FolkInst);
        const size_t first = size_t(r.first) * sizeof(FolkInst);
        const bool fresh = std::exchange(g.fed, FED_FOLK) != FED_FOLK;
        auto point = [&](GLuint a, GLenum type, GLboolean norm, size_t at) {
            glVertexAttribPointer(a, 4, type, norm, each, (void*)(first + at));
            if (!fresh) return;
            glEnableVertexAttribArray(a);
            glVertexAttribDivisor(a, 1);
        };
        for (GLuint k = 0; k < 3; k++) point(5 + k, GL_FLOAT, GL_FALSE, k * 16);
        for (GLuint k = 0; k < 4; k++) point(9 + k, GL_UNSIGNED_BYTE, GL_TRUE, 48 + k * 4);
        glDrawElementsInstanced(GL_TRIANGLES, n, GL_UNSIGNED_SHORT, (void*)(size_t(from) * 2), GLsizei(r.count));
        drawn++;
        trisDrawn += size_t(n) / 3 * r.count;
    };
    for (int thin = 0; thin < 2; thin++) {  // strands of hair and glasses have gaps to look through
        if (!shadow) p.set("uThin", thin);
        for (size_t f = 0; f < people.figures.size(); f++)
            for (int l = 0; l < 3; l++) draw(folk[f][l], shown[shadow][f][l], f, thin);
        if (own.count) draw(gTorso, {own.first, 1}, size_t(driver), thin);
    }
    if (!own.count) return;
    if (!shadow) {
        p.set("uThin", 0);
        bindTex(T_FOLK, GL_TEXTURE_2D_ARRAY, tArms);
        if (tArmsN) bindTex(T_FOLKN, GL_TEXTURE_2D_ARRAY, tArmsN);
    }
    draw(gArms, {own.first + 1, 1}, 0, false);
    if (shadow) return;
    bindTex(T_FOLK, GL_TEXTURE_2D_ARRAY, tFolk);
    if (tArmsN) bindTex(T_FOLKN, GL_TEXTURE_2D_ARRAY, tFolkN);
}
// The driver of the visitor's own car: `body` has the bones of a figure whose arms are to be found, for two lines
// behind it.
void Renderer::atWheel(float* body) {
    const Traffic::Guest& g = traffic.guest;
    const CarFacts& car = carFacts(g.type);
    const Figure& f = people.figures[size_t(driver)];
    auto seen = [&](vec3 p) { return vec3(car.seat.z - p.z, p.y - car.seat.y, p.x - car.seat.x); };  // from the hips
    Arms::Seat s;
    s.wheel = seen(car.wheel);
    s.rim = car.rim;
    s.knob = seen(car.knob + vec3(g.lever.x, 0, g.lever.y));
    for (int k = 0; k < 2; k++) {
        const size_t b = k ? B_ARM_R : B_ARM_L;
        const float* m = body + b * 12;
        const vec3 p = f.pivot[b];
        s.shoulder[k] = {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7],
                         m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
    }
    float* to = body + BONES * 12;
    std::memset(to, 0, BONES * 24 * sizeof(float));
    arms.pose(s, g.hold, since, to);
    // what the body has of them goes along
    for (int k = 0; k < 2; k++)
        for (auto [b, a] : {std::pair<int, int>{k ? B_ARM_R : B_ARM_L, Arms::UPPER},
                            {k ? B_FORE_R : B_FORE_L, Arms::FORE},
                            {k ? B_HAND_R : B_HAND_L, Arms::HAND}}) {
            float* m = body + b * 12;
            std::memcpy(m, to + (k * Arms::EACH + a) * 12, 48);
            for (int r = 0; r < 3; r++) m[r * 4 + 3] -= m[r * 4 + 1] * Arms::MIDDLE;
        }
    for (int b = 0; b < BONES * 3; b++) {
        float* m = body + b * 12;
        for (int c = 0; c < 4; c++) m[4 + c] += climbs.x * m[8 + c] + climbs.y * m[c];
    }
}
vec2 Renderer::around(vec2 p, float r, bool driving) const {
    for (size_t k = driving && traffic.guest.on ? 1 : 0; k < traffic.bodies.size(); k++) {  // the first is one's own
        const Traffic::Body& c = traffic.bodies[k];
        const vec2 q = p - c.p;
        const float a = dot(q, c.d), s = cross(c.d, q), x = std::fabs(a) - c.half, y = std::fabs(s) - c.wide;
        if (x > r || y > r) continue;
        const vec2 along = c.d * (a < 0 ? -1.f : 1.f), beside = perpL(c.d) * (s < 0 ? -1.f : 1.f);
        if (x > 0 && y > 0) {
            const float l = std::hypot(x, y);
            if (l < r) p += (along * x + beside * y) * ((r - l) / std::max(l, 1e-3f));
        } else if (x > y) p += along * (r - x);
        else p += beside * (r - y);
    }
    for (size_t i = 0; i < walkers.here.size(); i++) {
        const vec2 q = p - walkers.here[i].p;
        const float l = length(q), need = r + walkers.here[i].r;
        if (i != walkers.self && l < need) p += (l > 1e-3f ? q / l : vec2(1, 0)) * (need - l);
    }
    return p;
}
float Renderer::crowns(const World& w, vec2 p, float r) const {
    float top = -1e9f;
    for (const Chunk& c : w.chunks) {
        const float R = r + 12;
        if (!c.used || p.x < c.lo.x - R || p.x > c.hi.x + R || p.y < c.lo.y - R || p.y > c.hi.y + R) continue;
        for (size_t t = 0; t < size_t(I_TREES); t++)
            for (uint32_t i = c.inst[t].first, end = i + c.inst[t].count; i < end; i++)
                if (const Inst& o = w.inst[i]; length(toMap(o.p) - p) < r + props[t].wide * o.s)
                    top = std::max(top, o.p.y + props[t].tall * o.s);
    }
    return top;
}
float Renderer::covered(vec2 p) const {
    float h = 0;
    for (size_t k = traffic.guest.on ? 1 : 0; k < traffic.bodies.size(); k++) {
        const Traffic::Body& c = traffic.bodies[k];
        const vec2 q = p - c.p;
        if (carFacts(c.type).height > 1.9f && std::fabs(dot(q, c.d)) < c.half + .3f &&
            std::fabs(cross(c.d, q)) < c.wide + .3f)
            h = std::max(h, carFacts(c.type).height);
    }
    return h;
}
void Renderer::movers(const Program& p, bool shadow) {
    p.set("uKind", 1);
    p.set("uSway", 0.f);
    p.set("uLod", vec2(0, 1e9f));
    for (int t = 0; t < CAR_TYPES; t++) {
        turn(p, CarType(t), t == Traffic::OWN && traffic.guest.on ? &traffic.guest : nullptr);
        for (int l = shadow ? 1 : 0; l < (shadow ? 2 : MODELS); l++) {
            const GpuMesh& g = props[I_CARS + t].lod[l];
            const Range& r = shadow ? shade[t] : moved[t][l];
            if (!g.vao || !r.count) continue;
            glBindVertexArray(g.vao);
            instPointers(g.fed, bMove, r.first, sizeof(Mover));
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(r.count));
            drawn++;
            trisDrawn += size_t(g.count) / 3 * r.count;
        }
    }
}
// The windows of the cars close by: what lies behind them has been drawn, they darken it and mirror the street.
void Renderer::panes(const World& w, const Camera& c, const Env& e, const View& v, float time) {
    glBlendFuncSeparate(GL_ONE, GL_SRC_ALPHA, GL_ZERO, GL_ONE);
    common(pRail, v.moved, c.eye, e, time, 0);  // balustrades of glass, on balconies and before terraces
    const Planes pl = planesOf(v.moved);
    Runs far;
    for (size_t i = 0; i < w.chunks.size(); i++) {
        const Chunk& k = w.chunks[i];
        if (!k.used || !pl.sees(cLo(k), cHi(k))) continue;
        far.add(k.glass);
        const auto d = detail.find(int(i));
        if (d == detail.end() || !d->second.glass) continue;
        glBindVertexArray(d->second.vao);
        glDrawElements(GL_TRIANGLES, d->second.glass, GL_UNSIGNED_INT, (void*)(size_t(d->second.count) * 4));
        drawn++;
    }
    glBindVertexArray(gStat.vao);
    trisDrawn += far.draw();
    if (q.carClose <= 0 && !moved[Traffic::OWN][0].count) return;
    common(pPane, v.moved, c.eye, e, time, 0);
    pPane.set("uKind", 1);
    pPane.set("uScreen", paneOn ? 1.f : 0.f);
    pPane.set("uSway", 0.f);
    pPane.set("uLod", vec2(0, 1e9f));
    exact(pPane, traffic.guest);
    for (int t = 0; t < CAR_TYPES; t++) {
        const GpuMesh& g = props[I_CARS + t].glass;
        const Range &parked = picked.lod[I_CARS + t][0], &driven = moved[t][0];
        if (!g.vao || (!parked.count && !driven.count)) continue;
        glBindVertexArray(g.vao);
        auto draw = [&](GLuint from, const Range& x) {
            instPointers(g.fed, from, x.first, from == bMove ? sizeof(Mover) : sizeof(Inst));
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(x.count));
            drawn++;
        };
        if (parked.count) draw(bPick, parked);
        if (driven.count) draw(bMove, driven);
    }
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
}

void Renderer::mirror(const World& w, const Camera& c, const Env& e, float time, bool all) {
    const bool moved = length(c.eye - cubeEye) > .4f || dot(light.dir, cubeSun) < .99999f;
    if (!moved && cubeDone >= 12) return;
    if (moved && cubeDone >= 6) cubeDone = 6;  // the old picture stays in use while the new one is made
    if (all) cubeDone = 0;
    static const vec3 F[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}},
                      U[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
    const Easel old = drawnInto();
    for (int n = all ? 6 : 1; n > 0; n--) {
        const int k = cubeSide;
        cubeSide = (cubeSide + 1) % 6;
        if (k == 0 || all) {
            cubeEye = c.eye;
            cubeSun = light.dir;
        }
        const mat4 VP = perspective(PI / 2, 1, .4f, 6000) * lookDir(c.eye, F[k], U[k]);
        drawInto(fCube);
        bindTex(T_CUBE, GL_TEXTURE_CUBE_MAP, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + k), tCube,
                               0);
        setView(0, 0, q.cube, q.cube);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const Planes pl = planesOf(VP);
        std::vector<int> vis;
        for (size_t i = 0; i < w.chunks.size(); i++)
            if (w.chunks[i].used && distBox(c.eye, w.chunks[i]) < 700 && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i])))
                vis.push_back(int(i));
        Runs st, te, su;
        for (int i : vis) {
            const Chunk& q0 = w.chunks[size_t(i)];
            st.add(q0.always);
            st.add(q0.far);
            te.add(q0.terrain);
            su.add(q0.surf);
        }
        te.add(w.horizon);
        common(pObjP, VP, c.eye, e, time, 0);
        glBindVertexArray(gStat.vao);
        trisDrawn += st.draw();
        glBindVertexArray(gSurf.vao);
        trisDrawn += su.draw();
        common(pImpP, VP, c.eye, e, time, 0);
        pImpP.set("uOrtho", 0);
        pick(w, vis, pl, c.eye, For::Mirror, 6);
        impostors(pImpP);
        common(pTerP, VP, c.eye, e, time, 0);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2, 4);
        glBindVertexArray(gTer.vao);
        trisDrawn += te.draw();
        glDisable(GL_POLYGON_OFFSET_FILL);
        sky.draw(inverse(VP));
        cubeDone++;
        bindTextures();
    }
    goBack(old);
    bindTex(T_CUBE, GL_TEXTURE_CUBE_MAP, tCube);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
}

void Renderer::solid(const World& w, const Camera& c, const Env& e, const View& v, float time, float height,
                     float number) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    const float none[4] = {0, 0, 0, 1}, one = 1;
    for (int k = 0; k < 3; k++) glClearBufferfv(GL_COLOR, k, none);
    glClearBufferfv(GL_DEPTH, 0, &one);
    Planes pl = planesOf(viewProj);
    std::vector<int> vis;
    for (size_t i = 0; i < w.chunks.size(); i++)
        if (w.chunks[i].used && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i])) &&
            !hidden.box(w.chunks[i].from, w.chunks[i].to, w.chunks[i].zhi))
            vis.push_back(int(i));
    std::vector<int> nearFirst = vis;
    std::sort(nearFirst.begin(), nearFirst.end(),
              [&](int a, int b) { return distBox(c.eye, w.chunks[size_t(a)]) < distBox(c.eye, w.chunks[size_t(b)]); });
    // buildings first: they hide most of the ground behind them
    common(pObj, v.moved, c.eye, e, time, number);
    auto shows = [&](const Slice& p) {
        return pl.sees(p.lo, p.hi) && !hidden.box({p.lo.x, -p.hi.z}, {p.hi.x, -p.lo.z}, p.hi.y);
    };
    auto least = [&](float away) { return THIN * v.pixel * away; };  // of the thickness that can be seen from there
    auto afar = [&](const Whole& o, float away) { return Range{o.first, enough(o.upTo, least(away))}; };
    // What is close goes first, for it hides most of the rest, and the card is spared the work on that.
    constexpr float RINGS[] = {8, 20, 40, 80};
    constexpr size_t LAST = sizeof RINGS / sizeof *RINGS;
    std::vector<Runs> plain(LAST + 1), fine(vis.size() * (LAST + 1));  // by ring; and by square, those close up
    auto ring = [&](float away) {
        size_t k = 0;
        while (k < LAST && away >= RINGS[k]) k++;
        return k;
    };
    for (size_t n = 0; n < nearFirst.size(); n++) {
        const int i = nearFirst[n];
        const Chunk& k = w.chunks[size_t(i)];
        const bool close = distBox(c.eye, k) < 600;  // far away it is not worth the trouble
        auto add = [&](Runs* to, size_t step, const Range& all, const std::vector<Slice>& in) {
            const bool always = &in == &k.alwaysIn;
            if (LIGHT && (always || &in == &k.farIn) && least(distBox(c.eye, k)) >= THICKS[Whole::LAST])
                return to[LAST * step].add(afar(always ? k.alwaysAll : k.farAll, distBox(c.eye, k)));
            if (!close) return to[LAST * step].add(all);
            for (const Slice& p : in) {
                if (hidden.on && !shows(p)) continue;
                const float away = distBox(c.eye, p.lo, p.hi);
                to[ring(away) * step].add({p.first, LIGHT ? enough(p.upTo, least(away)) : p.count});
            }
        };
        add(plain.data(), 1, k.always, k.alwaysIn);
        const auto d = detail.find(i);
        if (d == detail.end()) add(plain.data(), 1, k.far, k.farIn);
        else add(&fine[n], nearFirst.size(), {0, uint32_t(d->second.count)}, d->second.in);
    }
    for (size_t k = 0; k <= LAST; k++) {
        for (size_t n = 0; n < nearFirst.size(); n++) {
            const Runs& in = fine[k * nearFirst.size() + n];
            if (in.r.empty()) continue;
            glBindVertexArray(detail[nearFirst[n]].vao);
            drawn += in.r.size();
            trisDrawn += in.draw();
        }
        if (plain[k].r.empty()) continue;
        glBindVertexArray(gStat.vao);
        drawn += plain[k].r.size();
        trisDrawn += plain[k].draw();
    }
    if (warm <= 3) return;
    part(P_THINGS);
    pick(w, vis, pl, c.eye, For::Picture, q.treeMid);
    if (std::any_of(picked.lod, picked.lod + I_TREES,
                    [](const Range(&t)[MODELS]) { return t[0].count + t[1].count + t[2].count > 0; })) {
        common(pTrees, v.moved, c.eye, e, time, number);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(.5f, 2);
        instances(pTrees, false, I_TREES);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    common(pObjI, v.moved, c.eye, e, time, number);
    instances(pObjI, false);
    part(P_CARS);
    movers(pObjI, false);
    part(P_PEOPLE);
    common(pFolk, v.moved, c.eye, e, time, number);
    person(pFolk, false);
    part(P_FAR);
    common(pImp, v.moved, c.eye, e, time, number);
    pImp.set("uOrtho", 0);
    impostors(pImp);
    if (warm <= 4) return;
    part(P_GRASS);
    if (height < 20 && q.grass) {
        common(pGrass, v.moved, c.eye, e, time, number);
        lawn(w, c, pl, v, height);
    }
    part(P_GROUND);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2, 4);
    common(pTer, v.moved, c.eye, e, time, number);
    auto some = [&](Runs& to, const Chunk& k, const Range& all, const std::vector<Slice>& in) {
        const float far = distBox(c.eye, k);
        const bool streets = LIGHT && &in == &k.surfIn;
        if (streets && least(far) >= THICKS[Whole::LAST]) return to.add(afar(k.surfAll, far));
        if (far > 600) return to.add(all);
        for (const Slice& p : in)
            if (shows(p)) to.add({p.first, streets ? enough(p.upTo, least(distBox(c.eye, p.lo, p.hi))) : p.count});
    };
    Runs te;
    for (int i : vis) some(te, w.chunks[size_t(i)], w.chunks[size_t(i)].terrain, w.chunks[size_t(i)].landIn);
    for (const Slice& p : w.horizonIn)
        if (pl.sees(p.lo, p.hi)) te.add({p.first, p.count});
    glBindVertexArray(gTer.vao);
    trisDrawn += te.draw();
    common(pObj, v.moved, c.eye, e, time, number);
    Runs su, ov, wa;
    for (int i : vis) {
        some(su, w.chunks[size_t(i)], w.chunks[size_t(i)].surf, w.chunks[size_t(i)].surfIn);
        some(ov, w.chunks[size_t(i)], w.chunks[size_t(i)].over, w.chunks[size_t(i)].overIn);
        wa.add(w.chunks[size_t(i)].water);
    }
    glBindVertexArray(gSurf.vao);
    glPolygonOffset(0, 0);
    trisDrawn += su.draw();
    glPolygonOffset(-1.5f, -3);
    trisDrawn += ov.draw();
    glPolygonOffset(0, 0);
    if (gWater.vao) {
        glBindVertexArray(gWater.vao);
        trisDrawn += wa.draw();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    part(P_SKY);
    sky.draw(v.inverse);
    glBindVertexArray(0);
}

// Things one can see through: wires, the glow of lamps, names on the streets.
void Renderer::veils(const World& w, const Camera& c, const Env& e, const View& v, int H, float time, float height) {
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    panes(w, c, e, v, time);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    common(pWire, v.moved, c.eye, e, time, 0);
    pWire.set("uPix", 2 * v.tanY / H);
    pWire.set("uTint", sky.air.skyE * .035f);
    glBindVertexArray(gWire.vao);
    glDrawArrays(GL_LINES, 0, gWire.count);
    if (gSign.count) {
        common(pSign, v.moved, c.eye, e, time, 0);
        const vec3 lit = sky.air.skyE * .7f + light.colour * (.22f * smoothst(0, .3f, light.dir.y)) +
                         vec3(1, .9f, .75f) * (.1f * night);
        glBindVertexArray(gSign.vao);
        pSign.set("uTint", lit * vec3(.86f, .84f, .78f));
        glDrawArrays(GL_TRIANGLES, 0, boards);
        pSign.set("uTint", lit * vec3(.07f, .07f, .075f));
        glDrawArrays(GL_TRIANGLES, boards, gSign.count - boards);
    }
    if (e.streetNames && height > 14) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-4, -12);
        common(pGtxt, v.moved, c.eye, e, time, 0);
        pGtxt.set("uFade", smoothst(14, 40, height));
        pGtxt.set("uWhite", 2.6f / q.post.exposure);
        glBindVertexArray(gText.vao);
        glDrawArrays(GL_TRIANGLES, 0, gText.count);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    if (night > .05f) {
        const Planes pl = planesOf(viewProj);
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
        common(pGlow, v.moved, c.eye, e, time, 0);
        glBindVertexArray(vEmpty);
        for (int t : LAMPS) {
            pGlow.set("uHead", lampHead(t));
            pGlow.set("uSize", t == I_LAMP2 || t == I_GLOBE ? 1.1f : 1.5f);
            pGlow.set("uBeam", 0.f);
            pGlow.set("uGlow", vec3(1, .68f, .36f));
            Runs r;
            for (auto& k : w.chunks)
                if (k.used && pl.sees(cLo(k), cHi(k))) r.add(k.inst[size_t(t)]);
            for (auto& x : r.r) {
                instPointers(fedEmpty, bInst, x.first);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(x.count));
            }
        }
        for (int t = 0; t < CAR_TYPES; t++)  // head and tail lamps of the cars on the road
            for (int k = 0; k < 4; k++) {
                Range all{moved[t][0].first, 0};
                for (const Range& r : moved[t]) all.count += r.count;
                if (!all.count) break;
                const CarFacts& f = carFacts(CarType(t));
                const float side = k & 1 ? 1.f : -1.f;
                pGlow.set("uHead", k < 2 ? vec3(f.head.x + .04f, f.head.y, side * f.head.z)
                                         : vec3(f.tail.x - .04f, f.tail.y, side * f.tail.z));
                pGlow.set("uSize", k < 2 ? .85f : .42f);
                pGlow.set("uBeam", k < 2 ? 1.f : -1.f);
                pGlow.set("uGlow", k < 2 ? vec3(1.5f, 1.4f, 1.15f) : vec3(1.1f, .05f, .03f));
                instPointers(fedEmpty, bMove, all.first, sizeof(Mover));
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(all.count));
            }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

int Quality::suits(const std::string& gpu) {
    auto has = [&](const char* s) { return gpu.find(s) != std::string::npos; };
    auto model = [&](const char* s) {  // the number after it: 6700 in "RX 6700 XT"
        const size_t p = gpu.find(s);
        return p == std::string::npos ? 0 : std::atoi(gpu.c_str() + p + std::strlen(s));
    };
    // graphics that are part of the processor
    const bool shared =
        (has("Intel") && !has("Arc(TM)")) || has("Radeon(TM) Graphics") || (has("Vega") && model("Vega ") < 48);
    if (has("llvmpipe") || has("softpipe") || has("SwiftShader") || has("GDI Generic") || has("Basic Render")) return 0;
    if (has("RTX") || has("Arc(TM) A") || has("Arc(TM) B") || model("RX ") >= 5000) return 2;
    const int gtx = model("GTX ");
    if (gtx >= 1660 || gtx == 1070 || gtx == 1080) return 2;
    if (has("Apple M")) return has("Pro") || has("Max") || has("Ultra") ? 2 : 1;
    return shared ? 0 : 1;
}

void Renderer::draw(const World& w, const Camera& c, const Env& e, int outW, int outH, float time, float dt,
                    bool offline) {
    const float share = offline ? 1.f : sharp;
    const int W = std::max(1, int(std::lround(float(outW) * share))),
              H = std::max(1, int(std::lround(float(outH) * share)));
    const GLuint out = drawnInto().frame;
    if (warm < 99) {
        static const char* const PART[] = {"sky", "shadows", "houses", "things", "ground", "air", "finish"};
        if (++warm > 8) warm = 99;
        else if (warm < 8) note(("picture: " + std::string(PART[warm - 1])).c_str());
        else note("picture: whole");
    }
    frame++;
    drawn = 0;
    trisDrawn = 0;
    double la, lo;
    w.proj.toGeo({0, 0}, la, lo);
    sun = sunAt(e.month, e.day, e.hours, la, lo);
    night = 1 - smoothst(-5.5f, 1.5f, sun.elevation);
    hours::lamps(e, shopLamps);
    const bool first = offline && post.blended == 0;  // a new offline picture: everything at once, then only blending
    if (!offline || first) {
        bindTex(0, GL_TEXTURE_2D, 0);
        sky.update(sun.dir, e.clouds, night, time, offline || anew);
        anew = false;
    }
    light.dir = sun.dir;
    light.colour = sky.air.sun;
    if (!offline || first) surround.light(light.dir, light.colour, sky.air.skyE);
    auto enough = [&](int k) {  // while the first pictures are put together
        if (warm > k) return false;
        drawInto(out);
        settle();
        return true;
    };
    if (enough(1)) return;
    // morning mist lies low, summer haze reaches higher
    const float mist = smoothst(15, 3, sun.elevation) * (e.hours < 13 ? 1.f : .4f);
    PostSettings& s = q.post;
    s.exposure = sky.air.exposure;
    s.haze = 1 / lerp(11000.f, 4500.f, mist);
    s.hazeThick = lerp(260.f, 70.f, mist);
    s.hazeBase = w.ter.lo + 14;

    float ground = w.ter.at(toMap(c.eye)), h = std::max(.5f, c.eye.y - ground), asp = float(W) / float(H);
    if (const float away = length(toMap(c.eye)) - float(MODEL_RADIUS); away > 0) h = std::max(h, away + 10);
    auto tell = [&](const char* what) {
        if (warm == 2) note(what);
    };
    tell("picture: detail");
    if (!offline || first) updateDetail(w, c.eye, ground, offline || patient);
    View v;
    v.eye = c.eye;
    v.dir = c.dir();
    v.near = clampv(h * .07f, .12f, 12.f);
    v.tanY = std::tan(c.fov * PI / 360);
    v.tanX = v.tanY * asp;
    v.pixel = 2 * v.tanY / float(H);
    v.turn = lookDir({0, 0, 0}, c.dir(), c.up());
    const mat4 V = lookDir(c.eye, c.dir(), c.up());
    mat4 P = perspective(c.fov * PI / 180, asp, v.near, v.far);
    viewProj = v.plain = P * V;
    if (offline || post.blended == 0) was = v.plain, timeWas = time;
    const int turn = offline ? post.blended : int(frame);
    const vec2 j = post.plain ? vec2(0, 0) : post.shift(turn);
    P.m[8] += j.x * 2 / W;
    P.m[9] += j.y * 2 / H;
    v.moved = P * V;
    v.inverse = inverse(v.moved);
    const float number = post.plain ? 0.f : float(turn % 64);

    hidden.look(c.eye, h);
    bindTextures();
    if (!offline || first) {
        tell("picture: shadow maps");
        if (q.spare < 2 && q.shadow) shadows(w, c, ground, offline);
        tell("picture: cars and people");
        drivers(w, c, e, ground, h, time, dt, offline);
        tell("picture: reflections");
        part(P_MIRROR);
        if (q.probe && h < 90) mirror(w, c, e, time, offline);
        else cubeDone = 0;
    }
    if (enough(2)) return;
    part(P_HOUSES);
    post.open(W, H);
    bindTextures();
    solid(w, c, e, v, time, h, number);
    if (enough(5)) return;
    if (post.plain) {
        veils(w, c, e, v, H, time, h);
        if (!enough(6)) post.show(s, out, outW, outH, night);
        was = v.plain;
        timeWas = time;
        return bindTextures();
    }
    part(P_AIR);
    post.light(v, s, light, tShadow, shM, sky.env, number);
    bindTextures();
    veils(w, c, e, v, H, time, h);
    if (enough(6)) return;
    part(P_FINISH);
    post.finish(v, s, out, outW, outH, dt, offline, night, number);
    was = v.plain;
    timeWas = time;
    bindTextures();
}

// The answer of the graphics card comes a few pictures later.
static constexpr GLenum ELAPSED = 0x88BF;
void Renderer::part(Part p) {
    if (running < 0 || !perPart || waits[clock] & (1u << p)) return;
    glEndQuery(ELAPSED);
    glBeginQuery(ELAPSED, clocks[clock][p]);
    waits[clock] |= 1u << p;
    running = p;
}
void Renderer::watch(bool begin) {
    if (canTell < 0) {
#ifdef __EMSCRIPTEN__
        canTell = emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(),
                                                    "EXT_disjoint_timer_query_webgl2");
#else
        canTell = 1;
#endif
        if (canTell) glGenQueries(4 * PARTS, clocks[0]);
    }
    if (!canTell) return;
    if (!begin) {
        if (running >= 0) {
            glEndQuery(ELAPSED);
            clock = (clock + 1) & 3;
        }
        running = -1;
        return;
    }
    for (int k = 0; k < 4; k++) {
        if (!waits[k]) continue;
        bool all = true;
        for (int p = 0; p < PARTS && all; p++) {
            GLuint done = 1;
            if (waits[k] & (1u << p)) glGetQueryObjectuiv(clocks[k][p], GL_QUERY_RESULT_AVAILABLE, &done);
            all = done;
        }
        if (!all) continue;
        float sum = 0, each[PARTS] = {};
        for (int p = 0; p < PARTS; p++) {
            if (!(waits[k] & (1u << p))) continue;
            GLuint ns = 0;
            glGetQueryObjectuiv(clocks[k][p], GL_QUERY_RESULT, &ns);
            sum += each[p] = float(ns) * 1e-6f;
        }
        const bool parted = waits[k] & (waits[k] - 1);
        waits[k] = 0;
        GLint torn = 0;
#ifdef __EMSCRIPTEN__
        glGetIntegerv(0x8FBB, &torn);  // something else, like a sleeping computer, came in between
#endif
        if (torn || sum <= 0) continue;
        // the middle one of the last times: a program that is made ready in between does not count
        if (lately.size() > 24) lately.erase(lately.begin());
        lately.push_back(sum);
        std::vector<float> s = lately;
        std::nth_element(s.begin(), s.begin() + std::ptrdiff_t(s.size() / 2), s.end());
        cardMs = s[s.size() / 2];
        for (int p = 0; p < PARTS && parted; p++) partMs[p] = partMs[p] > 0 ? lerp(partMs[p], each[p], .08f) : each[p];
    }
    if (waits[clock]) return;
    glBeginQuery(ELAPSED, clocks[clock][0]);
    waits[clock] = 1;
    running = 0;
}

void Renderer::screen(int w, int h, const std::function<void(Ui&)>& paint) {
    paneOn = bool(paint);
    if (!paint) return pane.free();
    const Easel was = drawnInto();
    pane.size(w, h, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true});
    std::vector<UiVertex> kept;
    std::vector<Ui::Change> changes;
    kept.swap(ui.v);
    changes.swap(ui.changes);
    paint(ui);
    pane.bind();
    flushUi(w, h);
    kept.swap(ui.v);
    changes.swap(ui.changes);
    goBack(was);
    bindTex(0, GL_TEXTURE_2D, pane.tex[0]);
    glGenerateMipmap(GL_TEXTURE_2D);
}

void Renderer::flushUi(int W, int H) {
    if (ui.v.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
    pUi.use();
    bindTextures();
    pUi.set("uFont", int(T_FONT));
    pUi.set("uMini", int(T_MINI));
    pUi.set("uRes", vec2(float(W), float(H)));
    glBindVertexArray(gUi.vao);
    stream(gUi.vbo, ui.v);
    size_t from = 0;
    for (size_t i = 0; i <= ui.changes.size(); i++) {
        const size_t to = i < ui.changes.size() ? ui.changes[i].from : ui.v.size();
        if (to > from) glDrawArrays(GL_TRIANGLES, GLint(from), GLsizei(to - from));
        if (i < ui.changes.size()) bindTex(T_MINI, GL_TEXTURE_2D, ui.changes[i].tex ? ui.changes[i].tex : tMini[tMini[1] ? ui.whole : 0]);
        from = to;
    }
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    ui.v.clear();
    ui.changes.clear();
}

}  // namespace vv
