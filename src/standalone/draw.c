/* draw.c - see draw.h */
#include "draw.h"
#include "mesh.h"
#include "shaders_spv.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CHUNK = 16, CHUNKS = OHB_MAP / CHUNK, CHUNK_FACES = CHUNK * CHUNK * OHB_CELL_FACES };
#define COLOURS SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM
#define DEPTHS  SDL_GPU_TEXTUREFORMAT_D32_FLOAT

/* struct View of shaders/view.glsl. */
typedef struct {
    float clip[16];
    float eye[4], right[4], up[4], ahead[4], fog[4], reach[4], sky[4], flash[4];
} OhbView;

typedef struct { SDL_GPUBuffer *corners; Uint32 faces; } Chunk;

struct OhbDraw {
    SDL_GPUDevice *dev;
    OhbDrawOptions options;
    SDL_GPUSampleCount samples;
    SDL_GPUGraphicsPipeline *world, *sky;
    SDL_GPUSampler *clamped, *tiled;
    SDL_GPUBuffer *around, *layers;                      /* the order of a face's corners; each texture number's layer */
    SDL_GPUTexture *art, *clouds, *many, *depth, *picture;
    int w, h;
    Chunk chunk[CHUNKS][CHUNKS];
};

/* ---- making things */
static SDL_GPUShader *shader(SDL_GPUDevice *dev, const uint32_t *code, size_t size, SDL_GPUShaderStage stage, int samplers, int buffers) {
    SDL_GPUShaderCreateInfo i = { size, (const Uint8 *)code, "main", SDL_GPU_SHADERFORMAT_SPIRV, stage, (Uint32)samplers, 0, (Uint32)buffers, 1, 0 };
    return SDL_CreateGPUShader(dev, &i);
}
#define SHADER(code, stage, samplers, buffers) shader(d->dev, code, sizeof code, SDL_GPU_SHADERSTAGE_##stage, samplers, buffers)

static SDL_GPUGraphicsPipeline *pipeline(OhbDraw *d, SDL_GPUShader *vert, SDL_GPUShader *frag, const SDL_GPUVertexAttribute *a, int n,
                                         Uint32 stride, int deep) {
    SDL_GPUVertexBufferDescription b = { 0, stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 };
    SDL_GPUColorTargetDescription c = { COLOURS, { 0 } };
    SDL_GPUGraphicsPipelineCreateInfo i = { 0 };
    i.vertex_shader = vert, i.fragment_shader = frag;
    i.vertex_input_state = (SDL_GPUVertexInputState){ &b, n ? 1u : 0u, a, (Uint32)n };
    i.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    i.rasterizer_state.cull_mode = deep ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
    i.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    i.multisample_state.sample_count = d->samples;
    i.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER;     /* nearer is more */
    i.depth_stencil_state.enable_depth_test = i.depth_stencil_state.enable_depth_write = deep;
    i.target_info = (SDL_GPUGraphicsPipelineTargetInfo){ &c, 1, DEPTHS, true, 0, 0, 0 };
    SDL_GPUGraphicsPipeline *p = vert && frag ? SDL_CreateGPUGraphicsPipeline(d->dev, &i) : NULL;
    SDL_ReleaseGPUShader(d->dev, vert), SDL_ReleaseGPUShader(d->dev, frag);
    return p;
}

/* A buffer on the card with these bytes in it; into is one there already. */
static SDL_GPUBuffer *buffer(OhbDraw *d, SDL_GPUBuffer *into, SDL_GPUBufferUsageFlags use, const void *data, size_t size) {
    SDL_GPUBufferCreateInfo b = { use, (Uint32)size, 0 };
    SDL_GPUTransferBufferCreateInfo t = { SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, (Uint32)size, 0 };
    SDL_GPUBuffer *made = into ? into : SDL_CreateGPUBuffer(d->dev, &b);
    SDL_GPUTransferBuffer *up = SDL_CreateGPUTransferBuffer(d->dev, &t);
    void *p = up ? SDL_MapGPUTransferBuffer(d->dev, up, false) : NULL;
    SDL_GPUCommandBuffer *c = made && p ? SDL_AcquireGPUCommandBuffer(d->dev) : NULL;
    if (p) memcpy(p, data, size), SDL_UnmapGPUTransferBuffer(d->dev, up);
    if (c) {
        SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
        SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){ up, 0 }, &(SDL_GPUBufferRegion){ made, 0, (Uint32)size }, into != NULL);
        SDL_EndGPUCopyPass(pass);
        SDL_SubmitGPUCommandBuffer(c);
    }
    SDL_ReleaseGPUTransferBuffer(d->dev, up);
    return made;
}

