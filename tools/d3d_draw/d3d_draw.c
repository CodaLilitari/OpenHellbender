/*
 * d3d_draw.c - draw a --d3d-record (src/portable/d3d_record.c) off screen
 * with OpenGL 3.3: the runtime's software rasteriser (pcrecomp's
 * d3d_raster.c) transcribed, its vertex stage as d3d_vulkan.c's
 * d3d.vert has it, the batches replayed as IDirect3DDevice::Execute runs
 * them. One raw picture a batch (OUTDIR/batch-N.raw, the target's format,
 * top row first, no pitch padding) and the frame's end as OUTDIR/final.ppm,
 * for tools/d3d_record_compare.py.
 *
 * Where the record and this file could disagree with the runtime, the
 * runtime is right by construction: state translation follows d3d.c's
 * state_of/set_rs, sampling d3d_raster.c's sample() (its integer bilinear
 * weights included), flat shading its first vertex. The depth test is
 * not drawn (Hellbender's sz is 0 and Z is off, docs/direct3d.md); a
 * batch enabling it is named and fails the run.
 *
 * Interpolation and shading run in double: the 32-bit runtime's floats
 * ride the x87's wide intermediates (its rasteriser object is fld, no
 * SSE), and single precision here left half the terrain a step out. The
 * last few pixels in a hundred thousand still land a step either side
 * of the runtime's, which the comparator allows for on edges and in
 * textured area.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>

#define MAX_TEX 512
#define MAX_BATCH 64
#define TLV_MAX 65536u

static void die(const char *msg) { fprintf(stderr, "d3d_draw: %s\n", msg); exit(1); }

/* ---- the record ---- */
typedef struct {
    int ord, w, h, pitch, bpp, ck_src;
    uint32_t surface, gen, rmask, gmask, bmask, amask, ck_lo, ck_hi;
    uint64_t off, len;
    GLuint gltex, glkey;
} texture_t;
typedef struct {
    uint32_t frame, batch, size, voff, vcount, ioff, ilen, copied, tris;
    uint64_t off, len, hash, refhash, refoff, reflen;   /* refhash unused here: the comparator's */
    uint64_t baseoff, baselen, basehash;
} batch_t;

static uint8_t *g_blob;
static size_t g_blob_len;
static int g_tw, g_th, g_tbpp, g_tpitch;
static uint32_t g_tmask[4];
static int g_vp_x, g_vp_y, g_vp_w, g_vp_h;
static uint64_t g_init_off, g_init_len;
static uint32_t g_rs[256], g_tss[2][32];
static int g_tex_ord[2];
static uint8_t *g_tlv;
static uint32_t g_ntlv;
static texture_t g_tex[MAX_TEX];
static int g_ntex;
static struct { uint32_t handle; int ord; uint32_t before_batch; } g_hmap[MAX_TEX];
static int g_nhmap;
static batch_t g_batch[MAX_BATCH];
static int g_nbatch;
static uint32_t g_frame_no;

