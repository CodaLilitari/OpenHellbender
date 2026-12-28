/* draw.c - see draw.h */
#include "draw.h"
#include "mesh.h"
#include "pictures.h"
#include "shaders_spv.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CHUNK = OHB_PATCH, CHUNKS = OHB_PATCHES, CHUNK_FACES = CHUNK * CHUNK * OHB_CELL_FACES };
#define COLOURS SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM
#define DEPTHS  SDL_GPU_TEXTUREFORMAT_D32_FLOAT

/* struct View of shaders/view.glsl. */
typedef struct {
    float clip[16];
    float eye[4], right[4], up[4], ahead[4], fog[4], reach[4], sky[4], flash[4], above[16][4], lamp[4], beam[4], glow[OHB_MOST_LIGHTS][4];
    float clear_picture, pad[3];                       /* world.frag, after View */
} OhbView;

/* struct Part of shaders/thing.vert. */
typedef struct { float right[4], up[4], ahead[4], at[4], sun[4]; } Part;

/* struct Sprite of shaders/sprite.vert. */
typedef struct { float at[4], size[4], along[4]; } Sprite;
enum { LINES = OHB_WEATHER_STROKES + OHB_MOST_SPARKS };

typedef struct { SDL_GPUBuffer *corners; Uint32 faces, room, change; } Chunk;   /* as it was after so many changes */
typedef struct { char name[16]; int dark, bright; } Layer;   /* a texture, or a ramp of colours */
enum { RAMP = -1 };

struct OhbDraw {
    SDL_GPUDevice *dev;
    OhbDrawOptions options;
    SDL_GPUSampleCount samples;
    SDL_GPUGraphicsPipeline *world, *sky, *thing, *stroke, *sprite, *finish;
    SDL_GPUSampler *clamped, *tiled;
    SDL_GPUBuffer *around, *layers;                      /* the order of a face's corners; each texture number's layer */
    SDL_GPUBuffer *lamps, *near;                         /* world.frag's */
    OhbPictures *art;                                    /* the layers */
    SDL_GPUTexture *many, *depth, *picture, *scene;
    int no_finish;                                       /* no more attempts until a resize or a change of settings */
    int clouds;                                          /* their layer */
    int w, h;
    Chunk chunk[CHUNKS][CHUNKS];
    Layer *layer;                                        /* what each of the art's layers is */
    int layers_used;
    /* The texture numbers, as the card has them: the terrain's, one for each
     * lamp's face, and the models' materials. */
    uint32_t *number;
    int numbers;
    int *frame_layer;                                    /* the animations' pictures, one animation after the other */
    int *changing;                                       /* the numbers of materials that change, */
    const OhbMaterial **changes_as;                      /* and those */
    int changings;
    int (*lamp_layer)[3];                                /* each kind of lamp's: on, off, broken */
    int16_t (*first_lamp)[OHB_CELLS], *next_lamp;        /* those of each cell, or -1 */
    uint8_t *lamp_state;                                 /* each lamp's, as the card has it */
    SDL_GPUBuffer *models, *parts, *strokes, *sprites;
    SDL_GPUTransferBuffer *parts_up, *strokes_up, *sprites_up, *chunk_up;
    OhbFace *face;                                       /* room for a chunk's */
    Uint32 *model_at;                                    /* each shape's first corner in it */
    Uint32 parts_size;
    int sprite_layer[OHB_OF_SPRITES];
    Part *part;
    int part_room;
    OhbStroke line[LINES];
};

/* ---- making things */
static SDL_GPUShader *shader(SDL_GPUDevice *dev, const uint32_t *code, size_t size, SDL_GPUShaderStage stage, int samplers, int buffers, int uniforms) {
    SDL_GPUShaderCreateInfo i = { size, (const Uint8 *)code, "main", SDL_GPU_SHADERFORMAT_SPIRV, stage, (Uint32)samplers, 0, (Uint32)buffers, (Uint32)uniforms, 0 };
    return SDL_CreateGPUShader(dev, &i);
}
#define SHADER(code, stage, samplers, buffers) shader(d->dev, code, sizeof code, SDL_GPU_SHADERSTAGE_##stage, samplers, buffers, 1)

