/*
 * Whether raylib draws through gles.c what it should: rectangles, textures, textures that are drawn on, a scissor, depth, blending and meshes,
 * each pixel that matters by its colour. The GPU here draws into memory, and ends the test if Metal would refuse something.
 */
#include <string.h>

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#include "check.h"
#include "gpu_memory.h"
#include "host_script.h"
#include "uikit.h"

/* The numbers of GLES2/gl2.h are those that raylib has for other platforms. */
#include "GLES2/gl2.h"
#include "GLES2/gl2ext.h"
static const struct { const char *name; unsigned ours; } numbers[] = {
#define N(name) { #name, name }
    N(GL_DEPTH_BUFFER_BIT), N(GL_COLOR_BUFFER_BIT), N(GL_LINES), N(GL_TRIANGLES), N(GL_TRIANGLE_STRIP), N(GL_SRC_COLOR), N(GL_ONE_MINUS_SRC_COLOR), N(GL_SRC_ALPHA),
    N(GL_ONE_MINUS_SRC_ALPHA), N(GL_DST_ALPHA), N(GL_ONE_MINUS_DST_ALPHA), N(GL_DST_COLOR), N(GL_ONE_MINUS_DST_COLOR), N(GL_SRC_ALPHA_SATURATE), N(GL_FUNC_ADD),
    N(GL_FUNC_SUBTRACT), N(GL_FUNC_REVERSE_SUBTRACT), N(GL_NEVER), N(GL_LESS), N(GL_EQUAL), N(GL_LEQUAL), N(GL_GREATER), N(GL_NOTEQUAL), N(GL_GEQUAL), N(GL_ALWAYS),
    N(GL_FRONT), N(GL_BACK), N(GL_FRONT_AND_BACK), N(GL_CW), N(GL_CCW), N(GL_CULL_FACE), N(GL_DEPTH_TEST), N(GL_BLEND), N(GL_SCISSOR_TEST), N(GL_UNPACK_ALIGNMENT),
    N(GL_PACK_ALIGNMENT), N(GL_MAX_TEXTURE_SIZE), N(GL_UNSIGNED_BYTE), N(GL_UNSIGNED_SHORT), N(GL_UNSIGNED_INT), N(GL_FLOAT), N(GL_UNSIGNED_SHORT_4_4_4_4),
    N(GL_UNSIGNED_SHORT_5_5_5_1), N(GL_UNSIGNED_SHORT_5_6_5), N(GL_DEPTH_COMPONENT), N(GL_ALPHA), N(GL_RGB), N(GL_RGBA), N(GL_LUMINANCE), N(GL_LUMINANCE_ALPHA),
    N(GL_DEPTH_COMPONENT16), N(GL_VENDOR), N(GL_RENDERER), N(GL_VERSION), N(GL_EXTENSIONS), N(GL_TEXTURE_2D), N(GL_TEXTURE), N(GL_TEXTURE_CUBE_MAP),
    N(GL_TEXTURE_CUBE_MAP_POSITIVE_X), N(GL_TEXTURE0), N(GL_NEAREST), N(GL_LINEAR), N(GL_NEAREST_MIPMAP_NEAREST), N(GL_LINEAR_MIPMAP_NEAREST), N(GL_NEAREST_MIPMAP_LINEAR),
    N(GL_LINEAR_MIPMAP_LINEAR), N(GL_TEXTURE_MAG_FILTER), N(GL_TEXTURE_MIN_FILTER), N(GL_TEXTURE_WRAP_S), N(GL_TEXTURE_WRAP_T), N(GL_REPEAT), N(GL_CLAMP_TO_EDGE),
    N(GL_MIRRORED_REPEAT), N(GL_ARRAY_BUFFER), N(GL_ELEMENT_ARRAY_BUFFER), N(GL_STREAM_DRAW), N(GL_STATIC_DRAW), N(GL_DYNAMIC_DRAW), N(GL_FRAGMENT_SHADER), N(GL_VERTEX_SHADER),
    N(GL_COMPILE_STATUS), N(GL_LINK_STATUS), N(GL_INFO_LOG_LENGTH), N(GL_SHADING_LANGUAGE_VERSION), N(GL_FRAMEBUFFER_BINDING), N(GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE),
    N(GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME), N(GL_FRAMEBUFFER_COMPLETE), N(GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT), N(GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT),
    N(GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS), N(GL_FRAMEBUFFER_UNSUPPORTED), N(GL_COLOR_ATTACHMENT0), N(GL_DEPTH_ATTACHMENT), N(GL_STENCIL_ATTACHMENT), N(GL_FRAMEBUFFER),
    N(GL_RENDERBUFFER), N(GL_INVALID_ENUM), N(GL_INVALID_VALUE), N(GL_INVALID_OPERATION), N(GL_DEPTH_COMPONENT24_OES), N(GL_DEPTH_COMPONENT32_OES), N(GL_HALF_FLOAT_OES),
#undef N
};