static uint64_t fnv_of(const uint8_t *p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    size_t i = 0;
    for (; i + 4 <= n; i += 4) { uint32_t v; memcpy(&v, p + i, 4); h = (h ^ v) * 1099511628211ull; }
    for (; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
static void check_blob(const char *what, uint64_t off, uint64_t len, uint64_t hash) {
    if (off + len > g_blob_len) die("a blob offset runs past the blob (truncated record?)");
    if (hash && fnv_of(g_blob + off, (size_t)len) != hash) {
        fprintf(stderr, "d3d_draw: %s: hash mismatch\n", what);
        exit(1);
    }
}

/* rs/tss start as dev_reset leaves them (d3d.c), then the record's
 * snapshot overwrites every value: set here so a short record still has
 * the runtime's defaults for anything the snapshot does not name. */
static void state_defaults(void) {
    memset(g_rs, 0, sizeof g_rs);
    memset(g_tss, 0, sizeof g_tss);
    g_rs[7] = 0;                                         /* ZENABLE: off without a z-buffer */
    g_rs[8] = 3, g_rs[9] = 2, g_rs[14] = 1, g_rs[17] = 1, g_rs[18] = 1;
    g_rs[19] = 2, g_rs[20] = 1, g_rs[22] = 3, g_rs[23] = 4, g_rs[25] = 8;
    g_rs[41] = 1;                                        /* COLORKEYENABLE starts on (DirectX 3 devices) */
    g_rs[44] = g_rs[45] = 1, g_rs[137] = 1;
    for (int s = 0; s < 2; s++) {
        g_tss[s][1] = s == 0 ? 4 : 1, g_tss[s][2] = 2, g_tss[s][3] = 1;
        g_tss[s][4] = s == 0 ? 2 : 1, g_tss[s][5] = 2, g_tss[s][6] = 1;
        g_tss[s][13] = g_tss[s][14] = 1;
        g_tss[s][16] = g_tss[s][17] = g_tss[s][18] = 1;
    }
    g_tex_ord[0] = g_tex_ord[1] = -1;
}

static char *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "d3d_draw: cannot read %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) die("short read");
    fclose(f);
    buf[n] = 0;
    *len = (size_t)n;
    return buf;
}
static char *blob_path_of(const char *manifest) {
    static const char frames[] = ".d3dframes", blob[] = ".d3dblob";
    size_t n = strlen(manifest), nf = sizeof frames - 1, nb = sizeof blob - 1;
    char *out = (char *)malloc(n + nb + 1);
    if (!out) die("no memory");
    if (n > nf && !strcmp(manifest + n - nf, frames)) {
        memcpy(out, manifest, n - nf);
        memcpy(out + n - nf, blob, nb + 1);
    } else {
        memcpy(out, manifest, n);
        memcpy(out + n, blob, nb + 1);
    }
    return out;
}
#define ULL(x) ((unsigned long long)(x))
static void parse_record(const char *manifest_path) {
    size_t mlen;
    char *text = read_all(manifest_path, &mlen);
    char *bp = blob_path_of(manifest_path);
    g_blob = (uint8_t *)read_all(bp, &g_blob_len);
    free(bp);
    state_defaults();
    g_tlv = (uint8_t *)calloc(TLV_MAX, 32);
    if (!g_tlv) die("no memory");
    int have_initial = 0, have_target = 0;
    for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
        if (line[0] == '#') {
            unsigned long long off, len, hash;
            if (sscanf(line, "# target %d %d %d %d %x %x %x %x", &g_tw, &g_th, &g_tbpp, &g_tpitch,
                       &g_tmask[0], &g_tmask[1], &g_tmask[2], &g_tmask[3]) == 8) have_target = 1;
            else if (sscanf(line, "# viewport %d %d %d %d", &g_vp_x, &g_vp_y, &g_vp_w, &g_vp_h) == 4) {}
            else if (sscanf(line, "# initial %llu %llu %llx", &off, &len, &hash) == 3) {
                check_blob("initial", off, len, hash);
                g_init_off = off, g_init_len = len, have_initial = 1;
            }
            continue;
        }
        char tag = line[0];
        if (tag == 'V') {
            unsigned long long off, len, hash;
            if (sscanf(line + 2, "%u %llu %llu %llx", &g_ntlv, &off, &len, &hash) != 4) die("bad V line");
            check_blob("vertices", off, len, hash);
            if (g_ntlv > TLV_MAX || len != (uint64_t)g_ntlv * 32u) die("bad vertex snapshot size");
            memcpy(g_tlv, g_blob + off, (size_t)len);
        } else if (tag == 'T') {
            if (g_ntex >= MAX_TEX) die("too many textures");
            texture_t *t = &g_tex[g_ntex];
            unsigned long long off, len, hash;
            if (sscanf(line + 2, "%d %x %u %d %d %d %d %x %x %x %x %d %x %x %llu %llu %llx",
                       &t->ord, &t->surface, &t->gen, &t->w, &t->h, &t->pitch, &t->bpp,
                       &t->rmask, &t->gmask, &t->bmask, &t->amask, &t->ck_src, &t->ck_lo, &t->ck_hi,
                       &off, &len, &hash) != 17) die("bad T line");
            check_blob("texture", off, len, hash);
            t->off = off, t->len = len;
            if (t->ord != g_ntex) die("texture ordinals out of order");
            g_ntex++;
        } else if (tag == 'H') {
            if (g_nhmap >= MAX_TEX) die("too many handle mappings");
            if (sscanf(line + 2, "%x %d", &g_hmap[g_nhmap].handle, &g_hmap[g_nhmap].ord) != 2) die("bad H line");
            g_hmap[g_nhmap].before_batch = (uint32_t)g_nbatch;
            g_nhmap++;
        } else if (tag == 'R') {
            uint32_t s, v;
            if (sscanf(line + 2, "%u %i", &s, (int *)&v) != 2 || s >= 256) die("bad R line");
            g_rs[s] = v;                                 /* state 1's value is an ordinal: X lines bind it */
            if (s == 1) g_tex_ord[0] = (int)v;
        } else if (tag == 'G') {
            uint32_t stage, ty, v;
            if (sscanf(line + 2, "%u %u %x", &stage, &ty, &v) != 3 || stage >= 2 || ty >= 32) die("bad G line");
            g_tss[stage][ty] = v;
        } else if (tag == 'X') {
            uint32_t stage;
            int ord;
            if (sscanf(line + 2, "%u %d", &stage, &ord) != 2 || stage >= 2) die("bad X line");
            g_tex_ord[stage] = ord;
        } else if (tag == 'B') {
            if (g_nbatch >= MAX_BATCH) die("too many batches");
            batch_t *b = &g_batch[g_nbatch];
            unsigned long long off, len, hash, refhash, refoff, reflen;
            unsigned long long baseoff = 0, baselen = 0, basehash = 0;
            int fields = sscanf(line + 2, "%u %u %u %u %u %u %u %u %u %llu %llu %llx %llx %llu %llu %llu %llu %llx",
                       &b->frame, &b->batch, &b->size, &b->voff, &b->vcount, &b->ioff, &b->ilen,
                       &b->copied, &b->tris, &off, &len, &hash, &refhash, &refoff, &reflen,
                       &baseoff, &baselen, &basehash);
            if (fields != 15 && fields != 18) die("bad B line");
            check_blob("batch", off, len, hash);
            check_blob("reference picture", refoff, reflen, refhash);
            if (fields == 18 && baselen) check_blob("base picture", baseoff, baselen, basehash);
            b->off = off, b->len = len, b->hash = hash;
            b->refhash = refhash, b->refoff = refoff, b->reflen = reflen;
            b->baseoff = baseoff, b->baselen = fields == 18 ? baselen : 0, b->basehash = basehash;
            g_frame_no = b->frame;
            g_nbatch++;
        }
    }
    if (!have_target || !have_initial) die("the record has no target or no initial picture (no batches?)");
    if (!g_nbatch) die("the record has no batches");
}
static int ord_of_handle_at(uint32_t handle, int batch_index) {
    int ord = -1;
    for (int i = 0; i < g_nhmap; i++)
        if (g_hmap[i].handle == handle && (int)g_hmap[i].before_batch <= batch_index) ord = g_hmap[i].ord;
    return ord;
}

/* ---- GL ---- */
static GLuint g_prog, g_fbo, g_target_tex, g_vao, g_vbo;
static GLint U(const char *name) {
    GLint u = glGetUniformLocation(g_prog, name);
    return u;
}
/* One bounding-box quad a triangle, the triangle's data flat across it:
 * the fragment stage walks d3d_raster_triangle's own edge functions, so
 * coverage and interpolation are the software rasteriser's arithmetic,
 * not the GL's varying interpolation (whose last bits differ). */