enum { BEHIND_ALL, SOLID, SEEN_THROUGH, FINAL };                /* the sky; the world; lines before it */
static SDL_GPUGraphicsPipeline *pipeline(OhbDraw *d, SDL_GPUShader *vert, SDL_GPUShader *frag, const SDL_GPUVertexAttribute *a, int n,
                                         Uint32 stride, int buffers, int how) {
    const SDL_GPUVertexBufferDescription b[2] = { { 0, stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 }, { 1, stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 } };
    SDL_GPUColorTargetDescription c = { COLOURS, { 0 } };
    SDL_GPUGraphicsPipelineCreateInfo i = { 0 };
    i.vertex_shader = vert, i.fragment_shader = frag;
    i.vertex_input_state = (SDL_GPUVertexInputState){ b, (Uint32)buffers, a, (Uint32)n };
    i.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    if (how == SEEN_THROUGH)
        c.blend_state = (SDL_GPUColorTargetBlendState){ .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA, .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD, .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO, .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD, .enable_blend = true };
    i.rasterizer_state.cull_mode = how == SOLID ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
    i.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    i.multisample_state.sample_count = how == FINAL ? SDL_GPU_SAMPLECOUNT_1 : d->samples;
    i.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER;     /* nearer is more */
    i.depth_stencil_state.enable_depth_test = how == SOLID || how == SEEN_THROUGH, i.depth_stencil_state.enable_depth_write = how == SOLID;
    i.target_info = (SDL_GPUGraphicsPipelineTargetInfo){ &c, 1, how == FINAL ? SDL_GPU_TEXTUREFORMAT_INVALID : DEPTHS, how != FINAL, 0, 0, 0 };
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
    d->art = ohb_pictures_open(dev);
    if (d->art && !ohb_pictures_pack(d->art, options->pack)) SDL_Log("no textures in %s", options->pack);
    for (int n = options->antialias, s = SDL_GPU_SAMPLECOUNT_8; s > SDL_GPU_SAMPLECOUNT_1; s--)
        if (n >= 1 << s && SDL_GPUTextureSupportsSampleCount(dev, COLOURS, (SDL_GPUSampleCount)s) &&
            SDL_GPUTextureSupportsSampleCount(dev, DEPTHS, (SDL_GPUSampleCount)s)) { d->samples = (SDL_GPUSampleCount)s; break; }
    const SDL_GPUVertexAttribute corner[] = {
        { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(OhbCorner, cell_x) },
        { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT2, offsetof(OhbCorner, height) },
        { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(OhbCorner, u) }
    };
    const SDL_GPUVertexAttribute model[] = {
        { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(OhbModelCorner, at) },
        { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(OhbModelCorner, u) },
        { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4, offsetof(OhbModelCorner, normal) },
        { 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(OhbModelCorner, at) }
    };
    d->world = pipeline(d, SHADER(spv_world_vert, VERTEX, 0, 1), SHADER(spv_world_frag, FRAGMENT, 1, 2), corner, 3, sizeof(OhbCorner), 1, SOLID);
    d->sky = pipeline(d, SHADER(spv_sky_vert, VERTEX, 0, 0), SHADER(spv_sky_frag, FRAGMENT, 1, 0), NULL, 0, 0, 0, BEHIND_ALL);
    d->stroke = pipeline(d, SHADER(spv_stroke_vert, VERTEX, 0, 1), SHADER(spv_stroke_frag, FRAGMENT, 0, 0), NULL, 0, 0, 0, SEEN_THROUGH);
    d->thing = pipeline(d, SHADER(spv_thing_vert, VERTEX, 0, 2), SHADER(spv_world_frag, FRAGMENT, 1, 2), model, 4, sizeof(OhbModelCorner), 2, SOLID);
    d->clamped = sampler(d, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE), d->tiled = sampler(d, SDL_GPU_SAMPLERADDRESSMODE_REPEAT);
    uint16_t *order = (uint16_t *)malloc((size_t)CHUNK_FACES * 6 * sizeof *order);
    static const uint8_t two[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; order && i < CHUNK_FACES * 6; i++) order[i] = (uint16_t)(i / 6 * 4 + two[i % 6]);
    if (order) d->around = buffer(d, NULL, SDL_GPU_BUFFERUSAGE_INDEX, order, (size_t)CHUNK_FACES * 6 * sizeof *order);
    free(order);
    d->sprite = pipeline(d, SHADER(spv_sprite_vert, VERTEX, 0, 1), SHADER(spv_sprite_frag, FRAGMENT, 1, 0), NULL, 0, 0, 0, SEEN_THROUGH);
    const Uint32 room = sizeof(OhbStroke) * LINES, sprites = sizeof(Sprite) * OHB_MOST_SPRITES;
    d->sprites = SDL_CreateGPUBuffer(dev, &(SDL_GPUBufferCreateInfo){ SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, sprites, 0 });
    d->sprites_up = SDL_CreateGPUTransferBuffer(dev, &(SDL_GPUTransferBufferCreateInfo){ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, sprites, 0 });
    d->strokes = SDL_CreateGPUBuffer(dev, &(SDL_GPUBufferCreateInfo){ SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, room, 0 });
    d->strokes_up = SDL_CreateGPUTransferBuffer(dev, &(SDL_GPUTransferBufferCreateInfo){ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, room, 0 });
    d->face = (OhbFace *)malloc(sizeof *d->face * CHUNK_FACES);
    d->chunk_up = SDL_CreateGPUTransferBuffer(dev, &(SDL_GPUTransferBufferCreateInfo){ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, sizeof *d->face * CHUNK_FACES, 0 });
    if (d->art && d->world && d->sky && d->thing && d->stroke && d->sprite && d->sprites && d->sprites_up && d->clamped && d->tiled && d->around && d->strokes && d->strokes_up && d->face && d->chunk_up) return d;
    ohb_draw_close(d);
    return NULL;
}