/* A stack of square pictures, with smaller ones of each for the distance. */
static SDL_GPUTexture *pictures(OhbDraw *d, const uint32_t *texels, int side, int n, SDL_GPUTextureType type) {
    Uint32 levels = 1;
    for (int s = side; s > 1; s /= 2) levels++;
    SDL_GPUTextureCreateInfo i = { type, COLOURS, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, (Uint32)side, (Uint32)side,
                                   (Uint32)n, levels, SDL_GPU_SAMPLECOUNT_1, 0 };
    size_t each = (size_t)side * (size_t)side * 4;
    SDL_GPUTransferBufferCreateInfo t = { SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, (Uint32)(each * (size_t)n), 0 };
    SDL_GPUTexture *made = SDL_CreateGPUTexture(d->dev, &i);
    SDL_GPUTransferBuffer *up = SDL_CreateGPUTransferBuffer(d->dev, &t);
    void *p = up ? SDL_MapGPUTransferBuffer(d->dev, up, false) : NULL;
    SDL_GPUCommandBuffer *c = made && p ? SDL_AcquireGPUCommandBuffer(d->dev) : NULL;
    if (p) memcpy(p, texels, each * (size_t)n), SDL_UnmapGPUTransferBuffer(d->dev, up);
    if (c) {
        SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
        for (int k = 0; k < n; k++)
            SDL_UploadToGPUTexture(pass, &(SDL_GPUTextureTransferInfo){ up, (Uint32)(each * (size_t)k), (Uint32)side, (Uint32)side },
                                   &(SDL_GPUTextureRegion){ made, 0, (Uint32)k, 0, 0, 0, (Uint32)side, (Uint32)side, 1 }, false);
        SDL_EndGPUCopyPass(pass);
        SDL_GenerateMipmapsForGPUTexture(c, made);
        SDL_SubmitGPUCommandBuffer(c);
    }
    SDL_ReleaseGPUTransferBuffer(d->dev, up);
    return made;
}
static SDL_GPUSampler *sampler(OhbDraw *d, SDL_GPUSamplerAddressMode mode) {
    SDL_GPUSamplerCreateInfo i = { 0 };
    i.min_filter = i.mag_filter = SDL_GPU_FILTER_LINEAR, i.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    i.address_mode_u = i.address_mode_v = i.address_mode_w = mode;
    i.enable_anisotropy = true, i.max_anisotropy = 16.0f, i.max_lod = 16.0f;
    return SDL_CreateGPUSampler(d->dev, &i);
}

OhbDraw *ohb_draw_open(SDL_GPUDevice *dev, const OhbDrawOptions *options) {
    OhbDraw *d = (OhbDraw *)calloc(1, sizeof *d);
    if (!d) return NULL;
    d->dev = dev, d->options = *options;
    if (d->options.sight <= 0.0f) d->options.sight = 1.0f;
    for (int n = options->antialias, s = SDL_GPU_SAMPLECOUNT_8; s > SDL_GPU_SAMPLECOUNT_1; s--)
        if (n >= 1 << s && SDL_GPUTextureSupportsSampleCount(dev, COLOURS, (SDL_GPUSampleCount)s) &&
            SDL_GPUTextureSupportsSampleCount(dev, DEPTHS, (SDL_GPUSampleCount)s)) { d->samples = (SDL_GPUSampleCount)s; break; }
    const SDL_GPUVertexAttribute corner[] = {
        { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(OhbCorner, cell_x) },
        { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT2, offsetof(OhbCorner, height) },
        { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(OhbCorner, u) }
    };
    d->world = pipeline(d, SHADER(spv_world_vert, VERTEX, 0, 1), SHADER(spv_world_frag, FRAGMENT, 1, 0), corner, 3, sizeof(OhbCorner), 1);
    d->sky = pipeline(d, SHADER(spv_sky_vert, VERTEX, 0, 0), SHADER(spv_sky_frag, FRAGMENT, 1, 0), NULL, 0, 0, 0);
    d->clamped = sampler(d, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE), d->tiled = sampler(d, SDL_GPU_SAMPLERADDRESSMODE_REPEAT);
    uint16_t *order = (uint16_t *)malloc((size_t)CHUNK_FACES * 6 * sizeof *order);
    static const uint8_t two[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; order && i < CHUNK_FACES * 6; i++) order[i] = (uint16_t)(i / 6 * 4 + two[i % 6]);
    if (order) d->around = buffer(d, NULL, SDL_GPU_BUFFERUSAGE_INDEX, order, (size_t)CHUNK_FACES * 6 * sizeof *order);
    free(order);
    if (d->world && d->sky && d->clamped && d->tiled && d->around) return d;
    ohb_draw_close(d);
    return NULL;
}