static const char *VERT =
    "#version 330 core\n"
    "layout(location=0) in vec2 qpos;\n"
    "layout(location=1) in vec4 t_ab; layout(location=2) in vec4 t_c;\n"
    "layout(location=3) in vec4 t_rhw; layout(location=4) in vec4 t_bias;\n"
    "layout(location=5) in vec4 a0a; layout(location=6) in vec4 a0b; layout(location=7) in vec4 a01;\n"
    "layout(location=8) in vec4 a1b; layout(location=9) in vec4 a1c;\n"
    "layout(location=10) in vec4 a2a; layout(location=11) in vec4 a2b; layout(location=12) in vec2 a2c;\n"
    "uniform vec2 u_size;\n"
    "flat out vec4 f_ab; flat out vec4 f_c; flat out vec4 f_rhw; flat out vec4 f_bias;\n"
    "flat out vec4 f0a; flat out vec4 f0b; flat out vec4 f01; flat out vec4 f1b; flat out vec4 f1c;\n"
    "flat out vec4 f2a; flat out vec4 f2b; flat out vec2 f2c;\n"
    "void main(){\n"
    " gl_Position=vec4(qpos.x/u_size.x*2.0-1.0, 1.0-qpos.y/u_size.y*2.0, 0.0, 1.0);\n"
    " f_ab=t_ab; f_c=t_c; f_rhw=t_rhw; f_bias=t_bias;\n"
    " f0a=a0a; f0b=a0b; f01=a01; f1b=a1b; f1c=a1c; f2a=a2a; f2b=a2b; f2c=a2c; }\n";
static const char *FRAG =
    "#version 330 core\n"
    "#extension GL_ARB_gpu_shader_fp64 : require\n"
    "flat in vec4 f_ab; flat in vec4 f_c; flat in vec4 f_rhw; flat in vec4 f_bias;\n"
    "flat in vec4 f0a; flat in vec4 f0b; flat in vec4 f01; flat in vec4 f1b; flat in vec4 f1c;\n"
    "flat in vec4 f2a; flat in vec4 f2b; flat in vec2 f2c;\n"
    "out vec4 frag;\n"
    "uniform vec2 u_size;\n"
    "uniform usampler2D tx; uniform usampler2D kt;\n"
    "uniform int u_has_tex,u_colorkey,u_bilinear,u_wrapu,u_wrapv;\n"
    "uniform int u_colorop,u_carg1,u_carg2,u_alphaop,u_aarg1,u_aarg2;\n"
    "uniform int u_alphatest,u_alphafunc; uniform float u_alpharef;\n"
    "uniform int u_specular,u_fog; uniform vec3 u_fogcolor; uniform vec4 u_tfactor;\n"

    "bool cmpf(int f,double a,double b){ switch(f){case 1:return false;case 2:return a<b;case 3:return a==b;\n"
    " case 4:return a<=b;case 5:return a>b;case 6:return a!=b;case 7:return a>=b;default:return true;} }\n"
    "int wrapi(int i,int n,bool w){ if(w){ i%=n; return i<0?i+n:i; } return clamp(i,0,n-1); }\n"
    "dvec4 argf(int a,dvec4 tex,dvec4 dif){\n"
    " dvec4 o=(a&15)==2?tex:(a&15)==3?dvec4(u_tfactor):dif;\n"
    " if((a&32)!=0) o=dvec4(o.w); if((a&16)!=0) o=1.0-o; return o; }\n"
    "double op1(int op,double a,double b){ switch(op){\n"
    " case 2:return a; case 3:return b; case 4:return a*b;\n"
    " case 5:return min(a*b*2.0,1.0); case 6:return min(a*b*4.0,1.0);\n"
    " case 7:return min(a+b,1.0); case 8:return clamp(a+b-0.5,0.0,1.0);\n"
    " case 10:return max(a-b,0.0); case 11:return min(a+b-a*b,1.0); default:return b; } }\n"
    "double edgef(dvec2 a,dvec2 b,dvec2 p){ return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x); }\n"
    "void main(){\n"
    " dvec2 pc=dvec2(double(gl_FragCoord.x), double(u_size.y)-double(gl_FragCoord.y));\n"
    " dvec2 va=dvec2(f_ab.xy), vb=dvec2(f_ab.zw), vc=dvec2(f_c.xy);\n"
    " double w0=edgef(vb,vc,pc), w1=edgef(vc,va,pc), w2=edgef(va,vb,pc);\n"
    " if(w0+double(f_bias.x)<0.0||w1+double(f_bias.y)<0.0||w2+double(f_bias.z)<0.0) discard;\n"
    " double b0=w0*double(f_c.z), b1=w1*double(f_c.z), b2=w2*double(f_c.z);\n"
    " double q=b0*double(f_rhw.x)+b1*double(f_rhw.y)+b2*double(f_rhw.z); double rq=q!=0.0?1.0/q:0.0;\n"
    " vec4 att0=vec4((b0*dvec4(f0a)+b1*dvec4(f1c)+b2*dvec4(f2a))*rq);\n"
    " vec4 att1=vec4((b0*dvec4(f0b)+b1*dvec4(vec4(f01.zw,f1b.xy))+b2*dvec4(f2b))*rq);\n"
    " vec2 att2=vec2((b0*dvec2(f01.xy)+b1*dvec2(f1b.zw)+b2*dvec2(f2c))*rq);\n"
    " vec4 v_dif=att0; vec4 v_spec=att1; vec2 v_uv=att2;\n"
    " dvec4 tex=dvec4(1); bool keyed=false; dvec4 v_difd=dvec4(v_dif), v_specd=dvec4(v_spec); dvec4 col=dvec4(0);\n"
    " if(u_has_tex!=0){\n"
    "  ivec2 sz=textureSize(tx,0); int w=sz.x,h=sz.y;\n"
    "  bool wu=u_wrapu!=0, wv=u_wrapv!=0;\n"
    "  if(u_bilinear==0){\n"
    "   ivec2 p=ivec2(wrapi(int(floor(v_uv.x*float(w))),w,wu), wrapi(int(floor(v_uv.y*float(h))),h,wv));\n"
    "   uvec4 c=texelFetch(tx,p,0); tex=dvec4(c)*(1.0/255.0); keyed=texelFetch(kt,p,0).x!=0u;\n"
    "  } else {\n"
    "   float x=v_uv.x*float(w)-0.5, y=v_uv.y*float(h)-0.5;\n"
    "   int x0=int(floor(x)), y0=int(floor(y));\n"
    "   int fx=int((x-float(x0))*256.0), fy=int((y-float(y0))*256.0);\n"
    "   int xs[2]=int[2](wrapi(x0,w,wu),wrapi(x0+1,w,wu));\n"
    "   int ys[2]=int[2](wrapi(y0,h,wv),wrapi(y0+1,h,wv));\n"
    "   int wt[4]=int[4]((256-fx)*(256-fy),fx*(256-fy),(256-fx)*fy,fx*fy);\n"
    "   ivec4 acc=ivec4(0); int kw=0;\n"
    "   for(int k=0;k<4;k++){\n"
    "    ivec2 p=ivec2(xs[k&1],ys[k>>1]);\n"
    "    if(u_colorkey!=0 && texelFetch(kt,p,0).x!=0u){ kw+=wt[k]; continue; }\n"
    "    uvec4 c=texelFetch(tx,p,0); acc+=ivec4(c)*wt[k]; }\n"
    "   tex=dvec4(acc)*(1.0/(255.0*65536.0)); keyed=kw>32768;\n"
    "  }\n"
    "  if(keyed && u_colorkey!=0) discard;\n"
    " }\n"
    " if(u_has_tex!=0 && u_colorop!=1){ dvec4 a1=argf(u_carg1,tex,v_difd),a2=argf(u_carg2,tex,v_difd);\n"
    "  col.xyz=dvec3(op1(u_colorop,a1.x,a2.x),op1(u_colorop,a1.y,a2.y),op1(u_colorop,a1.z,a2.z)); } else col.xyz=v_difd.xyz;\n"
    " if(u_has_tex!=0 && u_alphaop!=1){ dvec4 a1=argf(u_aarg1,tex,v_difd),a2=argf(u_aarg2,tex,v_difd);\n"
    "  col.w=op1(u_alphaop,a1.w,a2.w); } else col.w=v_difd.w;\n"
    " if(u_alphatest!=0 && !cmpf(u_alphafunc,col.w*255.0,double(u_alpharef))) discard;\n"
    " if(u_specular!=0) col.xyz=min(col.xyz+v_specd.xyz,dvec3(1));\n"
    " if(u_fog!=0){ double f=clamp(v_specd.w,0.0,1.0); col.xyz=col.xyz*f+dvec3(u_fogcolor)*(1.0-f); }\n"
    " frag=vec4(col);\n"

    "}\n";