/* ---- a level */
static void let_go(OhbDraw *d) {
    for (int z = 0; z < CHUNKS; z++) for (int x = 0; x < CHUNKS; x++) SDL_ReleaseGPUBuffer(d->dev, d->chunk[z][x].corners);
    memset(d->chunk, 0, sizeof d->chunk);
    SDL_ReleaseGPUBuffer(d->dev, d->layers), SDL_ReleaseGPUBuffer(d->dev, d->lamps), SDL_ReleaseGPUBuffer(d->dev, d->near);
    d->layers = d->lamps = d->near = NULL;
    free(d->number), free(d->frame_layer), free(d->lamp_layer), free(d->lamp_state), free(d->first_lamp), free(d->next_lamp);
    d->first_lamp = NULL, d->next_lamp = NULL, d->number = NULL, d->numbers = 0, d->frame_layer = NULL, d->lamp_layer = NULL, d->lamp_state = NULL;
    SDL_ReleaseGPUBuffer(d->dev, d->models);
    free(d->layer), free(d->model_at), free(d->changing), free((void *)d->changes_as);
    d->changing = NULL, d->changes_as = NULL, d->changings = 0;
    d->layer = NULL, d->layers_used = 0, d->models = NULL, d->model_at = NULL;
}
/* The layer with this texture, or this ramp of colours; -1 when there is no room for one more. */
static int layer(OhbDraw *d, const char *name, int dark, int bright) {
    for (int i = 0; i < d->layers_used; i++)
        if (!SDL_strcasecmp(d->layer[i].name, name) && d->layer[i].dark == dark && d->layer[i].bright == bright) return i;
    if (!(d->layers_used & 63)) {
        Layer *all = (Layer *)realloc(d->layer, sizeof *all * (size_t)(d->layers_used + 64));
        if (!all) return -1;
        d->layer = all;
    }
    Layer *l = &d->layer[d->layers_used];
    SDL_strlcpy(l->name, name, sizeof l->name), l->dark = dark, l->bright = bright;
    return d->layers_used++;
}
/* What a lamp's record calls the layer that this face is in. */
static int layer_of(const OhbCorner *c) {
    const int inside = c->flags & OHB_INSIDE;
    return c->side == OHB_GROUND ? (inside ? OHB_HIT_FLOOR : OHB_HIT_GROUND) : c->side == OHB_CEILING ? OHB_HIT_CEILING : inside ? OHB_HIT_CAVE_BOX : OHB_HIT_BOX;
}
/* A cell's faces. Those of lamps have a texture number each, so that one can go out alone. */
static int cell(const OhbDraw *d, const OhbWorld *w, int x, int z, OhbFace *f) {
    const int n = ohb_cell_faces(&w->terrain, &w->file, x, z, f);
    for (int l = d->first_lamp[z][x]; l >= 0; l = d->next_lamp[l]) {
        const OhbLamp *o = &w->lamps.lamp[l];
        for (int i = 0; i < n; i++) {
            const int in = layer_of(&f[i].corner[0]), box = in == OHB_HIT_BOX || in == OHB_HIT_CAVE_BOX;
            if (in == o->layer && (!box || f[i].corner[0].side == o->side))
                for (int k = 0; k < 4; k++) f[i].corner[k].texture = (uint16_t)(w->terrain.textures + l);
        }
    }
    return n;
}
/* A chunk's faces to the card, in a copy pass of the caller's; again when something in it has moved. */
static int chunk(OhbDraw *d, SDL_GPUCopyPass *pass, const OhbWorld *w, int cx, int cz) {
    Chunk *c = &d->chunk[cz][cx];
    Uint32 n = 0;
    for (int z = cz * CHUNK; z < (cz + 1) * CHUNK; z++)
        for (int x = cx * CHUNK; x < (cx + 1) * CHUNK; x++) n += (Uint32)cell(d, w, x, z, d->face + n);
    c->change = w->changes[cz][cx], c->faces = n;
    if (!n) return 1;
    if (n > c->room) {                                   /* boxes that rise have faces that were not there */
        SDL_ReleaseGPUBuffer(d->dev, c->corners);
        c->room = SDL_min(n + (c->room ? 64 : 0), CHUNK_FACES);
        c->corners = SDL_CreateGPUBuffer(d->dev, &(SDL_GPUBufferCreateInfo){ SDL_GPU_BUFFERUSAGE_VERTEX, (Uint32)sizeof *d->face * c->room, 0 });
    }
    void *p = c->corners ? SDL_MapGPUTransferBuffer(d->dev, d->chunk_up, true) : NULL;
    if (!p) return c->room = 0;
    memcpy(p, d->face, sizeof *d->face * n);
    SDL_UnmapGPUTransferBuffer(d->dev, d->chunk_up);
    SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){ d->chunk_up, 0 }, &(SDL_GPUBufferRegion){ c->corners, 0, (Uint32)sizeof *d->face * n }, true);
    return 1;
}
/* Every model's corners in one buffer, their materials by their number among all. */
static int models(OhbDraw *d, OhbWorld *w, uint32_t *number, int first, int most) {
    size_t n = 0, at = 0;
    for (int i = 0; i < w->shapes; i++) n += (size_t)w->shape[i].model.corners * (size_t)(w->shape[i].model.shape ? w->shape[i].model.frames : 1);
    OhbModelCorner *all = (OhbModelCorner *)malloc((n ? n : 1) * sizeof *all);
    d->model_at = (Uint32 *)calloc((size_t)w->shapes + 1, sizeof *d->model_at);
    d->changing = (int *)calloc((size_t)(most - first) + 1, sizeof *d->changing), d->changes_as = (const OhbMaterial **)calloc((size_t)(most - first) + 1, sizeof *d->changes_as);
    if (!all || !d->model_at || !d->changing || !d->changes_as) { free(all); return 0; }
    for (int i = 0; i < w->shapes; i++) {
        const OhbModel *m = &w->shape[i].model;
        if (first + m->materials > most) { free(all); return 0; }
        for (int k = 0; k < m->materials; k++) {
            const OhbMaterial *a = &m->material[k];
            const int flat = !a->texture[0], l = layer(d, a->texture, flat ? a->dark : 0, flat ? a->bright : 0);
            number[first + k] = (uint32_t)(l < 0 ? 0 : l) | (a->glows ? 0x40000000u : flat ? 0x80000000u : 0);
            if (a->pictures) d->changing[d->changings] = first + k, d->changes_as[d->changings++] = a;
        }
        d->model_at[i] = (Uint32)at;
        for (int f = 0; f < (m->shape ? m->frames : 1); f++) for (int k = 0; k < m->corners; k++, at++) {
            all[at] = m->corner[k], all[at].material = (uint16_t)(first + m->corner[k].material);
            if (m->shape) memcpy(all[at].at, m->shape[(size_t)f * (size_t)m->corners + (size_t)k], sizeof all[at].at);
        }
        first += m->materials;
    }
    d->models = buffer(d, NULL, SDL_GPU_BUFFERUSAGE_VERTEX, all, (n ? n : 1) * sizeof *all);
    free(all);
    return d->models != NULL;
}

/* ---- the lamps */
typedef struct { float at[3], reach, way[3], bright; } Lamp;   /* struct Lamps of shaders/world.frag */

static int lamps_now(OhbDraw *d, const OhbWorld *w) {
    const OhbLamps *l = &w->lamps;
    Lamp *all = (Lamp *)calloc((size_t)l->lamps + 1, sizeof *all);
    if (!all) return 0;
    for (int i = 0; i < l->lamps; i++) {
        const OhbLamp *o = &l->lamp[i];
        for (int a = 0; a < 3; a++) all[i].at[a] = (float)o->at[a] / 65536.0f, all[i].way[a] = o->way[a];
        all[i].reach = (float)l->kind[o->kind].reach / 8192.0f;
        all[i].bright = o->state == OHB_LAMP_ON ? (float)l->kind[o->kind].bright / 65536.0f : 0.0f;
    }
    d->lamps = buffer(d, d->lamps, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, all, sizeof *all * ((size_t)l->lamps + 1));
    free(all);
    return d->lamps != NULL;
}
static int apart(int a, int b) {                         /* cells, the short way round the map */
    const int d = abs(a - b);
    return SDL_min(d, OHB_CELLS - d);
}
/* For each cell, the lamps that reach it. */
static int lamps_near(OhbDraw *d, const OhbLamps *l) {
    enum { ALL = OHB_CELLS * OHB_CELLS, MOST = 255 };
    uint32_t *near = NULL;
    size_t n = ALL;
    for (int fill = 0; fill < 2; fill++) {
        if (fill && !(near = (uint32_t *)calloc(n + 1, sizeof *near))) return 0;
        n = ALL;
        for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
            const size_t first = n;
            for (int i = 0; i < l->lamps && n - first < MOST; i++) {
                const OhbLamp *o = &l->lamp[i];
                const float reach = (float)l->kind[o->kind].reach / 65536.0f * 1.15f + 1.0f;   /* its light ends there (world.frag) */
                if ((float)apart(x, o->x) > reach || (float)apart(z, o->z) > reach) continue;
                if (fill) near[n] = (uint32_t)i;
                n++;
            }
            if (fill) near[z * OHB_CELLS + x] = (uint32_t)first << 8 | (uint32_t)(n - first);
        }
    }
    d->near = buffer(d, NULL, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, near, sizeof *near * (n + 1));
    free(near);
    return d->near != NULL;
}

