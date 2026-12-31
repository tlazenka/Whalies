/*
 * gpu.h with Metal, for an iPhone, an iPad, and a Mac with Catalyst.
 *
 * What is asked for in one frame goes into a command buffer, one after another: copying to textures, and drawing. The screen is a texture as well.
 * So it can be drawn on after something else has been, it can be read, and the display gets a copy of it at the end of a frame.
 *
 * The GPU can be so many rounds behind (ROUNDS). The memory that it reads is used again only when it is through with a round, which is a frame, or
 * less if much is copied.
 */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <stdlib.h>
#include <string.h>

#include "gpu.h"
#import "gpu_metal.h"

enum { ROUNDS = 3, PAGES = 256, PIPELINES = 64 };
#define A_PAGE ((size_t)1 << 20)
#define A_ROUND ((size_t)64 << 20)                 /* After so much was copied to textures, a new round begins. */

struct gpu_texture { id<MTLTexture> metal; };
struct gpu_buffer { id<MTLBuffer> metal; };

/* OpenGL has the first row of a picture at the bottom, and Metal at the top. Everything is drawn upside down here, so that the first row is the
 * first in both, and only the display gets it the other way round. From front to back it is -1 to 1 there, and 0 to 1 here. */
static NSString *const shader =
    @"#include <metal_stdlib>\n"
     "using namespace metal;\n"
     "struct numbers { float4x4 transform; float4 tint, colour; float2 texcoord; uint has_texcoords, has_colours; };\n"
     "struct passed { float4 position [[position]]; float2 texcoord; float4 colour; };\n"
     "vertex passed corner(uint i [[vertex_id]], constant numbers &all [[buffer(0)]], device const packed_float3 *positions [[buffer(1)]],\n"
     "                    device const packed_float2 *texcoords [[buffer(2)]], device const uchar4 *colours [[buffer(3)]])\n"
     "{\n"
     "    const float4 at = all.transform * float4(float3(positions[i]), 1);\n"
     "    passed p;\n"
     "    p.position = float4(at.x, -at.y, (at.z + at.w) * 0.5, at.w);\n"
     "    p.texcoord = all.has_texcoords ? float2(texcoords[i]) : all.texcoord;\n"
     "    p.colour = all.has_colours ? float4(colours[i]) / 255.0 : all.colour;\n"
     "    return p;\n"
     "}\n"
     "fragment float4 surface(passed p [[stage_in]], constant numbers &all [[buffer(0)]], texture2d<float> picture [[texture(0)]], sampler how [[sampler(0)]])\n"
     "{\n"
     "    return picture.sample(how, p.texcoord) * all.tint * p.colour;\n"
     "}\n"
     "vertex passed whole(uint i [[vertex_id]])\n"
     "{\n"
     "    const float2 at = float2((i << 1) & 2, i & 2);\n"
     "    passed p;\n"
     "    p.position = float4(at * 2.0 - 1.0, 0, 1);\n"
     "    p.texcoord = at;\n"
     "    p.colour = float4(1);\n"
     "    return p;\n"
     "}\n"
     "fragment float4 shown(passed p [[stage_in]], texture2d<float> screen [[texture(0)]])\n"
     "{\n"
     "    constexpr sampler nearest(filter::nearest);\n"
     "    return float4(screen.sample(nearest, p.texcoord).rgb, 1);\n"
     "}\n";

/* The numbers of a drawing, as the shader has them */
typedef struct { float transform[16], tint[4], colour[4], texcoord[2]; uint32_t has_texcoords, has_colours; } numbers;

typedef struct { gpu_buffer *pages[PAGES]; int n, page; size_t used; id<MTLCommandBuffer> commands; } store;
typedef struct { uint64_t key; id<MTLRenderPipelineState> state; } pipeline;