static void check_numbers(const char *path)
{
    char *text = LoadFileText(path);
    CHECK(text, "%s is not there", path);
    if (!text) return;
    for (size_t i = 0; i < sizeof numbers / sizeof *numbers; i++) {
        char define[100];
        const char *at;
        unsigned theirs = 0;
        snprintf(define, sizeof define, "#define %s ", numbers[i].name);
        at = strstr(text, define);
        CHECK(at && sscanf(at + strlen(define), "%i", (int *)&theirs) == 1 && theirs == numbers[i].ours, "%s is 0x%x here, and 0x%x there", numbers[i].name, numbers[i].ours, theirs);
    }
    UnloadFileText(text);
}

/* ---- pixels ---- */

static Image seen;

static void end(void)
{
    EndDrawing();
    if (seen.data) UnloadImage(seen);
    seen = LoadImageFromScreen();
}

static bool near(int a, int b) { return a - b <= 2 && b - a <= 2; }

static void is(int line, float x, float y, Color wanted)
{
    const Vector2 density = GetWindowScaleDPI();
    const Color c = GetImageColor(seen, (int)((x + 0.5f) * density.x), (int)((y + 0.5f) * density.y));
    CHECK(near(c.r, wanted.r) && near(c.g, wanted.g) && near(c.b, wanted.b), "line %d: at %g, %g it is %d %d %d, and not %d %d %d", line, x, y, c.r, c.g, c.b, wanted.r, wanted.g, wanted.b);
}
#define IS(x, y, ...) is(__LINE__, x, y, (Color){ __VA_ARGS__, 255 })
#define IS_RED(x, y) IS(x, y, 255, 0, 0)
#define IS_GREEN(x, y) IS(x, y, 0, 255, 0)
#define IS_BLUE(x, y) IS(x, y, 0, 0, 255)
#define IS_BLACK(x, y) IS(x, y, 0, 0, 0)

static const Color red = { 255, 0, 0, 255 }, green = { 0, 255, 0, 255 }, blue = { 0, 0, 255, 255 };

static void shapes(void)
{
    BeginDrawing();
    ClearBackground(BLACK);
    DrawRectangle(10, 20, 30, 40, red);
    DrawRectangle(20, 30, 10, 10, (Color){ 0, 255, 0, 128 });
    end();
    IS_RED(10, 20);
    IS_RED(39, 59);
    IS_BLACK(9, 20);
    IS_BLACK(10, 19);
    IS_BLACK(40, 59);
    IS_BLACK(39, 60);
    IS(25, 35, 127, 128, 0);
}

static void textures(void)
{
    /* the upper row is red and green, the lower one blue and grey */
    unsigned char pixels[16] = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 80, 80, 80, 255 }, other[4] = { 255, 255, 0, 255 };
    unsigned char greys[4] = { 200, 128, 100, 255 }, two[4] = { 0x00, 0xF8, 0xE0, 0x07 };
    Texture2D t = LoadTextureFromImage((Image){ pixels, 2, 2, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 }), grey, small;
    RenderTexture2D page = LoadRenderTexture(40, 20);
    CHECK(IsTextureValid(t) && IsRenderTextureValid(page), "textures can't be made");
    BeginTextureMode(page);
    ClearBackground(blue);
    DrawRectangle(0, 0, 40, 5, red);               /* on top */
    EndTextureMode();
    grey = LoadTextureFromImage((Image){ greys, 2, 1, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA });
    small = LoadTextureFromImage((Image){ two, 2, 1, 1, PIXELFORMAT_UNCOMPRESSED_R5G6B5 });
    BeginDrawing();
    ClearBackground(BLACK);
    DrawTextureEx(t, (Vector2){ 10, 10 }, 0, 10, WHITE);
    DrawTextureRec(page.texture, (Rectangle){ 0, 0, 40, -20 }, (Vector2){ 50, 10 }, WHITE);
    DrawTextureEx(grey, (Vector2){ 10, 50 }, 0, 10, WHITE);
    DrawTextureEx(small, (Vector2){ 50, 50 }, 0, 10, WHITE);
    DrawTexturePro(t, (Rectangle){ 0, 0, 4, 2 }, (Rectangle){ 100, 10, 40, 20 }, (Vector2){ 0, 0 }, 0, WHITE);         /* twice beside itself */
    end();
    IS_RED(12, 12);
    IS_GREEN(27, 12);
    IS_BLUE(12, 27);
    IS(27, 27, 80, 80, 80);
    IS_RED(52, 11);
    IS_BLUE(52, 20);
    IS(12, 52, 100, 100, 100);                     /* half of 200 */
    IS(27, 52, 100, 100, 100);
    IS_RED(52, 52);
    IS_GREEN(67, 52);
    IS_RED(122, 12);
    IS_GREEN(137, 12);

    /* What was drawn before a texture changes shows it as it was. */
    BeginDrawing();
    ClearBackground(BLACK);
    DrawTextureEx(t, (Vector2){ 10, 10 }, 0, 10, WHITE);
    rlDrawRenderBatchActive();
    UpdateTextureRec(t, (Rectangle){ 1, 0, 1, 1 }, other);
    DrawTextureEx(t, (Vector2){ 40, 10 }, 0, 10, WHITE);
    end();
    IS_GREEN(27, 12);
    IS(57, 12, 255, 255, 0);
    IS_RED(42, 12);

    /* a texture that is drawn on between two parts of the screen, which keeps the first */
    BeginDrawing();
    ClearBackground(green);
    BeginTextureMode(page);
    ClearBackground(red);
    EndTextureMode();
    DrawTextureRec(page.texture, (Rectangle){ 0, 0, 40, -20 }, (Vector2){ 50, 10 }, WHITE);
    end();
    IS_GREEN(10, 10);
    IS_RED(60, 15);
    UnloadTexture(t);
    UnloadTexture(grey);
    UnloadTexture(small);
    UnloadRenderTexture(page);
}