/* What each number stands for now; to the card when that has changed. */
static int numbers_now(OhbDraw *d, const OhbWorld *w, int changed) {
    const int *frame = d->frame_layer;
    for (int i = 0; i < w->animations.animations; i++) {
        const OhbAnimation *a = &w->animations.animation[i];
        const int is = a->frames ? frame[ohb_animation_frame(a, w->seconds)] : -1;
        frame += a->frames;
        if (a->texture < 0 || is < 0 || d->number[a->texture] == (uint32_t)is) continue;
        d->number[a->texture] = (uint32_t)is, changed = 1;
    }
    for (int i = 0; i < d->changings; i++) {
        const OhbMaterial *a = d->changes_as[i];
        const uint32_t is = d->number[d->changing[i] + 1 + (a->seconds > 0 ? (int)fmod(w->seconds / a->seconds, a->pictures) : 0)];
        if (d->number[d->changing[i]] != is) d->number[d->changing[i]] = is, changed = 1;
    }
    int lit = changed;
    for (int i = 0; i < w->lamps.lamps; i++) {
        const OhbLamp *o = &w->lamps.lamp[i];
        if (!changed && d->lamp_state[i] == o->state) continue;
        d->lamp_state[i] = (uint8_t)o->state, lit = 1;
        d->number[w->terrain.textures + i] = (uint32_t)SDL_max(d->lamp_layer[o->kind][o->state], 0);
    }
    if (lit) d->layers = buffer(d, d->layers, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, d->number, sizeof *d->number * ((size_t)d->numbers + 1));
    return !lit || (d->layers && lamps_now(d, w));
}