/* ---- a level */
static void let_go(OhbDraw *d) {
    for (int z = 0; z < CHUNKS; z++) for (int x = 0; x < CHUNKS; x++) SDL_ReleaseGPUBuffer(d->dev, d->chunk[z][x].corners);
    memset(d->chunk, 0, sizeof d->chunk);
    SDL_ReleaseGPUBuffer(d->dev, d->layers);
    SDL_ReleaseGPUTexture(d->dev, d->art), SDL_ReleaseGPUTexture(d->dev, d->clouds);
    d->layers = NULL, d->art = d->clouds = NULL;
}
static int chunk(OhbDraw *d, const OhbWorld *w, int cx, int cz) {
    OhbFace *f = (OhbFace *)malloc(sizeof *f * CHUNK_FACES);
    int n = 0;
    if (!f) return 0;
    for (int z = cz * CHUNK; z < (cz + 1) * CHUNK; z++)
        for (int x = cx * CHUNK; x < (cx + 1) * CHUNK; x++) n += ohb_cell_faces(&w->terrain, &w->file, x, z, f + n);
    Chunk *c = &d->chunk[cz][cx];
    c->faces = (Uint32)n;
    if (n) c->corners = buffer(d, NULL, SDL_GPU_BUFFERUSAGE_VERTEX, f, sizeof *f * (size_t)n);
    free(f);
    return !n || c->corners;
}
int ohb_draw_level(OhbDraw *d, const OhbWorld *w) {
    enum { EACH = OHB_TEXELS * OHB_TEXELS };
    int ok = 1, n = w->terrain.textures;
    let_go(d);
    uint32_t *texels = (uint32_t *)calloc((size_t)(n ? n : 1) * EACH, sizeof *texels), *layer = (uint32_t *)calloc((size_t)(n ? n : 1), sizeof *layer);
    if (!texels || !layer) { free(texels), free(layer); return 0; }
    for (int i = 0; i < n; i++) {
        layer[i] = (uint32_t)i;
        ohb_texture_load(texels + (size_t)i * EACH, w->game, w->startup, &w->palette, w->terrain.texture[i], d->options.artists_colours);
    }
    d->art = pictures(d, texels, OHB_TEXELS, n ? n : 1, SDL_GPU_TEXTURETYPE_2D_ARRAY);
    d->layers = buffer(d, NULL, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, layer, sizeof *layer * (size_t)(n ? n : 1));
    memset(texels, 0, EACH * sizeof *texels);
    ohb_texture_load(texels, w->game, w->startup, &w->palette, w->file.sky, d->options.artists_colours);
    d->clouds = pictures(d, texels, OHB_TEXELS, 1, SDL_GPU_TEXTURETYPE_2D);
    for (int z = 0; z < CHUNKS && ok; z++) for (int x = 0; x < CHUNKS && ok; x++) ok = chunk(d, w, x, z);
    free(texels), free(layer);
    return ok && d->art && d->layers && d->clouds;
}