static void smaller(void)
{
    static unsigned char board[64 * 64 * 4];
    Texture2D t;
    for (int i = 0; i < 64 * 64; i++) memset(board + i * 4, (i % 64 + i / 64) % 2 ? 255 : 0, 3), board[i * 4 + 3] = 255;
    t = LoadTextureFromImage((Image){ board, 64, 64, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 });
    GenTextureMipmaps(&t);
    CHECK(t.mipmaps == 7, "a texture of 64 pixels has %d sizes", t.mipmaps);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    BeginDrawing();
    ClearBackground(red);
    DrawTexturePro(t, (Rectangle){ 0, 0, 64, 64 }, (Rectangle){ 10, 10, 8, 8 }, (Vector2){ 0, 0 }, 0, WHITE);
    end();
    IS(13, 13, 128, 128, 128);
    UnloadTexture(t);
}

static void parts(void)
{
    BeginDrawing();
    ClearBackground(blue);
    BeginScissorMode(20, 30, 10, 5);
    ClearBackground(green);
    DrawRectangle(0, 0, 25, 100, red);
    EndScissorMode();
    BeginScissorMode(-50, -50, 10, 10);            /* beside the screen */
    DrawRectangle(0, 0, 100, 100, red);
    EndScissorMode();
    end();
    IS_BLUE(19, 32);
    IS_RED(20, 30);
    IS_RED(24, 34);
    IS_GREEN(25, 30);
    IS_GREEN(29, 34);
    IS_BLUE(30, 32);
    IS_BLUE(25, 29);
    IS_BLUE(25, 35);
}

static void blending(void)
{
    BeginDrawing();
    ClearBackground((Color){ 100, 100, 100, 255 });
    BeginBlendMode(BLEND_ADDITIVE);
    DrawRectangle(0, 0, 10, 10, (Color){ 50, 0, 0, 255 });
    EndBlendMode();
    BeginBlendMode(BLEND_MULTIPLIED);
    DrawRectangle(20, 0, 10, 10, (Color){ 128, 255, 0, 255 });
    EndBlendMode();
    BeginBlendMode(BLEND_SUBTRACT_COLORS);
    DrawRectangle(40, 0, 10, 10, (Color){ 150, 100, 50, 255 });
    EndBlendMode();
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    DrawRectangle(60, 0, 10, 10, (Color){ 50, 0, 0, 128 });
    EndBlendMode();
    end();
    IS(5, 5, 150, 100, 100);
    IS(25, 5, 50, 100, 0);
    IS(45, 5, 50, 0, 0);
    IS(65, 5, 100, 50, 50);
}