/* What each layer shows. */
static const char *layer_name(void *ctx, int i) { return ((const OhbDraw *)ctx)->layer[i].name; }
static int textures(OhbDraw *d, const OhbWorld *w) {
    enum { EACH = OHB_TEXELS * OHB_TEXELS };
    const int n = d->layers_used ? d->layers_used : 1;
    uint32_t *texels = (uint32_t *)calloc((size_t)n * EACH, sizeof *texels);
    if (!texels) return 0;
    for (int i = 0; i < d->layers_used; i++) {
        const Layer *l = &d->layer[i];
        uint32_t *t = texels + (size_t)i * EACH;
        if (l->name[0]) ohb_texture_load(t, w->game, w->startup, &w->palette, l->name, d->options.artists_colours);
        else for (int k = 0; k < EACH; k++) {            /* from left to right, as the light grows */
            const uint8_t *c = w->palette.colour[l->dark + (l->bright - l->dark) * (k % OHB_TEXELS) / (OHB_TEXELS - 1)];
            t[k] = (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | 0xFF000000u;
        }
    }
    const int ok = ohb_pictures_level(d->art, texels, layer_name, d, d->layers_used, w->file.heights, w->file.palette);
    free(texels);
    return ok;
}
int ohb_draw_level(OhbDraw *d, OhbWorld *w) {
    const int first = w->terrain.textures + w->lamps.lamps;
    int ok, n = 0;
    let_go(d);
    d->numbers = first;
    for (int i = 0; i < w->shapes; i++) d->numbers += w->shape[i].model.materials;
    for (int i = 0; i < w->animations.animations; i++) n += w->animations.animation[i].frames;
    d->number = (uint32_t *)calloc((size_t)d->numbers + 1, sizeof *d->number);
    d->frame_layer = (int *)calloc((size_t)n + 1, sizeof *d->frame_layer);
    d->lamp_layer = (int (*)[3])calloc((size_t)w->lamps.kinds + 1, sizeof *d->lamp_layer);
    d->lamp_state = (uint8_t *)calloc((size_t)w->lamps.lamps + 1, 1);
    d->first_lamp = (int16_t (*)[OHB_CELLS])malloc(sizeof *d->first_lamp * OHB_CELLS);
    d->next_lamp = (int16_t *)malloc(sizeof *d->next_lamp * ((size_t)w->lamps.lamps + 1));
    if (!d->number || !d->frame_layer || !d->lamp_layer || !d->lamp_state || !d->first_lamp || !d->next_lamp) return 0;
    memset(d->first_lamp, -1, sizeof *d->first_lamp * OHB_CELLS);
    for (int i = 0; i < w->lamps.lamps; i++) {
        int16_t *first = &d->first_lamp[w->lamps.lamp[i].z][w->lamps.lamp[i].x];
        d->next_lamp[i] = *first, *first = (int16_t)i;
    }
    for (int i = 0; i < w->terrain.textures; i++) d->number[i] = (uint32_t)SDL_max(layer(d, w->terrain.texture[i], 0, 0), 0);
    n = 0;
    for (int i = 0; i < w->animations.animations; i++)
        for (int k = 0; k < w->animations.animation[i].frames; k++) d->frame_layer[n++] = layer(d, w->animations.animation[i].frame[k], 0, 0);
    for (int i = 0; i < w->lamps.kinds; i++) for (int k = 0; k < 3; k++) d->lamp_layer[i][k] = layer(d, w->lamps.kind[i].name[k], 0, 0);
    ok = models(d, w, d->number, first, d->numbers) && numbers_now(d, w, 1) && lamps_near(d, &w->lamps);
    for (int i = 0; i < OHB_OF_SPRITES; i++) {
        static const struct { const char *name; int from; } of[] = { { "blast%d.raw", OHB_OF_BLAST - 1 }, { "bigex%d.raw", OHB_OF_FIRE - 1 }, { "puff%d.raw", OHB_OF_PUFF - 1 }, { "sheild%d.raw", OHB_OF_SHIELD } };
        const int k = i < OHB_OF_FIRE ? 0 : i < OHB_OF_PUFF ? 1 : i < OHB_OF_SHIELD ? 2 : 3;
        char name[16];
        SDL_snprintf(name, sizeof name, of[k].name, i - of[k].from);
        d->sprite_layer[i] = SDL_max(layer(d, name, 0, 0), 0);
    }
    d->clouds = w->palette.stars ? 0 : SDL_max(layer(d, w->file.sky, 0, 0), 0);
    SDL_GPUCommandBuffer *c = ok && textures(d, w) ? SDL_AcquireGPUCommandBuffer(d->dev) : NULL;
    if (!c) return 0;
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    for (int z = 0; z < CHUNKS && ok; z++) for (int x = 0; x < CHUNKS && ok; x++) ok = chunk(d, pass, w, x, z);
    SDL_EndGPUCopyPass(pass);
    SDL_SubmitGPUCommandBuffer(c);
    return ok && d->layers;
}

int ohb_draw_options(OhbDraw *d, const OhbDrawOptions *o, const OhbWorld *w) {
    if (o->antialias != d->options.antialias) return 0;
    const int pack = strcmp(o->pack, d->options.pack), again = pack || o->artists_colours != d->options.artists_colours;
    if (o->picture != d->options.picture) {
        SDL_ReleaseGPUTexture(d->dev, d->scene), d->scene = NULL, d->no_finish = 0;
    }
    d->options = *o;
    if (d->options.sight <= 0.0f) d->options.sight = 1.0f;
    if (pack && !ohb_pictures_pack(d->art, o->pack)) SDL_Log("no textures in %s", o->pack);
    return !again || !w || textures(d, w);
}

/* ---- a picture */
static int targets(OhbDraw *d, int w, int h) {
    if (d->picture && d->depth && (d->many || d->samples == SDL_GPU_SAMPLECOUNT_1) && d->w == w && d->h == h) return 1;
    SDL_ReleaseGPUTexture(d->dev, d->scene), d->scene = NULL, d->no_finish = 0;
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

/* The picture the host wraps always stays put. Only the optional pass
 * for lifting shadows needs another texture. Clear works without it. */
static SDL_GPUTexture *scene(OhbDraw *d) {
    if (d->options.picture != OHB_PICTURE_LIFTED || d->no_finish) return d->picture;
    if (!d->finish) {
        SDL_GPUShader *v = shader(d->dev, spv_finish_vert, sizeof spv_finish_vert, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, 0);
        SDL_GPUShader *f = shader(d->dev, spv_finish_frag, sizeof spv_finish_frag, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, 0);
        d->finish = pipeline(d, v, f, NULL, 0, 0, 0, FINAL);
    }
    if (d->finish && !d->scene) {
        SDL_GPUTextureCreateInfo i = { SDL_GPU_TEXTURETYPE_2D, COLOURS, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                       (Uint32)d->w, (Uint32)d->h, 1, 1, SDL_GPU_SAMPLECOUNT_1, 0 };
        d->scene = SDL_CreateGPUTexture(d->dev, &i);
    }
    if (d->scene) return d->scene;
    d->no_finish = 1;
    SDL_Log("Using Clear without the shadow lift: %s", SDL_GetError());
    return d->picture;
}

static void colour(float out[4], uint32_t rgba) {
    for (int i = 0; i < 3; i++) out[i] = (float)(rgba >> 8 * i & 255) / 255.0f;
}
static void look(const OhbDraw *d, const OhbWorld *w, const OhbCamera *c, OhbView *v) {
    const float near = 0.1f, tall = c->tall, wide = tall * (float)d->w / (float)d->h;
    memset(v, 0, sizeof *v);
    for (int i = 0; i < 3; i++) {                        /* depth is near / z: 1 at the nearest, 0 far away */
        v->clip[4 * i] = c->from.right[i] / wide, v->clip[4 * i + 1] = c->from.up[i] / tall + c->rise * c->from.ahead[i], v->clip[4 * i + 3] = c->from.ahead[i];
        v->right[i] = c->from.right[i], v->up[i] = c->from.up[i], v->ahead[i] = c->from.ahead[i];
    }
    v->clip[14] = near;
    v->right[3] = wide, v->up[3] = tall, v->ahead[3] = c->rise;
    v->eye[0] = (float)((uint32_t)c->from.at[0] & 0x3FFFFFF) / 65536.0f, v->eye[1] = (float)c->from.at[1] / 65536.0f;
    v->eye[2] = (float)((uint32_t)c->from.at[2] & 0x3FFFFFF) / 65536.0f, v->eye[3] = (float)w->seconds;
    colour(v->fog, w->palette.fog), v->fog[3] = (float)d->clouds;
    v->reach[0] = 48.0f * d->options.sight, v->reach[1] = 16.0f * d->options.sight, v->reach[2] = v->reach[3] = 256.0f;
    v->sky[0] = (float)w->file.clouds / 2.0f, v->sky[1] = (float)w->drift[0], v->sky[2] = (float)w->drift[1];
    v->sky[3] = w->palette.stars ? 1.0f : 0.0f;
    v->flash[0] = ohb_weather_flash(&w->weather), v->flash[1] = d->options.sight <= 1.0f, v->flash[2] = (float)d->w, v->flash[3] = (float)d->h;
    for (int i = 0; i < 16; i++) for (int a = 0; a < 3; a++) v->above[i][a] = (float)w->palette.colour[255 - i][a] / 255.0f;
}

/* Whether any of a chunk can be in the picture: its square against the eye's sides, seen from above. */
static int in_sight(const OhbCamera *c, const OhbView *v, int cx, int cz, float reach) {
    const float side = CHUNK * 8.0f;
    float x = ((float)cx + 0.5f) * side - v->eye[0], z = ((float)cz + 0.5f) * side - v->eye[2];
    x -= 1024.0f * floorf((x + 512.0f) / 1024.0f), z -= 1024.0f * floorf((z + 512.0f) / 1024.0f);
    float dx = fabsf(x) - side * 0.5f, dz = fabsf(z) - side * 0.5f;
    if ((dx > 0 ? dx : 0) * (dx > 0 ? dx : 0) + (dz > 0 ? dz : 0) * (dz > 0 ? dz : 0) > reach * reach) return 0;
    if (fabsf(c->from.ahead[1]) > 0.5f) return 1;             /* looking down or up: not worth it */
    /* A chunk is as high as the world, 256 units, and its middle is within 91 of its corners. */
    return x * c->from.ahead[0] + z * c->from.ahead[2] > -(91.0f + 256.0f * fabsf(c->from.ahead[1]));
}

/* What has moved since a chunk was made, and can be seen. */
static int moved(OhbDraw *d, SDL_GPUCommandBuffer *c, const OhbWorld *w, const OhbCamera *camera, const OhbView *v, float reach) {
    SDL_GPUCopyPass *pass = NULL;
    int ok = 1;
    for (int z = 0; z < CHUNKS; z++) for (int x = 0; x < CHUNKS; x++) {
        if (d->chunk[z][x].change == w->changes[z][x] || !in_sight(camera, v, x, z, reach)) continue;
        if (!pass) pass = SDL_BeginGPUCopyPass(c);
        ok &= chunk(d, pass, w, x, z);
    }
    if (pass) SDL_EndGPUCopyPass(pass);
    return ok;
}

/* The parts to the card, in a copy pass of their own. */
static int lay_out(OhbDraw *d, SDL_GPUCommandBuffer *c, int parts) {
    const Uint32 size = (Uint32)(sizeof(Part) * (size_t)d->part_room);
    if (d->parts_size < size) {
        SDL_ReleaseGPUBuffer(d->dev, d->parts), SDL_ReleaseGPUTransferBuffer(d->dev, d->parts_up);
        d->parts = SDL_CreateGPUBuffer(d->dev, &(SDL_GPUBufferCreateInfo){ SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, size, 0 });
        d->parts_up = SDL_CreateGPUTransferBuffer(d->dev, &(SDL_GPUTransferBufferCreateInfo){ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, size, 0 });
        d->parts_size = d->parts && d->parts_up ? size : 0;
    }
    void *p = d->parts_size ? SDL_MapGPUTransferBuffer(d->dev, d->parts_up, true) : NULL;
    if (!p) return 0;
    memcpy(p, d->part, sizeof(Part) * (size_t)parts);
    SDL_UnmapGPUTransferBuffer(d->dev, d->parts_up);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){ d->parts_up, 0 },
                          &(SDL_GPUBufferRegion){ d->parts, 0, (Uint32)(sizeof(Part) * (size_t)parts) }, true);
    SDL_EndGPUCopyPass(pass);
    return 1;
}