/* ---- a picture */
static int targets(OhbDraw *d, int w, int h) {
    if (d->picture && d->w == w && d->h == h) return 1;
    SDL_ReleaseGPUTexture(d->dev, d->many), SDL_ReleaseGPUTexture(d->dev, d->depth), SDL_ReleaseGPUTexture(d->dev, d->picture);
    SDL_GPUTextureCreateInfo i = { SDL_GPU_TEXTURETYPE_2D, COLOURS, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                   (Uint32)w, (Uint32)h, 1, 1, SDL_GPU_SAMPLECOUNT_1, 0 };
    d->picture = SDL_CreateGPUTexture(d->dev, &i);
    i.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, i.sample_count = d->samples;
    d->many = d->samples == SDL_GPU_SAMPLECOUNT_1 ? NULL : SDL_CreateGPUTexture(d->dev, &i);
    i.format = DEPTHS, i.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    d->depth = SDL_CreateGPUTexture(d->dev, &i);
    d->w = w, d->h = h;
    return d->picture && d->depth && (d->many || d->samples == SDL_GPU_SAMPLECOUNT_1);
}

static void colour(float out[4], uint32_t rgba) {
    for (int i = 0; i < 3; i++) out[i] = (float)(rgba >> 8 * i & 255) / 255.0f;
}
static void look(const OhbDraw *d, const OhbWorld *w, const OhbCamera *c, OhbView *v) {
    const float near = 0.1f, tall = c->tall, wide = tall * (float)d->w / (float)d->h;
    memset(v, 0, sizeof *v);
    for (int i = 0; i < 3; i++) {                        /* depth is near / z: 1 at the nearest, 0 far away */
        v->clip[4 * i] = c->right[i] / wide, v->clip[4 * i + 1] = c->up[i] / tall, v->clip[4 * i + 3] = c->ahead[i];
        v->right[i] = c->right[i], v->up[i] = c->up[i], v->ahead[i] = c->ahead[i];
    }
    v->clip[14] = near;
    v->right[3] = wide, v->up[3] = tall;
    v->eye[0] = (float)((uint32_t)c->at[0] & 0x3FFFFFF) / 65536.0f, v->eye[1] = (float)c->at[1] / 65536.0f;
    v->eye[2] = (float)((uint32_t)c->at[2] & 0x3FFFFFF) / 65536.0f, v->eye[3] = (float)w->seconds;
    colour(v->fog, w->palette.fog);
    v->reach[0] = 48.0f * d->options.sight, v->reach[1] = 16.0f * d->options.sight, v->reach[2] = v->reach[3] = 256.0f;
    v->sky[0] = (float)w->file.clouds / 2.0f, v->sky[1] = (float)w->drift[0], v->sky[2] = (float)w->drift[1];
    v->sky[3] = w->palette.stars ? 1.0f : 0.0f;
    v->flash[0] = w->lightning ? 1.0f : 0.0f;
}

/* Whether any of a chunk can be in the picture: its square against the eye's sides, seen from above. */
static int in_sight(const OhbCamera *c, const OhbView *v, int cx, int cz, float reach) {
    const float side = CHUNK * 8.0f;
    float x = ((float)cx + 0.5f) * side - v->eye[0], z = ((float)cz + 0.5f) * side - v->eye[2];
    x -= 1024.0f * floorf((x + 512.0f) / 1024.0f), z -= 1024.0f * floorf((z + 512.0f) / 1024.0f);
    float dx = fabsf(x) - side * 0.5f, dz = fabsf(z) - side * 0.5f;
    if ((dx > 0 ? dx : 0) * (dx > 0 ? dx : 0) + (dz > 0 ? dz : 0) * (dz > 0 ? dz : 0) > reach * reach) return 0;
    if (fabsf(c->ahead[1]) > 0.5f) return 1;             /* looking down or up: not worth it */
    /* A chunk is as high as the world, 256 units, and its middle is within 91 of its corners. */
    return x * c->ahead[0] + z * c->ahead[2] > -(91.0f + 256.0f * fabsf(c->ahead[1]));
}