static GLuint compile_shader(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        fprintf(stderr, "d3d_draw: shader: %s\n", log);
        exit(1);
    }
    return s;
}
static void gl_init(void) {
    EGLDisplay dpy = EGL_NO_DISPLAY;
    PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (get_platform) dpy = get_platform(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    if (dpy == EGL_NO_DISPLAY) dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, NULL, NULL)) die("EGL will not start");
    eglBindAPI(EGL_OPENGL_API);
    static const EGLint cfg_attrs[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE };
    EGLConfig cfg;
    EGLint ncfg = 0;
    eglChooseConfig(dpy, cfg_attrs, &cfg, 1, &ncfg);
    static const EGLint ctx_attrs[] = {
        EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
        EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE
    };
    EGLContext ctx = eglCreateContext(dpy, ncfg ? cfg : NULL, EGL_NO_CONTEXT, ctx_attrs);
    if (ctx == EGL_NO_CONTEXT) die("no OpenGL 3.3 context (Mesa llvmpipe does it surfaceless)");
    EGLSurface surf = EGL_NO_SURFACE;
    if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
        static const EGLint pb[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
        surf = eglCreatePbufferSurface(dpy, cfg, pb);
        if (!eglMakeCurrent(dpy, surf, surf, ctx)) die("EGL will not make the context current");
    }
    g_prog = glCreateProgram();
    glAttachShader(g_prog, compile_shader(GL_VERTEX_SHADER, VERT));
    glAttachShader(g_prog, compile_shader(GL_FRAGMENT_SHADER, FRAG));
    glLinkProgram(g_prog);
    GLint ok = 0;
    glGetProgramiv(g_prog, GL_LINK_STATUS, &ok);
    if (!ok) die("shader link failed");
    glUseProgram(g_prog);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DITHER);
    glEnable(GL_SCISSOR_TEST);
    glGenVertexArrays(1, &g_vao);
    glBindVertexArray(g_vao);
    glGenBuffers(1, &g_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    /* a quad vertex: qpos2, the triangle, and its rhw-weighted corners
     * (48 floats; see quad_vert_t's layout below and the shader's ins) */
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 48 * 4, (void *)(uintptr_t)0);
    for (int i = 1; i <= 11; i++)
        glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, 48 * 4, (void *)(uintptr_t)((2 + (i - 1) * 4) * 4));
    glVertexAttribPointer(12, 2, GL_FLOAT, GL_FALSE, 48 * 4, (void *)(uintptr_t)(46 * 4));
    for (int i = 0; i < 13; i++) glEnableVertexAttribArray(i);
    fprintf(stderr, "d3d_draw: %s, %s\n", glGetString(GL_VENDOR), glGetString(GL_RENDERER));
}
static int fmt_shift(uint32_t m) { int s = 0; if (!m) return 0; while (!(m & 1u)) m >>= 1, s++; return s; }
static float fmt_chan(uint32_t v, uint32_t m) {
    if (!m) return 1.0f;
    uint32_t x = (v & m) >> fmt_shift(m), max = m >> fmt_shift(m);
    return (float)x / (float)max;
}
/* A texture to the GPU as the runtime's ARGB cache has it (argb_of: a
 * texel's 0..1 as a byte), with its keyed map beside it. */