/* ---- models: which parts of which are to be drawn, and where */
static float nearest(int32_t at, int32_t eye) {          /* the short way round the map */
    return (float)((int32_t)(((uint32_t)at - (uint32_t)eye) << 6) >> 6) / 65536.0f;
}
static void put(OhbDraw *d, const OhbWorld *w, const OhbPose *outer, const OhbPose *inner, float blend, int inside, int *n) {
    if (*n == d->part_room) {
        int room = d->part_room ? d->part_room * 2 : 256;
        Part *all = (Part *)realloc(d->part, sizeof *all * (size_t)room);
        if (!all) return;
        d->part = all, d->part_room = room;
    }
    Part *p = &d->part[(*n)++];
    float *const row[3] = { p->right, p->up, p->ahead };
    const OhbSun *sun = inside ? &w->file.inside : &w->file.outside;
    for (int a = 0; a < 3; a++) {
        p->at[a] = outer->at[a];
        for (int k = 0; k < 3; k++) p->at[a] += inner->at[k] * outer->axis[k][a];
        for (int i = 0; i < 3; i++) {
            row[i][a] = 0;
            for (int k = 0; k < 3; k++) row[i][a] += inner->axis[i][k] * outer->axis[k][a];
        }
        p->sun[a] = inside ? 0.0f : (float)sun->direction[a] / 65536.0f;   /* no way of its own in the caves (0x42F4F0) */
    }
    p->right[3] = blend, p->up[3] = p->ahead[3] = p->at[3] = 0;
    p->sun[3] = (float)sun->ambient / 65536.0f;
}
/* Runs of the same part of the same model, one after the other in d->part. */
typedef struct { int shape, part, frame, next, first, n; } Run;
/* Where something is from the eye; 0 when none of it is in reach. */
static int in_reach(const OhbCamera *c, const int32_t at[3], float r, float reach, OhbPose *out) {
    float ahead = 0, far = 0;
    for (int a = 0; a < 3; a++) {
        out->at[a] = a == 1 ? (float)(at[1] - c->from.at[1]) / 65536.0f : nearest(at[a], c->from.at[a]);
        ahead += out->at[a] * c->from.ahead[a], far += out->at[a] * out->at[a];
    }
    return ahead >= -r && far <= (reach + r) * (reach + r);
}
static void turned(OhbPose *out, const OhbFrame *f) {
    memcpy(out->axis[0], f->right, sizeof f->right), memcpy(out->axis[1], f->up, sizeof f->up), memcpy(out->axis[2], f->ahead, sizeof f->ahead);
}
static int things(OhbDraw *d, const OhbWorld *w, const OhbCamera *c, const OhbShow *show, float reach, Run **runs, int *parts) {
    int n = 0, room = 0;
    Run *run = NULL;
    *parts = 0;
    for (int s = 0; s < w->shapes; s++) {
        const OhbModel *m = &w->shape[s].model;
        for (int k = 0; k < m->parts; k++) {
            const int first = *parts;
            const double when = m->frames > 1 && m->frame_seconds > 0 ? w->seconds / m->frame_seconds : 0;
            const int frame = m->shape ? (int)fmod(floor(when), m->frames) : 0;
            const OhbPose inner = ohb_model_pose(m, k, w->seconds);
            const float blend = m->shape ? (float)(when - floor(when)) : 0.0f;
            OhbPose outer;
            for (int i = 0; i < show->guests; i++) {
                const OhbGuest *g = &show->guest[i];
                if (g->shape != s || !in_reach(c, g->where.at, g->radius, reach, &outer)) continue;
                turned(&outer, &g->where);
                put(d, w, &outer, &inner, blend, g->where.at[1] < 0, parts);
            }
            if (*parts == first) continue;
            if (n == room) {
                Run *all = (Run *)realloc(run, sizeof *all * (size_t)(room = room ? room * 2 : 64));
                if (!all) break;
                run = all;
            }
            run[n++] = (Run){ s, k, frame, m->shape ? (frame + 1) % m->frames : 0, first, *parts - first };
        }
    }
    *runs = run;
    return n;
}