SDL_GPUTexture *ohb_draw_picture(OhbDraw *d, const OhbWorld *w, const OhbCamera *camera, int pw, int ph) {
    OhbView v;
    if (!d->art || !targets(d, pw, ph)) return NULL;
    look(d, w, camera, &v);
    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(d->dev);
    if (!c) return NULL;
    SDL_PushGPUVertexUniformData(c, 0, &v, sizeof v), SDL_PushGPUFragmentUniformData(c, 0, &v, sizeof v);
    SDL_GPUColorTargetInfo t = { 0 };
    t.texture = d->many ? d->many : d->picture, t.load_op = SDL_GPU_LOADOP_DONT_CARE;
    t.store_op = d->many ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE, t.resolve_texture = d->many ? d->picture : NULL;
    t.cycle = d->many != NULL, t.cycle_resolve_texture = false;
    SDL_GPUDepthStencilTargetInfo z = { 0 };
    z.texture = d->depth, z.clear_depth = 0.0f, z.load_op = SDL_GPU_LOADOP_CLEAR, z.store_op = SDL_GPU_STOREOP_DONT_CARE, z.cycle = true;
    z.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, z.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *p = SDL_BeginGPURenderPass(c, &t, 1, &z);
    SDL_BindGPUGraphicsPipeline(p, d->sky);
    SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ d->clouds, d->tiled }, 1);
    SDL_DrawGPUPrimitives(p, 3, 1, 0, 0);
    SDL_BindGPUGraphicsPipeline(p, d->world);
    SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ d->art, d->clamped }, 1);
    SDL_BindGPUVertexStorageBuffers(p, 0, &d->layers, 1);
    SDL_BindGPUIndexBuffer(p, &(SDL_GPUBufferBinding){ d->around, 0 }, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    for (int cz = 0; cz < CHUNKS; cz++) for (int cx = 0; cx < CHUNKS; cx++) {
        const Chunk *k = &d->chunk[cz][cx];
        if (!k->faces || !in_sight(camera, &v, cx, cz, v.reach[0] + v.reach[1])) continue;
        SDL_BindGPUVertexBuffers(p, 0, &(SDL_GPUBufferBinding){ k->corners, 0 }, 1);
        SDL_DrawGPUIndexedPrimitives(p, k->faces * 6, 1, 0, 0, 0);
    }
    SDL_EndGPURenderPass(p);
    if (!SDL_SubmitGPUCommandBuffer(c)) return NULL;
    return d->picture;
}

SDL_Surface *ohb_draw_read(OhbDraw *d) {
    if (!d->picture) return NULL;
    SDL_GPUTransferBufferCreateInfo i = { SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, (Uint32)(d->w * d->h * 4), 0 };
    SDL_GPUTransferBuffer *down = SDL_CreateGPUTransferBuffer(d->dev, &i);
    SDL_GPUCommandBuffer *c = down ? SDL_AcquireGPUCommandBuffer(d->dev) : NULL;
    SDL_Surface *s = NULL;
    if (c) {
        SDL_GPUCopyPass *p = SDL_BeginGPUCopyPass(c);
        SDL_DownloadFromGPUTexture(p, &(SDL_GPUTextureRegion){ d->picture, 0, 0, 0, 0, 0, (Uint32)d->w, (Uint32)d->h, 1 },
                                   &(SDL_GPUTextureTransferInfo){ down, 0, 0, 0 });
        SDL_EndGPUCopyPass(p);
        SDL_GPUFence *f = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
        if (f) SDL_WaitForGPUFences(d->dev, true, &f, 1), SDL_ReleaseGPUFence(d->dev, f);
        const Uint8 *from = f ? (const Uint8 *)SDL_MapGPUTransferBuffer(d->dev, down, false) : NULL;
        s = from ? SDL_CreateSurface(d->w, d->h, SDL_PIXELFORMAT_RGBA32) : NULL;
        for (int y = 0; s && y < d->h; y++) memcpy((Uint8 *)s->pixels + y * s->pitch, from + (size_t)y * (size_t)d->w * 4, (size_t)d->w * 4);
        if (from) SDL_UnmapGPUTransferBuffer(d->dev, down);
    }
    SDL_ReleaseGPUTransferBuffer(d->dev, down);
    return s;
}

void ohb_draw_close(OhbDraw *d) {
    if (!d) return;
    let_go(d);
    SDL_ReleaseGPUGraphicsPipeline(d->dev, d->world), SDL_ReleaseGPUGraphicsPipeline(d->dev, d->sky);
    SDL_ReleaseGPUSampler(d->dev, d->clamped), SDL_ReleaseGPUSampler(d->dev, d->tiled);
    SDL_ReleaseGPUBuffer(d->dev, d->around);
    SDL_ReleaseGPUTexture(d->dev, d->many), SDL_ReleaseGPUTexture(d->dev, d->depth), SDL_ReleaseGPUTexture(d->dev, d->picture);
    free(d);
}
