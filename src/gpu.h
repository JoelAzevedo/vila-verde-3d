// Thin wrappers over OpenGL: shader programs, textures and off-screen pictures.
#pragma once
#include <cstring>

#include "gl.h"
#include "mesh.h"

namespace vv {

class Program {
public:
    GLuint id = 0;
    std::string name;
    explicit Program(const char* n) : name(n) {}
    // Compiles in the background. `defs` are #define lines that select a variant of the same source.
    void start(const std::string& vs, const std::string& fs, const std::string& defs = "");
    bool done() const;  // finish() will not have to wait
    bool finish(std::string& err);
    void drop();
    void use() const {
        if (!used) first();
        glUseProgram(id);
    }
    // Names are texts of the source: they are known by where they lie. A value that the program already has is not sent
    // again; most of them stay the same for a whole picture or longer, and to a browser every call is a letter to
    // another process.
    GLint loc(const char* n) const {  // for whoever sends the value itself
        Slot& s = slot(n);
        s.size = 0;
        return s.at;
    }
    void set(const char* n, int v) const {
        if (const Slot& s = slot(n); s.news(&v, sizeof v)) glUniform1i(s.at, v);
    }
    void set(const char* n, float v) const {
        if (const Slot& s = slot(n); s.news(&v, sizeof v)) glUniform1f(s.at, v);
    }
    void set(const char* n, vec2 v) const {
        if (const Slot& s = slot(n); s.news(&v, sizeof v)) glUniform2f(s.at, v.x, v.y);
    }
    void set(const char* n, vec3 v) const {
        if (const Slot& s = slot(n); s.news(&v, sizeof v)) glUniform3f(s.at, v.x, v.y, v.z);
    }
    void set(const char* n, vec4 v) const {
        if (const Slot& s = slot(n); s.news(&v, sizeof v)) glUniform4f(s.at, v.x, v.y, v.z, v.w);
    }
    void set(const char* n, const mat4& m) const {
        if (const Slot& s = slot(n); s.news(m.m, sizeof m.m)) glUniformMatrix4fv(s.at, 1, GL_FALSE, m.m);
    }

    mutable bool wired = false;  // its pictures have been given their places

private:
    mutable bool used = false;
    void first() const;
    GLuint part[2] = {0, 0};
    struct Slot {
        GLint at = -1;
        mutable size_t size = 0;  // of what it was given last; 0 when that is not known
        mutable char last[sizeof(mat4)];
        bool news(const void* v, size_t n) const {
            if (at < 0 || (n == size && !std::memcmp(v, last, n))) return false;
            std::memcpy(last, v, size = n);
            return true;
        }
    };
    mutable std::unordered_map<std::string, Slot> slots;
    mutable std::unordered_map<const char*, Slot*> known;
    Slot& slot(const char* n) const {
        const auto i = known.find(n);
        return i != known.end() ? *i->second : seek(n);
    }
    Slot& seek(const char* n) const;
};

struct GpuMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0, glass = 0;  // corners; those of the glass stand behind the others
    uint64_t used = 0;
    size_t bytes = 0;
    std::vector<Slice> in;    // its squares, where they are known
    mutable uint8_t fed = 0;  // from what kind of list it is repeated, see instPointers() in renderer.cpp
};
GpuMesh makeMesh(const Mesh& m);
GpuMesh makeMesh(MeshList& m);  // empties the list on the way
GpuMesh makeRoom(const Mesh& m);  // for what sendPart() sends then, `most` bytes a call; true when all of it is there
bool sendPart(const GpuMesh& g, const Mesh& m, size_t& sent, size_t most);
void freeMesh(GpuMesh& g);
struct Range;
void drawRanges(const Range* r,
                size_t n);  // of the numbers of corners in the present mesh, with one call where that is possible
// For what is sent anew with every picture. A buffer gets one of a few sizes, a little more than it needs: the graphics
// of iPhones keep the old ones to use them again, but only for the very same size. When it was another one with every
// picture, they ended the picture halfway every now and then to clear them away.
constexpr size_t roomFor(size_t n) {
    size_t p = 64;
    while (p < n) p *= 2;
    return p / 4 * 3 >= n ? p / 4 * 3 : p;
}
template <class T>
void stream(GLuint buffer, std::vector<T>& v) {
    const size_t n = v.size();
    v.resize(roomFor(n));
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(T)), v.data(), GL_STREAM_DRAW);
    v.resize(n);
}

struct TexSpec {
    GLenum internal, format, type;
    bool linear = true, mips = false, repeat = false;
};
constexpr TexSpec HDR{GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT}, RGBA8{GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE},
    MOVED{GL_RG16F, GL_RG, GL_HALF_FLOAT, false}, GREY8{GL_R8, GL_RED, GL_UNSIGNED_BYTE},
    DEPTH{GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, false};
void texParams(GLenum target, bool linear, bool mips, bool repeat, bool aniso = false);
GLuint tex2D(const TexSpec& s, int w, int h, const void* data = nullptr, bool aniso = false);
GLuint texLayers(GLenum target, const TexSpec& s, int w, int h, int layers);  // 2D array or 3D
void bindTex(int unit, GLenum target, GLuint id);  // and what is done with textures next is done with this one
void holdTex(int unit, GLenum target, GLuint id);  // for drawing only: nothing happens when it is there already
void dropTex(GLuint& id);                          // frees it

// Where one draws, and into what part of it. Whoever draws elsewhere for a while takes note of it and goes back there.
// The program keeps it in mind itself: to ask the graphics card, a browser has to stop and wait for its other process.
struct Easel {
    GLuint frame = 0;
    GLint x = 0, y = 0;
    GLsizei w = 0, h = 0;
};
const Easel& drawnInto();
void drawInto(GLuint frame);
void setView(GLint x, GLint y, GLsizei w, GLsizei h);
void goBack(Easel p);

// A picture to draw into: up to three colour textures and a depth texture. Allocated again when the size changes.
struct Target {
    GLuint fb = 0, tex[3] = {0, 0, 0}, depth = 0;
    int w = 0, h = 0;
    bool size(int W, int H, const TexSpec& a, const TexSpec* b = nullptr, GLuint depthTex = 0, bool ownDepth = false,
              const TexSpec* c = nullptr);
    void bind() const {
        drawInto(fb);
        setView(0, 0, w, h);
    }
    void free();
};
GLuint frameFor(GLuint tex, int level = 0);  // framebuffer object around one level of a 2D texture
bool gpuCheck(std::string& err);             // floating-point pictures are needed
// Tells the page around the program what begins now. It writes it down, to know where a phone has closed it; see
// web/index.html. The light edition also names every graphics program when it is used for the first time.
void note(const char* what);
// A browser hands shapes and pictures on to another process, and until that has taken them they are in the memory
// twice. In the light edition this waits for it.
void settle();
void waitForCard();  // comes back when everything that was given to the graphics card is done

}  // namespace vv