/* Rain, snow, lightning, stars and sparks: how many of them there are, on the card. */
static int strokes(OhbDraw *d, SDL_GPUCommandBuffer *c, const OhbWorld *w, const OhbCamera *camera, const OhbShow *show) {
    const OhbHeights h = ohb_heights(&w->terrain);
    int n = ohb_weather_strokes(&w->weather, &w->file, &w->palette, &h, camera->from.at, camera->velocity, w->seconds, d->line);
    const int sparks = SDL_min(show->sparks, LINES - n);
    if (sparks > 0) memcpy(d->line + n, show->spark, sizeof *d->line * (size_t)sparks), n += sparks;
    void *p = n ? SDL_MapGPUTransferBuffer(d->dev, d->strokes_up, true) : NULL;
    if (!p) return 0;
    memcpy(p, d->line, sizeof *d->line * (size_t)n);
    SDL_UnmapGPUTransferBuffer(d->dev, d->strokes_up);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){ d->strokes_up, 0 }, &(SDL_GPUBufferRegion){ d->strokes, 0, (Uint32)(sizeof *d->line * (size_t)n) }, true);
    SDL_EndGPUCopyPass(pass);
    return n;
}

/* Explosions and smoke, the farthest first: what is before them is drawn over them. */
static int farther(const void *a, const void *b) {
    const float x = ((const Sprite *)a)->along[3], y = ((const Sprite *)b)->along[3];
    return (x < y) - (x > y);
}
static int sprites(OhbDraw *d, SDL_GPUCommandBuffer *c, const OhbCamera *camera, const OhbShow *show, float reach) {
    static Sprite list[OHB_MOST_SPRITES];
    int n = 0;
    for (int i = 0; i < show->sprites && n < OHB_MOST_SPRITES; i++) {
        const OhbSprite *s = &show->sprite[i];
        const float *way = s->along, length = SDL_sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        OhbPose at;
        if (s->picture < 0 || s->picture >= OHB_OF_SPRITES || !in_reach(camera, s->at, s->half + s->high - s->low + length, reach, &at)) continue;
        list[n++] = (Sprite){ { at.at[0], at.at[1], at.at[2], (float)d->sprite_layer[s->picture] }, { s->half, s->low, s->high, s->alpha },
                              { way[0], way[1], way[2], at.at[0] * at.at[0] + at.at[1] * at.at[1] + at.at[2] * at.at[2] } };
    }
    qsort(list, (size_t)n, sizeof *list, farther);
    void *p = n ? SDL_MapGPUTransferBuffer(d->dev, d->sprites_up, true) : NULL;
    if (!p) return 0;
    memcpy(p, list, sizeof *list * (size_t)n);
    SDL_UnmapGPUTransferBuffer(d->dev, d->sprites_up);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){ d->sprites_up, 0 }, &(SDL_GPUBufferRegion){ d->sprites, 0, (Uint32)(sizeof *list * (size_t)n) }, true);
    SDL_EndGPUCopyPass(pass);
    return n;
}