/* ---- drawing ---- */
typedef struct { float p[4], dif[4], spec[4], uv[2]; } draw_vert_t;   /* a converted D3DTLVERTEX */
typedef struct {
    float qpos[2], ab[4], c[4], rhw[4], bias[4];
    float a0a[4], a0b[4], a01[4], a1b[4], a1c[4], a2a[4], a2b[4], a2c[2];
} quad_vert_t;
static quad_vert_t *g_verts;
static size_t g_nverts, g_capverts;
static void push_qvert(const quad_vert_t *v) {
    if (g_nverts == g_capverts) {
        g_capverts = g_capverts ? g_capverts * 2 : 4096;
        g_verts = (quad_vert_t *)realloc(g_verts, g_capverts * sizeof *g_verts);
        if (!g_verts) die("no memory");
    }
    g_verts[g_nverts++] = *v;
}
static float edge2f(float ax, float ay, float bx, float by, float px, float py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}
static void clip_rect(int *l, int *t, int *r, int *b) {
    *l = g_vp_x, *t = g_vp_y, *r = g_vp_x + g_vp_w, *b = g_vp_y + g_vp_h;
    if (*l < 0) *l = 0;
    if (*t < 0) *t = 0;
    if (*r > g_tw) *r = g_tw;
    if (*b > g_th) *b = g_th;
    if (*r <= *l || *b <= *t) *l = *t = 0, *r = g_tw, *b = g_th;
}
/* A triangle as d3d_raster_triangle takes it: culled, wound, its corners
 * weighted, its bounding box the quad. */
static void push_tri(const draw_vert_t *a, const draw_vert_t *b, const draw_vert_t *c) {
    const draw_vert_t *v[3] = { a, b, c };
    float area = edge2f(a->p[0], a->p[1], b->p[0], b->p[1], c->p[0], c->p[1]);
    if (area == 0 || !isfinite(area)) return;
    if (g_rs[22] == 2 && area > 0) return;
    if (g_rs[22] == 3 && area < 0) return;
    if (area < 0) { const draw_vert_t *t = v[1]; v[1] = v[2], v[2] = t; area = -area; }
    int cl, ct, cr, cb;
    clip_rect(&cl, &ct, &cr, &cb);
    float fminx = v[0]->p[0], fmaxx = v[0]->p[0], fminy = v[0]->p[1], fmaxy = v[0]->p[1];
    for (int i = 1; i < 3; i++) {
        if (v[i]->p[0] < fminx) fminx = v[i]->p[0];
        if (v[i]->p[0] > fmaxx) fmaxx = v[i]->p[0];
        if (v[i]->p[1] < fminy) fminy = v[i]->p[1];
        if (v[i]->p[1] > fmaxy) fmaxy = v[i]->p[1];
    }
    int x0 = (int)ceilf(fminx - .5f), x1 = (int)ceilf(fmaxx - .5f);
    int y0 = (int)ceilf(fminy - .5f), y1 = (int)ceilf(fmaxy - .5f);
    if (x0 < cl) x0 = cl;
    if (y0 < ct) y0 = ct;
    if (x1 > cr) x1 = cr;
    if (y1 > cb) y1 = cb;
    if (x0 >= x1 || y0 >= y1) return;
    quad_vert_t qv;
    memset(&qv, 0, sizeof qv);
    qv.ab[0] = v[0]->p[0], qv.ab[1] = v[0]->p[1], qv.ab[2] = v[1]->p[0], qv.ab[3] = v[1]->p[1];
    qv.c[0] = v[2]->p[0], qv.c[1] = v[2]->p[1], qv.c[2] = 1.f / area;
    {
        const float ex[3] = { v[1]->p[0], v[2]->p[0], v[0]->p[0] }, ey[3] = { v[1]->p[1], v[2]->p[1], v[0]->p[1] };
        const float fx[3] = { v[2]->p[0], v[0]->p[0], v[1]->p[0] }, fy[3] = { v[2]->p[1], v[0]->p[1], v[1]->p[1] };
        for (int i = 0; i < 3; i++) {
            float dx = fx[i] - ex[i], dy = fy[i] - ey[i];
            qv.bias[i] = (dy < 0 || (dy == 0 && dx > 0)) ? 0.f : -1e-6f;   /* top-left fill */
        }
    }
    float att[3][10];
    for (int i = 0; i < 3; i++) {
        float rhw = v[i]->p[3];
        float q = rhw > 0 && isfinite(rhw) ? rhw : 1.f;
        const draw_vert_t *s = g_rs[9] == 1 ? a : v[i];                    /* flat: the first vertex's colour */
        const float in[10] = { s->dif[0], s->dif[1], s->dif[2], s->dif[3],
                               s->spec[0], s->spec[1], s->spec[2], v[i]->spec[3],
                               v[i]->uv[0], v[i]->uv[1] };
        qv.rhw[i] = q;
        for (int k = 0; k < 10; k++) att[i][k] = in[k] * q;
    }
    memcpy(qv.a0a, att[0], 4 * 4), memcpy(qv.a0b, att[0] + 4, 4 * 4);
    qv.a01[0] = att[0][8], qv.a01[1] = att[0][9], qv.a01[2] = att[1][4], qv.a01[3] = att[1][5];
    qv.a1b[0] = att[1][6], qv.a1b[1] = att[1][7], qv.a1b[2] = att[1][8], qv.a1b[3] = att[1][9];
    memcpy(qv.a1c, att[1], 4 * 4), memcpy(qv.a2a, att[2], 4 * 4), memcpy(qv.a2b, att[2] + 4, 4 * 4);
    qv.a2c[0] = att[2][8], qv.a2c[1] = att[2][9];
    const float corners[6][2] = { { (float)x0, (float)y0 }, { (float)x1, (float)y0 }, { (float)x1, (float)y1 },
                                  { (float)x0, (float)y0 }, { (float)x1, (float)y1 }, { (float)x0, (float)y1 } };
    for (int i = 0; i < 6; i++) {
        qv.qpos[0] = corners[i][0], qv.qpos[1] = corners[i][1];
        push_qvert(&qv);
    }
}
/* STATERENDER, as d3d.c's set_rs: TEXTUREHANDLE binds a texture,
 * TEXTUREMAPBLEND becomes stage 0's operations (history-dependent). */