static void depth(void)
{
    const float x = (float)GetScreenWidth() / 2, y = (float)GetScreenHeight() / 2, unit = (x < y ? x : y) / 5;                    /* Ten of them fit on the screen. */
    const Camera3D camera = { .position = { 0, 0, 10 }, .up = { 0, 1, 0 }, .fovy = y * 2 / unit, .projection = CAMERA_ORTHOGRAPHIC };
    float corners[] = { -1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0 };
    unsigned short indices[] = { 0, 1, 2, 0, 2, 3 };
    unsigned char colours[] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
    Mesh mesh = { .vertexCount = 4, .triangleCount = 2, .vertices = corners, .indices = indices, .colors = colours };
    Material plain = LoadMaterialDefault();
    UploadMesh(&mesh, false);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode3D(camera);
    plain.maps[MATERIAL_MAP_DIFFUSE].color = red;
    DrawMesh(mesh, plain, MatrixTranslate(0, 0, 2));                                             /* in front, and drawn first */
    plain.maps[MATERIAL_MAP_DIFFUSE].color = green;
    DrawMesh(mesh, plain, MatrixTranslate(1, 1, 0));
    plain.maps[MATERIAL_MAP_DIFFUSE].color = blue;
    DrawMesh(mesh, plain, MatrixMultiply(MatrixRotateY(PI), MatrixTranslate(-3, 0, 0)));         /* its back */
    EndMode3D();
    end();
    IS_RED(x, y);
    IS_RED(x + unit * 0.9f, y - unit * 0.9f);
    IS_GREEN(x + unit * 1.5f, y - unit * 1.5f);
    IS_BLACK(x - unit * 3, y);

    /* the back as well, and colours that change */
    for (int i = 0; i < 4; i++) memcpy(colours + i * 4, (unsigned char[]){ 255, 255, 0, 255 }, 4);
    UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, colours, sizeof colours, 0);
    plain.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode3D(camera);
    rlDisableBackfaceCulling();
    DrawMesh(mesh, plain, MatrixRotateY(PI));
    rlDisableDepthMask();
    plain.maps[MATERIAL_MAP_DIFFUSE].color = red;
    DrawMesh(mesh, plain, MatrixTranslate(3, 0, 3));
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    plain.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 0, 255, 255, 255 };
    DrawMesh(mesh, plain, MatrixTranslate(3, 0, 1));                                             /* The one before has left no depth. */
    rlEnableBackfaceCulling();
    EndMode3D();
    end();
    IS(x, y, 255, 255, 0);
    IS_GREEN(x + unit * 3, y);
    UnloadMaterial(plain);
    rlUnloadVertexBuffer(mesh.vboId[0]);
    rlUnloadVertexBuffer(mesh.vboId[3]);
    rlUnloadVertexBuffer(mesh.vboId[6]);
    MemFree(mesh.vboId);
}

static void nothing_leaks(void)
{
    const gpu_counts before = gpu_counted();
    for (int i = 0; i < 20; i++) {
        shapes();
        textures();
        smaller();
        depth();
    }
    CHECK(gpu_counted().textures == before.textures && gpu_counted().buffers == before.buffers, "%ld textures and %ld buffers more than before",
          gpu_counted().textures - before.textures, gpu_counted().buffers - before.buffers);
}

/* A frame of a page takes little of the memory for the GPU: only what is drawn, and not all of raylib's buffers. */
static void little_is_copied(void)
{
    size_t before = gpu_counted().memory, one;
    BeginDrawing();
    ClearBackground(BLACK);
    for (int i = 0; i < 100; i++) DrawRectangle(i, i, 5, 5, red);
    EndDrawing();
    one = gpu_counted().memory - before;
    CHECK(one < 100 * 4 * 32 + 100 * 12, "a hundred rectangles take %zu bytes", one);
}

static void refused(void)
{
    const int level = LOG_WARNING;
    Shader s;
    SetTraceLogLevel(LOG_NONE);
    s = LoadShaderFromMemory(NULL, "void main() { gl_FragColor = vec4(1.0); }");
    SetTraceLogLevel(level);
    CHECK(s.id == rlGetShaderIdDefault() || !s.id, "another shader is taken");
    if (s.id != rlGetShaderIdDefault()) UnloadShader(s);
}

static void all_of_it(void)
{
    shapes();
    textures();
    smaller();
    parts();
    blending();
    depth();
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    if (argc > 1) check_numbers(argv[1]);
    InitWindow(200, 150, "gles");
    CHECK(GetScreenWidth() == 390 && GetScreenHeight() == 844 && GetRenderWidth() == 390, "the window is not as large as the view: %d x %d", GetScreenWidth(), GetScreenHeight());
    all_of_it();
    script_view(300, 200, 2);                      /* All is counted in points, whatever a point has of pixels. */
    CHECK(GetScreenWidth() == 300 && GetRenderWidth() == 600 && GetRenderHeight() == 400 && IsWindowResized(), "it doesn't get larger");
    all_of_it();
    script_view(250, 200, 3);
    all_of_it();
    nothing_leaks();
    little_is_copied();
    refused();
    UnloadImage(seen);
    CloseWindow();
    CHECK(gpu_counted().buffers == 0, "%ld buffers are left at the end", gpu_counted().buffers);
    return checked("gles");
}