SDL_GPUTexture *ohb_draw_picture(OhbDraw *d, const OhbWorld *w, const OhbCamera *camera, const OhbShow *show, int pw, int ph) {
    OhbView v;
    Run *run = NULL;
    int parts = 0;
    if (!ohb_pictures_array(d->art) || !targets(d, pw, ph) || !numbers_now(d, w, 0)) return NULL;
    look(d, w, camera, &v);
    for (int i = 0; i < show->lights && i < OHB_MOST_LIGHTS; i++) {
        for (int a = 0; a < 3; a++) v.glow[i][a] = a == 1 ? (float)(show->light[i].at[1] - camera->from.at[1]) / 65536.0f : nearest(show->light[i].at[a], camera->from.at[a]);
        v.glow[i][3] = show->light[i].bright;
    }
    if (show->headlight) {                               /* two units ahead of the ship (0x4657D0) */
        const OhbFrame *s = &show->ship;
        for (int a = 0; a < 3; a++)
            v.beam[a] = s->ahead[a], v.lamp[a] = 2 * s->ahead[a] + (a == 1 ? (float)(s->at[1] - camera->from.at[1]) / 65536.0f : nearest(s->at[a], camera->from.at[a]));
        v.lamp[3] = 0.75f, v.beam[3] = 48.0f;
    }
    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(d->dev);
    if (!c) return NULL;
    /* How far away the fog has taken everything; by depth, that is farther at the picture's sides. */
    const float reach = (v.reach[0] + v.reach[1]) * (v.flash[1] > 0 ? sqrtf(1 + v.right[3] * v.right[3] + v.up[3] * v.up[3]) : 1.0f);
    ohb_pictures_step(d->art, c, 0);
    moved(d, c, w, camera, &v, reach);
    const int runs = things(d, w, camera, show, reach, &run, &parts);
    if (parts && !lay_out(d, c, parts)) parts = 0;
    const int lines = strokes(d, c, w, camera, show), pictures = sprites(d, c, camera, show, reach);
    SDL_GPUTexture *target = scene(d);
    v.clear_picture = d->options.picture != OHB_PICTURE_ORIGINAL;
    SDL_PushGPUVertexUniformData(c, 0, &v, sizeof v), SDL_PushGPUFragmentUniformData(c, 0, &v, sizeof v);
    SDL_GPUColorTargetInfo t = { 0 };
    t.texture = d->many ? d->many : target, t.load_op = SDL_GPU_LOADOP_DONT_CARE;
    t.store_op = d->many ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE, t.resolve_texture = d->many ? target : NULL;
    t.cycle = d->many != NULL, t.cycle_resolve_texture = false;
    SDL_GPUDepthStencilTargetInfo z = { 0 };
    z.texture = d->depth, z.clear_depth = 0.0f, z.load_op = SDL_GPU_LOADOP_CLEAR, z.store_op = SDL_GPU_STOREOP_DONT_CARE, z.cycle = true;
    z.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, z.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *p = SDL_BeginGPURenderPass(c, &t, 1, &z);
    SDL_BindGPUGraphicsPipeline(p, d->sky);
    SDL_GPUTexture *const art = ohb_pictures_array(d->art);
    SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ art, d->tiled }, 1);
    SDL_DrawGPUPrimitives(p, 3, 1, 0, 0);
    SDL_BindGPUGraphicsPipeline(p, d->world);
    SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ art, d->clamped }, 1);
    SDL_BindGPUVertexStorageBuffers(p, 0, &d->layers, 1);
    SDL_BindGPUFragmentStorageBuffers(p, 0, (SDL_GPUBuffer *const[]){ d->lamps, d->near }, 2);
    SDL_BindGPUIndexBuffer(p, &(SDL_GPUBufferBinding){ d->around, 0 }, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    for (int cz = 0; cz < CHUNKS; cz++) for (int cx = 0; cx < CHUNKS; cx++) {
        const Chunk *k = &d->chunk[cz][cx];
        if (!k->faces || !in_sight(camera, &v, cx, cz, reach)) continue;
        SDL_BindGPUVertexBuffers(p, 0, &(SDL_GPUBufferBinding){ k->corners, 0 }, 1);
        SDL_DrawGPUIndexedPrimitives(p, k->faces * 6, 1, 0, 0, 0);
    }
    if (parts) {
        SDL_BindGPUGraphicsPipeline(p, d->thing);
        SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ art, d->clamped }, 1);
        SDL_BindGPUVertexStorageBuffers(p, 0, (SDL_GPUBuffer *const[]){ d->layers, d->parts }, 2);
        SDL_BindGPUFragmentStorageBuffers(p, 0, (SDL_GPUBuffer *const[]){ d->lamps, d->near }, 2);
        for (int i = 0; i < runs; i++) {
            const OhbModel *m = &w->shape[run[i].shape].model;
            const OhbModelPart *k = &m->part[run[i].part];
            const Uint32 each = sizeof(OhbModelCorner), at = d->model_at[run[i].shape];
            const SDL_GPUBufferBinding shape[2] = { { d->models, (at + (Uint32)(run[i].frame * m->corners)) * each },
                                                    { d->models, (at + (Uint32)(run[i].next * m->corners)) * each } };
            SDL_BindGPUVertexBuffers(p, 0, shape, 2);
            SDL_DrawGPUPrimitives(p, (Uint32)k->corners, (Uint32)run[i].n, (Uint32)k->first, (Uint32)run[i].first);
        }
    }
    free(run);
    if (pictures) {
        SDL_BindGPUGraphicsPipeline(p, d->sprite);
        SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ art, d->clamped }, 1);
        SDL_BindGPUVertexStorageBuffers(p, 0, &d->sprites, 1);
        SDL_DrawGPUPrimitives(p, 6, (Uint32)pictures, 0, 0);
    }
    if (lines) {
        SDL_BindGPUGraphicsPipeline(p, d->stroke);
        SDL_BindGPUVertexStorageBuffers(p, 0, &d->strokes, 1);
        SDL_DrawGPUPrimitives(p, 6, (Uint32)lines, 0, 0);
    }
    SDL_EndGPURenderPass(p);
    if (target != d->picture) {
        SDL_GPUColorTargetInfo last = { .texture = d->picture, .load_op = SDL_GPU_LOADOP_DONT_CARE, .store_op = SDL_GPU_STOREOP_STORE };
        p = SDL_BeginGPURenderPass(c, &last, 1, NULL);
        SDL_BindGPUGraphicsPipeline(p, d->finish);
        SDL_BindGPUFragmentSamplers(p, 0, &(SDL_GPUTextureSamplerBinding){ target, d->clamped }, 1);
        SDL_DrawGPUPrimitives(p, 3, 1, 0, 0);
        SDL_EndGPURenderPass(p);
    }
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

void ohb_draw_settle(OhbDraw *d) { ohb_pictures_step(d->art, NULL, 1); }
void ohb_draw_close(OhbDraw *d) {
    if (!d) return;
    let_go(d);
    ohb_pictures_close(d->art);
    SDL_ReleaseGPUGraphicsPipeline(d->dev, d->world), SDL_ReleaseGPUGraphicsPipeline(d->dev, d->sky), SDL_ReleaseGPUGraphicsPipeline(d->dev, d->thing);
    SDL_ReleaseGPUGraphicsPipeline(d->dev, d->stroke), SDL_ReleaseGPUBuffer(d->dev, d->strokes), SDL_ReleaseGPUTransferBuffer(d->dev, d->strokes_up);
    SDL_ReleaseGPUGraphicsPipeline(d->dev, d->sprite), SDL_ReleaseGPUBuffer(d->dev, d->sprites), SDL_ReleaseGPUTransferBuffer(d->dev, d->sprites_up);
    SDL_ReleaseGPUBuffer(d->dev, d->parts), SDL_ReleaseGPUTransferBuffer(d->dev, d->parts_up);
    SDL_ReleaseGPUTransferBuffer(d->dev, d->chunk_up);
    free(d->part), free(d->face);
    SDL_ReleaseGPUSampler(d->dev, d->clamped), SDL_ReleaseGPUSampler(d->dev, d->tiled);
    SDL_ReleaseGPUGraphicsPipeline(d->dev, d->finish);
    SDL_ReleaseGPUTexture(d->dev, d->scene);
    SDL_ReleaseGPUBuffer(d->dev, d->around);
    SDL_ReleaseGPUTexture(d->dev, d->many), SDL_ReleaseGPUTexture(d->dev, d->depth), SDL_ReleaseGPUTexture(d->dev, d->picture);
    free(d);
}