static int g_cur_batch;
static void set_rs(uint32_t s, uint32_t v) {
    if (s < 256) g_rs[s] = v;
    if (s == 1) g_tex_ord[0] = ord_of_handle_at(v, g_cur_batch);
    if (s == 21) {
        uint32_t *t = g_tss[0];
        switch (v) {
        case 1: case 7: t[1] = 2, t[2] = 2, t[4] = 2, t[5] = 2; break;
        case 2: t[1] = 4, t[2] = 2, t[3] = 0, t[4] = 2, t[5] = 2; break;
        case 3: t[1] = 13, t[2] = 2, t[3] = 0, t[4] = 3, t[6] = 0; break;
        case 4: t[1] = 4, t[2] = 2, t[3] = 0, t[4] = 4, t[5] = 2, t[6] = 0; break;
        case 8: t[1] = 7, t[2] = 2, t[3] = 0, t[4] = 3, t[6] = 0; break;
        }
    }
}
static GLenum blend_of(uint32_t f) {
    switch (f) {
    case 1: return GL_ZERO;
    case 3: return GL_SRC_COLOR;
    case 4: return GL_ONE_MINUS_SRC_COLOR;
    case 5: return GL_SRC_ALPHA;
    case 6: return GL_ONE_MINUS_SRC_ALPHA;
    case 7: return GL_DST_ALPHA;
    case 8: return GL_ONE_MINUS_DST_ALPHA;
    case 9: return GL_DST_COLOR;
    case 10: return GL_ONE_MINUS_DST_COLOR;
    case 11: return GL_SRC_ALPHA_SATURATE;
    default: return GL_ONE;
    }
}
static float f32(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static void convert_vert(const uint8_t *v, draw_vert_t *o) {
    uint32_t dif, spec;
    memcpy(&dif, v + 16, 4), memcpy(&spec, v + 20, 4);
    o->p[0] = f32(v), o->p[1] = f32(v + 4), o->p[2] = f32(v + 8), o->p[3] = f32(v + 12);
    o->dif[0] = (float)((dif >> 16) & 0xFF) / 255.f, o->dif[1] = (float)((dif >> 8) & 0xFF) / 255.f;
    o->dif[2] = (float)(dif & 0xFF) / 255.f, o->dif[3] = (float)(dif >> 24) / 255.f;
    o->spec[0] = (float)((spec >> 16) & 0xFF) / 255.f, o->spec[1] = (float)((spec >> 8) & 0xFF) / 255.f;
    o->spec[2] = (float)(spec & 0xFF) / 255.f, o->spec[3] = (float)(spec >> 24) / 255.f;   /* fog */
    o->uv[0] = f32(v + 24), o->uv[1] = f32(v + 28);
}
/* The uniforms and fixed state for one TRIANGLE list, as state_of reads them. */
static void apply_state(void) {
    if (g_rs[7]) die("a batch enables the depth test: not drawn (Hellbender draws with it off)");
    int ord = g_tex_ord[0];
    int has = ord >= 0 && ord < g_ntex;
    glUniform2f(U("u_size"), (float)g_tw, (float)g_th);
    glUniform1i(U("u_has_tex"), has);
    glUniform1i(U("u_colorkey"), g_rs[41] != 0);
    glUniform1i(U("u_bilinear"), g_tss[0][16] == 2 || g_tss[0][16] == 3 || g_rs[17] == 2);
    glUniform1i(U("u_wrapu"), g_tss[0][13] == 1);
    glUniform1i(U("u_wrapv"), g_tss[0][14] == 1);
    glUniform1i(U("u_colorop"), (int)g_tss[0][1]);
    glUniform1i(U("u_carg1"), (int)g_tss[0][2]);
    glUniform1i(U("u_carg2"), (int)g_tss[0][3]);
    glUniform1i(U("u_alphaop"), (int)g_tss[0][4]);
    glUniform1i(U("u_aarg1"), (int)g_tss[0][5]);
    glUniform1i(U("u_aarg2"), (int)g_tss[0][6]);
    glUniform1i(U("u_alphatest"), g_rs[15] != 0);
    glUniform1i(U("u_alphafunc"), (int)g_rs[25]);
    glUniform1f(U("u_alpharef"), (float)(g_rs[24] & 0xFF));
    glUniform1i(U("u_specular"), g_rs[29] != 0);
    glUniform1i(U("u_fog"), g_rs[28] != 0);
    glUniform3f(U("u_fogcolor"), (float)((g_rs[34] >> 16) & 0xFF) / 255.f,
                (float)((g_rs[34] >> 8) & 0xFF) / 255.f, (float)(g_rs[34] & 0xFF) / 255.f);
    uint32_t tf = g_rs[60];
    glUniform4f(U("u_tfactor"), (float)((tf >> 16) & 0xFF) / 255.f, (float)((tf >> 8) & 0xFF) / 255.f,
                (float)(tf & 0xFF) / 255.f, (float)(tf >> 24) / 255.f);
    if (has) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_tex[ord].gltex);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, g_tex[ord].glkey);
        glActiveTexture(GL_TEXTURE0);
    }
    glUniform1i(U("tx"), 0);
    glUniform1i(U("kt"), 1);
    int cl = g_vp_x, ct = g_vp_y, cr = g_vp_x + g_vp_w, cb = g_vp_y + g_vp_h;
    if (cl < 0) cl = 0;
    if (ct < 0) ct = 0;
    if (cr > g_tw) cr = g_tw;
    if (cb > g_th) cb = g_th;
    if (cr <= cl || cb <= ct) cl = ct = 0, cr = g_tw, cb = g_th;
    glScissor(cl, g_th - cb, cr - cl, cb - ct);          /* GL's window runs up, the screen's down */
    if (g_rs[27]) {
        glEnable(GL_BLEND);
        GLenum sf = blend_of(g_rs[19]), df = blend_of(g_rs[20]);
        if (g_rs[19] == 12) sf = GL_SRC_ALPHA, df = GL_ONE_MINUS_SRC_ALPHA;         /* BOTHSRCALPHA */
        if (g_rs[19] == 13) sf = GL_ONE_MINUS_SRC_ALPHA, df = GL_SRC_ALPHA;          /* BOTHINVSRCALPHA */
        glBlendFunc(sf, df);
    } else {
        glDisable(GL_BLEND);
    }
}
static void draw_list(void) {
    if (!g_nverts) return;
    apply_state();
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(g_nverts * sizeof *g_verts), g_verts, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)g_nverts);
    g_nverts = 0;
}
/* One Execute buffer, instruction by instruction, as dv1_Execute runs it. */
static void run_batch(int bi) {
    const batch_t *b = &g_batch[bi];
    const uint8_t *buf = g_blob + b->off;
    uint32_t size = b->size, voff = b->voff, vcount = b->vcount, ioff = b->ioff, ilen = b->ilen;
    if (voff > size || (uint64_t)voff + (uint64_t)vcount * 32u > size) vcount = 0;
    if (ioff > size || (uint64_t)ioff + ilen > size) ilen = 0;
    const uint8_t *p = buf + ioff, *end = buf + ioff + ilen;
    g_cur_batch = bi;
    while (p + 4 <= end) {
        uint8_t op = p[0], sz = p[1];
        uint16_t cnt = (uint16_t)(p[2] | p[3] << 8);
        const uint8_t *q = p + 4;
        p = q + (size_t)sz * cnt;
        if (p > end) break;
        if (op == 11) break;
        if (op == 9) {                                   /* PROCESSVERTICES (copy) */
            for (uint32_t k = 0; k < cnt; k++, q += sz) {
                uint32_t n;
                uint16_t start, dest;
                memcpy(&start, q + 4, 2), memcpy(&dest, q + 6, 2), memcpy(&n, q + 8, 4);
                if ((uint32_t)start + n > vcount || (uint32_t)dest + n > TLV_MAX) continue;
                memcpy(g_tlv + (size_t)dest * 32u, buf + voff + (size_t)start * 32u, (size_t)n * 32u);
                if ((uint32_t)dest + n > g_ntlv) g_ntlv = (uint32_t)dest + n;
            }
        } else if (op == 8) {                            /* STATERENDER */
            draw_list();                                 /* nothing pending carries a state change */
            for (uint32_t k = 0; k < cnt; k++, q += sz) {
                uint32_t s, v;
                memcpy(&s, q, 4), memcpy(&v, q + 4, 4);
                set_rs(s, v);
            }
        } else if (op == 3) {                            /* TRIANGLE */
            draw_list();
            for (uint32_t k = 0; k < cnt; k++, q += sz) {
                uint16_t ia, ib, ic;
                memcpy(&ia, q, 2), memcpy(&ib, q + 2, 2), memcpy(&ic, q + 4, 2);
                if (ia >= g_ntlv || ib >= g_ntlv || ic >= g_ntlv) continue;
                draw_vert_t a, bb, c;
                convert_vert(g_tlv + (size_t)ia * 32u, &a);
                convert_vert(g_tlv + (size_t)ib * 32u, &bb);
                convert_vert(g_tlv + (size_t)ic * 32u, &c);
                push_tri(&a, &bb, &c);                   /* cull, winding and flat in there, as the runtime's */
            }
            draw_list();
        }
        /* every other instruction does nothing the record has to answer for, as in the runtime */
    }
    draw_list();
}