static struct {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLLibrary> library;
    CAMetalLayer *layer;
    id<MTLCommandBuffer> commands, last;           /* those of this round, and those that went off last */
    id<MTLRenderCommandEncoder> drawing;
    id<MTLBlitCommandEncoder> copying;
    store stores[ROUNDS];
    unsigned long round;
    size_t copied;                                 /* bytes, in this round */
    id<MTLTexture> screen, many, depth;            /* with smooth edges a pixel has many samples, and becomes one in the end */
    NSUInteger samples;
    gpu_target target;
    bool begun;
    pipeline pipelines[PIPELINES];
    int n;
    id<MTLRenderPipelineState> showing;
    id<MTLDepthStencilState> tests[8][2];
    id<MTLSamplerState> samplers[2][2][2][2][3][3];
} gpu;

static bool open_gpu(void)
{
    NSError *error = nil;
    if (gpu.library) return true;
    gpu.device = MTLCreateSystemDefaultDevice();
    gpu.queue = [gpu.device newCommandQueue];
    gpu.library = [gpu.device newLibraryWithSource:shader options:nil error:&error];
    if (!gpu.library) NSLog(@"There is no GPU to draw with: %@", error);
    return gpu.queue && gpu.library;
}

const char *gpu_name(void) { return gpu.device.name.UTF8String; }

void gpu_layer(CAMetalLayer *layer)
{
    CGColorSpaceRef colours;
    if (!open_gpu()) return;
    colours = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    layer.device = gpu.device;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.colorspace = colours;
    layer.framebufferOnly = YES;
    layer.opaque = YES;
    CGColorSpaceRelease(colours);
    gpu.layer = layer;
}

/* ---- one thing after another ---- */

static id<MTLCommandBuffer> commands(void)
{
    if (!gpu.commands) gpu.commands = [gpu.queue commandBuffer];
    return gpu.commands;
}

static void pause_all(void)
{
    [gpu.drawing endEncoding];
    [gpu.copying endEncoding];
    gpu.drawing = nil;
    gpu.copying = nil;
}

static id<MTLBlitCommandEncoder> copying(void)
{
    if (!gpu.copying) {
        pause_all();
        gpu.copying = [commands() blitCommandEncoder];
    }
    return gpu.copying;
}

/* What was asked for goes to the GPU. If that is too far behind, this waits for it, as the memory of the round before is needed again. */
static void next_round(bool waits)
{
    store *s = &gpu.stores[gpu.round % ROUNDS];
    pause_all();
    if (gpu.commands) {
        [gpu.commands commit];
        if (waits) [gpu.commands waitUntilCompleted];
        s->commands = gpu.last = gpu.commands;
        gpu.commands = nil;
    }
    gpu.copied = 0;
    s = &gpu.stores[++gpu.round % ROUNDS];
    [s->commands waitUntilCompleted];
    s->commands = nil;
    s->page = 0;
    s->used = 0;
}

void gpu_settle(void) { [gpu.last waitUntilScheduled]; }

/* ---- memory ---- */

static gpu_buffer *buffer_of(id<MTLBuffer> metal)
{
    gpu_buffer *b = metal ? calloc(1, sizeof *b) : NULL;
    if (b) b->metal = metal;
    return b;
}

unsigned long gpu_round(void) { return gpu.round; }

void *gpu_memory(size_t size, gpu_place *place)
{
    store *s = &gpu.stores[gpu.round % ROUNDS];
    while (s->page < s->n && s->used + size > s->pages[s->page]->metal.length) {
        s->page++;
        s->used = 0;
    }
    if (s->page == s->n) {
        if (s->n == PAGES) return NULL;
        s->pages[s->n] = buffer_of([gpu.device newBufferWithLength:size > A_PAGE ? size : A_PAGE options:MTLResourceStorageModeShared]);
        if (!s->pages[s->n]) return NULL;
        s->n++;
        s->used = 0;
    }
    *place = (gpu_place){ s->pages[s->page], s->used };
    s->used = (s->used + size + 15) / 16 * 16;
    return (char *)place->buffer->metal.contents + place->offset;
}

gpu_buffer *gpu_buffer_new(const void *bytes, size_t size)
{
    return size ? buffer_of([gpu.device newBufferWithBytes:bytes length:size options:MTLResourceStorageModeShared]) : NULL;
}