static void upload_textures(void) {
    for (int i = 0; i < g_ntex; i++) {
        texture_t *t = &g_tex[i];
        size_t n = (size_t)t->w * (size_t)t->h;
        uint32_t *argb = (uint32_t *)malloc(n * 4);
        uint8_t *keyed = (uint8_t *)malloc(n);
        if (!argb || !keyed) die("no memory");
        uint32_t lo = t->ck_lo, hi = t->ck_hi < t->ck_lo ? t->ck_lo : t->ck_hi;
        for (int y = 0; y < t->h; y++) {
            for (int x = 0; x < t->w; x++) {
                const uint8_t *row = g_blob + t->off + (size_t)y * (size_t)t->pitch;
                uint32_t v = t->bpp == 16 ? ((const uint16_t *)row)[x]
                             : t->bpp == 32 ? ((const uint32_t *)row)[x]
                                            : t->bpp == 8 ? row[x] : 0;
                if (t->bpp != 16 && t->bpp != 32 && t->bpp != 8) die("a texture format this cannot unpack");
                float c[4] = { fmt_chan(v, t->rmask), fmt_chan(v, t->gmask), fmt_chan(v, t->bmask),
                               t->amask ? fmt_chan(v, t->amask) : 1.0f };
                if (t->bpp == 8) c[0] = c[1] = c[2] = (float)v / 255.f, c[3] = 1.0f;   /* no palette in a record: not Hellbender's case */
                /* GL_RGBA_INTEGER bytes run R, G, B, A in memory: red lowest */
                argb[(size_t)y * (size_t)t->w + x] =
                    (uint32_t)(c[0] * 255.f + .5f) | (uint32_t)(c[1] * 255.f + .5f) << 8 |
                    (uint32_t)(c[2] * 255.f + .5f) << 16 | (uint32_t)(c[3] * 255.f + .5f) << 24;
                keyed[(size_t)y * (size_t)t->w + x] = (uint8_t)(t->ck_src && v >= lo && v <= hi);
            }
        }
        glGenTextures(1, &t->gltex);
        glBindTexture(GL_TEXTURE_2D, t->gltex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8UI, t->w, t->h, 0, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, argb);
        glGenTextures(1, &t->glkey);
        glBindTexture(GL_TEXTURE_2D, t->glkey);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, t->w, t->h, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, keyed);
        free(argb);
        free(keyed);
    }
}

/* The target as a float framebuffer (rows flipped: GL's framebuffer
 * runs up, the record's down). Float, not the target's own 565, so that
 * packing back is this file's, done as the runtime's fmt_pack does it
 * (round half up), not the GL's fixed-point conversion, whose last step
 * is the implementation's choice.
 *
 * Each batch is drawn onto the picture as that batch found it (its
 * base picture in the record; records without one fall back to the
 * previous batch's reference). Between batches the CPU draws its 2D
 * into the target (docs/direct3d.md), which no drawer of batches can
 * reproduce; a blended batch reads that 2D as its destination, so it
 * has to be there. The comparison is per batch, as item 8c has it. */
static void target_load(uint64_t off, uint64_t len) {
    size_t npix = (size_t)g_tw * (size_t)g_th;
    float *pixels = (float *)malloc(npix * 4 * sizeof(float));
    if (!pixels) die("no memory");
    if (len < (uint64_t)g_tpitch * (uint64_t)(g_th - 1) + (uint64_t)g_tw * 2u) die("a short reference picture");
    for (int y = 0; y < g_th; y++) {
        const uint16_t *row = (const uint16_t *)(g_blob + off + (size_t)y * (size_t)g_tpitch);
        float *dst = pixels + (size_t)(g_th - 1 - y) * (size_t)g_tw * 4;
        for (int x = 0; x < g_tw; x++) {
            uint32_t v = row[x];
            dst[x * 4 + 0] = fmt_chan(v, g_tmask[0]);
            dst[x * 4 + 1] = fmt_chan(v, g_tmask[1]);
            dst[x * 4 + 2] = fmt_chan(v, g_tmask[2]);
            dst[x * 4 + 3] = g_tmask[3] ? fmt_chan(v, g_tmask[3]) : 1.0f;
        }
    }
    glBindTexture(GL_TEXTURE_2D, g_target_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, g_tw, g_th, 0, GL_RGBA, GL_FLOAT, pixels);
    free(pixels);
}
static void target_init(void) {
    if (g_tbpp != 16) die("a target format this cannot pack (16-bit targets are)");
    glGenTextures(1, &g_target_tex);
    glBindTexture(GL_TEXTURE_2D, g_target_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    target_load(g_init_off, g_init_len);
    glGenFramebuffers(1, &g_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_target_tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) die("framebuffer incomplete");
    glViewport(0, 0, g_tw, g_th);
}
/* The picture packed as the runtime packs it (fmt_pack: round half up),
 * top row first, tightly packed. */
static uint32_t pack_pixel(const float *c) {
    uint32_t v = 0;
    for (int k = 0; k < 4; k++) {
        if (!g_tmask[k]) continue;
        float x = c[k] < 0 ? 0 : c[k] > 1 ? 1 : c[k];
        uint32_t max = g_tmask[k] >> fmt_shift(g_tmask[k]);
        v |= (uint32_t)(x * (float)max + .5f) << fmt_shift(g_tmask[k]);
    }
    return v;
}
static uint8_t *readback(void) {
    size_t npix = (size_t)g_tw * (size_t)g_th;
    float *raw = (float *)malloc(npix * 4 * sizeof(float));
    uint16_t *out = (uint16_t *)malloc(npix * 2u);
    if (!raw || !out) die("no memory");
    glFinish();
    glReadPixels(0, 0, g_tw, g_th, GL_RGBA, GL_FLOAT, raw);
    for (int y = 0; y < g_th; y++)
        for (int x = 0; x < g_tw; x++)
            out[(size_t)y * (size_t)g_tw + x] =
                (uint16_t)pack_pixel(raw + ((size_t)(g_th - 1 - y) * (size_t)g_tw + x) * 4);
    free(raw);
    return (uint8_t *)out;
}
static void write_file(const char *path, const uint8_t *p, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(p, 1, n, f) != n) { fprintf(stderr, "d3d_draw: cannot write %s\n", path); exit(1); }
    fclose(f);
}
#include <sys/stat.h>
int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: d3d_draw RECORD.d3dframes OUTDIR\n");
        return 2;
    }
    parse_record(argv[1]);
    mkdir(argv[2], 0777);
    gl_init();
    upload_textures();
    target_init();
    char path[1024];
    uint8_t *last = NULL;
    for (int i = 0; i < g_nbatch; i++) {
        if (g_batch[i].baselen) target_load(g_batch[i].baseoff, g_batch[i].baselen);
        else if (i) target_load(g_batch[i - 1].refoff, g_batch[i - 1].reflen);
        run_batch(i);
        free(last);
        last = readback();
        snprintf(path, sizeof path, "%s/batch-%u.raw", argv[2], g_batch[i].batch);
        write_file(path, last, (size_t)g_tw * 2u * (size_t)g_th);
        printf("batch %u: %s fnv %#llx\n", g_batch[i].batch, path,
               (unsigned long long)fnv_of(last, (size_t)g_tw * 2u * (size_t)g_th));
    }
    /* the frame's end, for eyes: unpacked with the runtime's rounding */
    snprintf(path, sizeof path, "%s/final.ppm", argv[2]);
    FILE *ppm = fopen(path, "wb");
    if (!ppm) die("cannot write final.ppm");
    fprintf(ppm, "P6\n%d %d\n255\n", g_tw, g_th);
    for (size_t i = 0; i < (size_t)g_tw * (size_t)g_th; i++) {
        uint32_t v = ((const uint16_t *)last)[i];
        uint8_t rgb[3] = { (uint8_t)(fmt_chan(v, g_tmask[0]) * 255.f + .5f),
                           (uint8_t)(fmt_chan(v, g_tmask[1]) * 255.f + .5f),
                           (uint8_t)(fmt_chan(v, g_tmask[2]) * 255.f + .5f) };
        fwrite(rgb, 1, 3, ppm);
    }
    fclose(ppm);
    printf("frame %u: %d batches drawn into %s\n", g_frame_no, g_nbatch, argv[2]);
    return 0;
}