void gpu_buffer_delete(gpu_buffer *b)
{
    if (!b) return;
    b->metal = nil;                                /* The commands that need it keep it. */
    free(b);
}

/* ---- textures ---- */

static id<MTLTexture> texture_of(int width, int height, MTLPixelFormat format, MTLTextureUsage usage, NSUInteger samples, bool smaller)
{
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:(NSUInteger)width height:(NSUInteger)height mipmapped:smaller];
    d.usage = usage;
    d.storageMode = MTLStorageModePrivate;
    if (samples > 1) {
        d.textureType = MTLTextureType2DMultisample;
        d.sampleCount = samples;
    }
    return [gpu.device newTextureWithDescriptor:d];
}

static gpu_texture *with(id<MTLTexture> metal)
{
    gpu_texture *t = metal ? calloc(1, sizeof *t) : NULL;
    if (t) t->metal = metal;
    return t;
}

gpu_texture *gpu_texture_new(int width, int height, bool depth)
{
    return with(depth ? texture_of(width, height, MTLPixelFormatDepth32Float, MTLTextureUsageRenderTarget, 1, false)
                      : texture_of(width, height, MTLPixelFormatRGBA8Unorm, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget, 1, false));
}

void gpu_texture_delete(gpu_texture *t)
{
    if (!t) return;
    if (gpu.target.colour == t || gpu.target.depth == t) {
        pause_all();
        gpu.begun = false;
    }
    t->metal = nil;                                /* as above */
    free(t);
}

void gpu_texture_write(gpu_texture *t, int x, int y, int width, int height, gpu_place pixels)
{
    const NSUInteger row = (NSUInteger)width * 4;
    [copying() copyFromBuffer:pixels.buffer->metal sourceOffset:pixels.offset sourceBytesPerRow:row sourceBytesPerImage:row * (NSUInteger)height
                   sourceSize:MTLSizeMake((NSUInteger)width, (NSUInteger)height, 1) toTexture:t->metal destinationSlice:0 destinationLevel:0
            destinationOrigin:MTLOriginMake((NSUInteger)x, (NSUInteger)y, 0)];
    gpu.copied += row * (NSUInteger)height;
    if (gpu.copied > A_ROUND) next_round(false);
}

gpu_texture *gpu_texture_smaller(gpu_texture *t)
{
    const NSUInteger width = t->metal.width, height = t->metal.height;
    gpu_texture *all = with(texture_of((int)width, (int)height, MTLPixelFormatRGBA8Unorm, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget, 1, true));
    if (!all) return NULL;
    [copying() copyFromTexture:t->metal sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(width, height, 1)
                     toTexture:all->metal destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
    if (all->metal.mipmapLevelCount > 1) [copying() generateMipmapsForTexture:all->metal];
    gpu_texture_delete(t);
    return all;
}

/* ---- the screen ---- */

bool gpu_screen(int width, int height, int samples)
{
    if (!open_gpu()) return false;
    pause_all();
    gpu.begun = false;
    gpu.samples = samples > 1 && [gpu.device supportsTextureSampleCount:(NSUInteger)samples] ? (NSUInteger)samples : 1;
    gpu.screen = texture_of(width, height, MTLPixelFormatRGBA8Unorm, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget, 1, false);
    gpu.many = gpu.samples > 1 ? texture_of(width, height, MTLPixelFormatRGBA8Unorm, MTLTextureUsageRenderTarget, gpu.samples, false) : nil;
    gpu.depth = texture_of(width, height, MTLPixelFormatDepth32Float, MTLTextureUsageRenderTarget, gpu.samples, false);
    gpu.layer.drawableSize = CGSizeMake(width, height);
    return gpu.screen && gpu.depth && (gpu.samples == 1 || gpu.many);
}

void gpu_show(void)
{
    @autoreleasepool {
        id<CAMetalDrawable> to;
        pause_all();
        to = [gpu.layer nextDrawable];
        if (to) {
            MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
            id<MTLRenderCommandEncoder> e;
            if (!gpu.showing) {
                MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
                d.vertexFunction = [gpu.library newFunctionWithName:@"whole"];
                d.fragmentFunction = [gpu.library newFunctionWithName:@"shown"];
                d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
                gpu.showing = [gpu.device newRenderPipelineStateWithDescriptor:d error:NULL];
            }
            pass.colorAttachments[0].texture = to.texture;
            pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            e = [commands() renderCommandEncoderWithDescriptor:pass];
            [e setRenderPipelineState:gpu.showing];
            [e setFragmentTexture:gpu.screen atIndex:0];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [e endEncoding];
            [commands() presentDrawable:to];
        }
        gpu.begun = false;
        next_round(false);
    }
}

void gpu_read(gpu_texture *t, int x, int y, int width, int height, uint8_t *pixels)
{
    const NSUInteger row = (NSUInteger)width * 4, size = row * (NSUInteger)height;
    id<MTLBuffer> to = [gpu.device newBufferWithLength:size options:MTLResourceStorageModeShared];
    [copying() copyFromTexture:t ? t->metal : gpu.screen sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake((NSUInteger)x, (NSUInteger)y, 0)
                    sourceSize:MTLSizeMake((NSUInteger)width, (NSUInteger)height, 1) toBuffer:to destinationOffset:0 destinationBytesPerRow:row
         destinationBytesPerImage:size];
    next_round(true);
    if (to) memcpy(pixels, to.contents, size);
}

/* ---- drawing ---- */

/* Opens the target. If it was open before, and something else came in between, what is on it stays. */
static void open_target(bool first)
{
    const gpu_target *t = &gpu.target;
    const bool screen = !t->colour;
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    MTLRenderPassColorAttachmentDescriptor *colour = pass.colorAttachments[0];
    id<MTLTexture> depth = screen ? gpu.depth : t->depth ? t->depth->metal : nil;
    pause_all();
    colour.texture = !screen ? t->colour->metal : gpu.samples > 1 ? gpu.many : gpu.screen;
    colour.loadAction = first && t->clears_colour ? MTLLoadActionClear : MTLLoadActionLoad;
    colour.clearColor = MTLClearColorMake(t->red, t->green, t->blue, t->alpha);
    colour.storeAction = MTLStoreActionStore;
    if (screen && gpu.samples > 1) {
        colour.resolveTexture = gpu.screen;
        colour.storeAction = MTLStoreActionStoreAndMultisampleResolve;
    }
    if (depth) {
        pass.depthAttachment.texture = depth;
        pass.depthAttachment.loadAction = first && t->clears_depth ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.depthAttachment.clearDepth = t->far;
        pass.depthAttachment.storeAction = MTLStoreActionStore;
    }
    gpu.drawing = [commands() renderCommandEncoderWithDescriptor:pass];
}

void gpu_begin(const gpu_target *target)
{
    gpu.target = *target;
    gpu.begun = true;
    open_target(true);
}

static MTLBlendFactor blend_factor(gpu_factor f)
{
    static const MTLBlendFactor factors[] = {
        [GPU_ZERO] = MTLBlendFactorZero, [GPU_ONE] = MTLBlendFactorOne, [GPU_SOURCE_COLOUR] = MTLBlendFactorSourceColor,
        [GPU_ONE_MINUS_SOURCE_COLOUR] = MTLBlendFactorOneMinusSourceColor, [GPU_SOURCE_ALPHA] = MTLBlendFactorSourceAlpha,
        [GPU_ONE_MINUS_SOURCE_ALPHA] = MTLBlendFactorOneMinusSourceAlpha, [GPU_DESTINATION_ALPHA] = MTLBlendFactorDestinationAlpha,
        [GPU_ONE_MINUS_DESTINATION_ALPHA] = MTLBlendFactorOneMinusDestinationAlpha, [GPU_DESTINATION_COLOUR] = MTLBlendFactorDestinationColor,
        [GPU_ONE_MINUS_DESTINATION_COLOUR] = MTLBlendFactorOneMinusDestinationColor, [GPU_SOURCE_ALPHA_SATURATED] = MTLBlendFactorSourceAlphaSaturated,
    };
    return factors[f];
}

static MTLBlendOperation blend_operation(gpu_operation o)
{
    return o == GPU_ADDS ? MTLBlendOperationAdd : o == GPU_SUBTRACTS ? MTLBlendOperationSubtract : MTLBlendOperationReverseSubtract;
}

/* Metal has one for each way of blending and each kind of target. They are made when they are needed first. */
static id<MTLRenderPipelineState> pipeline_for(const gpu_draw *d, NSUInteger samples, bool has_depth)
{
    const gpu_blend *b = &d->blend;
    const uint64_t key = (uint64_t)b->source | (uint64_t)b->destination << 4 | (uint64_t)b->source_alpha << 8 | (uint64_t)b->destination_alpha << 12
        | (uint64_t)b->operation << 16 | (uint64_t)b->operation_alpha << 18 | (uint64_t)d->writes_colour << 20 | (uint64_t)has_depth << 21 | (uint64_t)samples << 22;
    MTLRenderPipelineDescriptor *p;
    MTLRenderPipelineColorAttachmentDescriptor *colour;
    id<MTLRenderPipelineState> state;
    NSError *error = nil;
    for (int i = 0; i < gpu.n; i++)
        if (gpu.pipelines[i].key == key) return gpu.pipelines[i].state;
    p = [MTLRenderPipelineDescriptor new];
    p.vertexFunction = [gpu.library newFunctionWithName:@"corner"];
    p.fragmentFunction = [gpu.library newFunctionWithName:@"surface"];
    p.rasterSampleCount = samples;
    p.depthAttachmentPixelFormat = has_depth ? MTLPixelFormatDepth32Float : MTLPixelFormatInvalid;
    colour = p.colorAttachments[0];
    colour.pixelFormat = MTLPixelFormatRGBA8Unorm;
    colour.writeMask = d->writes_colour ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
    colour.blendingEnabled = b->source != GPU_ONE || b->destination != GPU_ZERO || b->source_alpha != GPU_ONE || b->destination_alpha != GPU_ZERO
        || b->operation != GPU_ADDS || b->operation_alpha != GPU_ADDS;
    colour.sourceRGBBlendFactor = blend_factor(b->source);
    colour.destinationRGBBlendFactor = blend_factor(b->destination);
    colour.sourceAlphaBlendFactor = blend_factor(b->source_alpha);
    colour.destinationAlphaBlendFactor = blend_factor(b->destination_alpha);
    colour.rgbBlendOperation = blend_operation(b->operation);
    colour.alphaBlendOperation = blend_operation(b->operation_alpha);
    state = [gpu.device newRenderPipelineStateWithDescriptor:p error:&error];
    if (!state) NSLog(@"The GPU can't draw like this: %@", error);
    else if (gpu.n < PIPELINES) gpu.pipelines[gpu.n++] = (pipeline){ key, state };
    return state;
}

static id<MTLDepthStencilState> test_for(gpu_test test, bool writes)
{
    static const MTLCompareFunction compares[] = {
        [GPU_NEVER] = MTLCompareFunctionNever, [GPU_LESS] = MTLCompareFunctionLess, [GPU_EQUAL] = MTLCompareFunctionEqual, [GPU_LEQUAL] = MTLCompareFunctionLessEqual,
        [GPU_GREATER] = MTLCompareFunctionGreater, [GPU_NOTEQUAL] = MTLCompareFunctionNotEqual, [GPU_GEQUAL] = MTLCompareFunctionGreaterEqual,
        [GPU_ALWAYS] = MTLCompareFunctionAlways,
    };
    if (!gpu.tests[test][writes]) {
        MTLDepthStencilDescriptor *d = [MTLDepthStencilDescriptor new];
        d.depthCompareFunction = compares[test];
        d.depthWriteEnabled = writes;
        gpu.tests[test][writes] = [gpu.device newDepthStencilStateWithDescriptor:d];
    }
    return gpu.tests[test][writes];
}

static MTLSamplerAddressMode address(gpu_edge e)
{
    return e == GPU_REPEATS ? MTLSamplerAddressModeRepeat : e == GPU_STAYS ? MTLSamplerAddressModeClampToEdge : MTLSamplerAddressModeMirrorRepeat;
}

static id<MTLSamplerState> sampler_for(const gpu_draw *d)
{
    __strong id<MTLSamplerState> *s = &gpu.samplers[d->smooth][d->smooth_smaller][d->smooth_between][d->sizes][d->edge_x][d->edge_y];
    if (!*s) {
        MTLSamplerDescriptor *of = [MTLSamplerDescriptor new];
        of.magFilter = d->smooth ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        of.minFilter = d->smooth_smaller ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        of.mipFilter = !d->sizes ? MTLSamplerMipFilterNotMipmapped : d->smooth_between ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNearest;
        of.sAddressMode = address(d->edge_x);
        of.tAddressMode = address(d->edge_y);
        *s = [gpu.device newSamplerStateWithDescriptor:of];
    }
    return *s;
}

void gpu_add(const gpu_draw *d)
{
    const bool screen = !gpu.target.colour, has_depth = screen || gpu.target.depth;
    const MTLPrimitiveType shape = d->shape == GPU_LINES ? MTLPrimitiveTypeLine : d->shape == GPU_TRIANGLE_STRIP ? MTLPrimitiveTypeTriangleStrip : MTLPrimitiveTypeTriangle;
    /* What isn't there isn't read. But something has to be in its place. */
    const gpu_place texcoords = d->texcoords.buffer ? d->texcoords : d->positions, colours = d->colours.buffer ? d->colours : d->positions;
    numbers all = { .texcoord = { d->texcoord[0], d->texcoord[1] }, .has_texcoords = d->texcoords.buffer != NULL, .has_colours = d->colours.buffer != NULL };
    id<MTLRenderPipelineState> state;
    id<MTLRenderCommandEncoder> e;
    if (!gpu.begun || !(state = pipeline_for(d, screen ? gpu.samples : 1, has_depth))) return;
    if (!gpu.drawing) open_target(false);
    e = gpu.drawing;
    memcpy(all.transform, d->transform, sizeof all.transform);
    memcpy(all.tint, d->tint, sizeof all.tint);
    memcpy(all.colour, d->colour, sizeof all.colour);
    [e setRenderPipelineState:state];
    [e setDepthStencilState:test_for(has_depth ? d->depth : GPU_ALWAYS, has_depth && d->writes_depth)];
    [e setCullMode:!d->culls ? MTLCullModeNone : d->culls_front ? MTLCullModeFront : MTLCullModeBack];
    [e setFrontFacingWinding:d->clockwise ? MTLWindingCounterClockwise : MTLWindingClockwise];            /* upside down it is the other way */
    [e setViewport:(MTLViewport){ d->viewport[0], d->viewport[1], d->viewport[2], d->viewport[3], 0, 1 }];
    [e setScissorRect:(MTLScissorRect){ (NSUInteger)d->scissor[0], (NSUInteger)d->scissor[1], (NSUInteger)d->scissor[2], (NSUInteger)d->scissor[3] }];
    [e setVertexBytes:&all length:sizeof all atIndex:0];
    [e setFragmentBytes:&all length:sizeof all atIndex:0];
    [e setVertexBuffer:d->positions.buffer->metal offset:d->positions.offset atIndex:1];
    [e setVertexBuffer:texcoords.buffer->metal offset:texcoords.offset atIndex:2];
    [e setVertexBuffer:colours.buffer->metal offset:colours.offset atIndex:3];
    [e setFragmentTexture:d->texture->metal atIndex:0];
    [e setFragmentSamplerState:sampler_for(d) atIndex:0];
    if (d->indices.buffer)
        [e drawIndexedPrimitives:shape indexCount:(NSUInteger)d->count indexType:MTLIndexTypeUInt16 indexBuffer:d->indices.buffer->metal indexBufferOffset:d->indices.offset];
    else [e drawPrimitives:shape vertexStart:(NSUInteger)d->first vertexCount:(NSUInteger)d->count];
}
