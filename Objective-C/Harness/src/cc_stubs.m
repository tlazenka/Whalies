/*
 * Reference harness: stand-ins for the cocos2d classes that only exist to
 * talk to the GPU or to decode images.
 *
 * The real headers (and therefore the real instance layouts and method
 * signatures) are used; only the implementations are replaced.  Textures
 * carry the pixel size read from the PNG header and nothing else, shader
 * programs are inert, and the GL view is a plain rectangle that forwards
 * touches to the touch dispatcher exactly as the real view does.
 */
#import "cocos2d.h"

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

/* ---- CoreGraphics image crumbs used by CCDirector's FPS label --------- */

CGDataProviderRef CGDataProviderCreateWithCFData(CFDataRef data) { return (CGDataProviderRef)data; }
CGImageRef CGImageCreateWithPNGDataProvider(CGDataProviderRef source, const CGFloat *decode, bool shouldInterpolate, int intent)
{
	(void)decode; (void)shouldInterpolate; (void)intent;
	return (CGImageRef)source;
}
void CGDataProviderRelease(CGDataProviderRef provider) { (void)provider; }
void CGImageRelease(CGImageRef image) { (void)image; }

/* Read width/height (and whether there is an alpha channel) from a PNG header. */
static BOOL png_info(const unsigned char *d, size_t n, unsigned *w, unsigned *h, BOOL *alpha)
{
	static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	if (n < 29 || memcmp(d, sig, 8) != 0 || memcmp(d + 12, "IHDR", 4) != 0) return NO;
	*w = ((unsigned)d[16] << 24) | ((unsigned)d[17] << 16) | ((unsigned)d[18] << 8) | d[19];
	*h = ((unsigned)d[20] << 24) | ((unsigned)d[21] << 16) | ((unsigned)d[22] << 8) | d[23];
	unsigned colorType = d[25];
	*alpha = (colorType == 4 || colorType == 6);
	return YES;
}

/* ---- CCTexture2D ------------------------------------------------------- */

static CCTexture2DPixelFormat defaultAlphaPixelFormat_ = kCCTexture2DPixelFormat_Default;
static GLuint nextTextureName_ = 1;

@implementation CCTexture2D

@synthesize contentSizeInPixels = _size, pixelFormat = _format, pixelsWide = _width, pixelsHigh = _height, name = _name, maxS = _maxS, maxT = _maxT;
@synthesize hasPremultipliedAlpha = _hasPremultipliedAlpha;
@synthesize shaderProgram = _shaderProgram;
@synthesize resolutionType = _resolutionType;

- (id)initWithData:(const void *)data pixelFormat:(CCTexture2DPixelFormat)pixelFormat pixelsWide:(NSUInteger)width pixelsHigh:(NSUInteger)height contentSize:(CGSize)size
{
	(void)data;
	if ((self = [super init])) {
		_name = nextTextureName_++;
		_size = size;
		_width = width;
		_height = height;
		_format = pixelFormat;
		_maxS = size.width / (float)width;
		_maxT = size.height / (float)height;
		_hasPremultipliedAlpha = NO;
		_hasMipmaps = NO;
		_resolutionType = kCCResolutionUnknown;
		self.shaderProgram = [[CCShaderCache sharedShaderCache] programForKey:kCCShader_PositionTexture];
	}
	return self;
}

/* What -initWithCGImage:resolutionType: amounts to once pixels are ignored:
 * the texture is exactly as large as the image (iOS GLES2 has NPOT). */
- (id)ref_initWithPNGBytes:(const void *)bytes length:(size_t)len resolutionType:(ccResolutionType)resolution
{
	unsigned w, h;
	BOOL alpha;
	if (!bytes || !png_info(bytes, len, &w, &h, &alpha)) {
		[self release];
		return nil;
	}
	self = [self initWithData:NULL pixelFormat:kCCTexture2DPixelFormat_RGBA8888 pixelsWide:w pixelsHigh:h contentSize:CGSizeMake(w, h)];
	_hasPremultipliedAlpha = alpha;
	_resolutionType = resolution;
	return self;
}

- (void)dealloc
{
	[_shaderProgram release];
	[super dealloc];
}

- (void)releaseData:(void *)data { free(data); }
- (void *)keepData:(void *)data length:(NSUInteger)length { (void)length; return data; }

- (CGSize)contentSize
{
	CGSize ret;
	ret.width = _size.width / CC_CONTENT_SCALE_FACTOR();
	ret.height = _size.height / CC_CONTENT_SCALE_FACTOR();
	return ret;
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@ = %p | Name = %i | Dimensions = %lux%lu>", [self class], self, _name, (unsigned long)_width, (unsigned long)_height];
}

- (void)generateMipmap { _hasMipmaps = YES; }
- (void)setTexParameters:(ccTexParams *)texParams { (void)texParams; }
- (void)setAliasTexParameters {}
- (void)setAntiAliasTexParameters {}
- (void)drawAtPoint:(CGPoint)point { (void)point; }
- (void)drawInRect:(CGRect)rect { (void)rect; }

+ (void)setDefaultAlphaPixelFormat:(CCTexture2DPixelFormat)format { defaultAlphaPixelFormat_ = format; }
+ (CCTexture2DPixelFormat)defaultAlphaPixelFormat { return defaultAlphaPixelFormat_; }
+ (void)PVRImagesHavePremultipliedAlpha:(BOOL)haveAlphaPremultiplied { (void)haveAlphaPremultiplied; }

+ (NSUInteger)bitsPerPixelForFormat:(CCTexture2DPixelFormat)format
{
	switch (format) {
	case kCCTexture2DPixelFormat_RGBA8888: return 32;
	case kCCTexture2DPixelFormat_RGB888: return 24;
	case kCCTexture2DPixelFormat_A8: case kCCTexture2DPixelFormat_I8: return 8;
	default: return 16;
	}
}

- (NSUInteger)bitsPerPixelForFormat { return [[self class] bitsPerPixelForFormat:_format]; }
- (NSString *)stringForFormat { return @"RGBA8888"; }

@end

/* ---- CCTextureCache ---------------------------------------------------- */

static CCTextureCache *sharedTextureCache_ = nil;

@implementation CCTextureCache

+ (CCTextureCache *)sharedTextureCache
{
	if (!sharedTextureCache_) sharedTextureCache_ = [[self alloc] init];
	return sharedTextureCache_;
}

+ (void)purgeSharedTextureCache
{
	[sharedTextureCache_ release];
	sharedTextureCache_ = nil;
}

- (id)init
{
	if ((self = [super init]))
		_textures = [[NSMutableDictionary alloc] initWithCapacity:10];
	return self;
}

- (void)dealloc
{
	[_textures release];
	sharedTextureCache_ = nil;
	[super dealloc];
}

/* Same lookup, caching and failure behaviour as the real -addImage:. */
- (CCTexture2D *)addImage:(NSString *)path
{
	NSAssert(path != nil, @"TextureCache: fileimage MUST not be nil");
	CCFileUtils *fileUtils = [CCFileUtils sharedFileUtils];
	path = [fileUtils standarizePath:path];
	CCTexture2D *tex = [_textures objectForKey:path];
	if (!tex) {
		ccResolutionType resolution;
		NSString *fullpath = [fileUtils fullPathForFilename:path resolutionType:&resolution];
		if (!fullpath) return nil;
		NSData *data = [NSData dataWithContentsOfFile:fullpath];   /* nil when the file does not exist */
		tex = [[CCTexture2D alloc] ref_initWithPNGBytes:[data bytes] length:[data length] resolutionType:resolution];
		if (tex) [_textures setObject:tex forKey:path];
		[tex autorelease];
	}
	return tex;
}

- (CCTexture2D *)addCGImage:(CGImageRef)imageref forKey:(NSString *)key
{
	NSAssert(imageref != nil, @"TextureCache: image MUST not be nill");
	CCTexture2D *tex = nil;
	if (key && (tex = [_textures objectForKey:key])) return tex;
	NSData *data = (NSData *)imageref;   /* see CGImageCreateWithPNGDataProvider above */
	tex = [[CCTexture2D alloc] ref_initWithPNGBytes:[data bytes] length:[data length] resolutionType:kCCResolutionUnknown];
	if (tex && key) [_textures setObject:tex forKey:key];
	return [tex autorelease];
}

- (CCTexture2D *)textureForKey:(NSString *)key { return [_textures objectForKey:key]; }
- (void)removeAllTextures { [_textures removeAllObjects]; }

- (void)removeUnusedTextures
{
	NSArray *keys = [_textures allKeys];
	for (id key in keys) {
		id value = [_textures objectForKey:key];
		if ([value retainCount] == 1) [_textures removeObjectForKey:key];
	}
}

- (void)removeTexture:(CCTexture2D *)tex
{
	if (!tex) return;
	NSArray *keys = [_textures allKeys];
	for (id key in keys)
		if ([_textures objectForKey:key] == tex) [_textures removeObjectForKey:key];
}

- (void)removeTextureForKey:(NSString *)name
{
	if (!name) return;
	[_textures removeObjectForKey:name];
}

- (void)addImageAsync:(NSString *)filename target:(id)target selector:(SEL)selector
{
	[target performSelector:selector withObject:[self addImage:filename]];
}

- (CCTexture2D *)addPVRImage:(NSString *)filename { (void)filename; _ref_fatal("PVR textures are not supported by the harness"); }
- (void)dumpCachedTextureInfo {}

@end

/* ---- CCGLProgram / CCShaderCache --------------------------------------- */

@implementation CCGLProgram

@synthesize program = _program;

+ (id)programWithVertexShaderByteArray:(const GLchar *)v fragmentShaderByteArray:(const GLchar *)f
{
	return [[[self alloc] initWithVertexShaderByteArray:v fragmentShaderByteArray:f] autorelease];
}

+ (id)programWithVertexShaderFilename:(NSString *)v fragmentShaderFilename:(NSString *)f
{
	return [[[self alloc] initWithVertexShaderFilename:v fragmentShaderFilename:f] autorelease];
}

- (id)initWithVertexShaderByteArray:(const GLchar *)v fragmentShaderByteArray:(const GLchar *)f { (void)v; (void)f; return [super init]; }
- (id)initWithVertexShaderFilename:(NSString *)v fragmentShaderFilename:(NSString *)f { (void)v; (void)f; return [super init]; }
- (void)addAttribute:(NSString *)attributeName index:(GLuint)index { (void)attributeName; (void)index; }
- (BOOL)link { return YES; }
- (void)use {}
- (void)updateUniforms {}
- (GLint)uniformLocationForName:(NSString *)name { (void)name; return 0; }
- (void)setUniformLocation:(GLint)location withI1:(GLint)i1 { (void)location; (void)i1; }
- (void)setUniformLocation:(GLint)location withF1:(GLfloat)f1 { (void)location; (void)f1; }
- (void)setUniformLocation:(GLint)location withF1:(GLfloat)f1 f2:(GLfloat)f2 { (void)location; (void)f1; (void)f2; }
- (void)setUniformLocation:(GLint)location withF1:(GLfloat)f1 f2:(GLfloat)f2 f3:(GLfloat)f3 { (void)location; (void)f1; (void)f2; (void)f3; }
- (void)setUniformLocation:(GLint)location withF1:(GLfloat)f1 f2:(GLfloat)f2 f3:(GLfloat)f3 f4:(GLfloat)f4 { (void)location; (void)f1; (void)f2; (void)f3; (void)f4; }
- (void)setUniformLocation:(GLint)location with2fv:(GLfloat *)floats count:(NSUInteger)n { (void)location; (void)floats; (void)n; }
- (void)setUniformLocation:(GLint)location with3fv:(GLfloat *)floats count:(NSUInteger)n { (void)location; (void)floats; (void)n; }
- (void)setUniformLocation:(GLint)location with4fv:(GLvoid *)floats count:(NSUInteger)n { (void)location; (void)floats; (void)n; }
- (void)setUniformLocation:(GLint)location withMatrix4fv:(GLvoid *)matrix_array count:(NSUInteger)n { (void)location; (void)matrix_array; (void)n; }
- (void)setUniformsForBuiltins {}
- (void)setUniformForModelViewProjectionMatrix {}
- (NSString *)vertexShaderLog { return @""; }
- (NSString *)fragmentShaderLog { return @""; }
- (NSString *)programLog { return @""; }

@end

static CCShaderCache *sharedShaderCache_ = nil;

@implementation CCShaderCache

+ (CCShaderCache *)sharedShaderCache
{
	if (!sharedShaderCache_) sharedShaderCache_ = [[self alloc] init];
	return sharedShaderCache_;
}

+ (void)purgeSharedShaderCache
{
	[sharedShaderCache_ release];
	sharedShaderCache_ = nil;
}

- (id)init
{
	if ((self = [super init]))
		_programs = [[NSMutableDictionary alloc] initWithCapacity:10];
	return self;
}

- (void)dealloc
{
	[_programs release];
	[super dealloc];
}

- (void)loadDefaultShaders {}

/* Every key yields one shared inert program. */
- (CCGLProgram *)programForKey:(NSString *)key
{
	CCGLProgram *p = [_programs objectForKey:key];
	if (!p) {
		p = [[CCGLProgram alloc] initWithVertexShaderByteArray:"" fragmentShaderByteArray:""];
		[_programs setObject:p forKey:key];
		[p release];
	}
	return p;
}

- (void)addProgram:(CCGLProgram *)program forKey:(NSString *)key { [_programs setObject:program forKey:key]; }

@end

/* ---- drawing primitives (only reachable from debug drawing) ----------- */

void ccDrawInit(void) {}
void ccDrawFree(void) {}
void ccDrawPoly(const CGPoint *vertices, NSUInteger numOfVertices, BOOL closePolygon) { (void)vertices; (void)numOfVertices; (void)closePolygon; }

/* ---- CCGLView ---------------------------------------------------------- */

@implementation CCGLView

@synthesize surfaceSize = _size;
@synthesize pixelFormat = _pixelformat, depthFormat = _depthFormat;
@synthesize touchDelegate = _touchDelegate;
@synthesize context = _context;
@synthesize multiSampling = _multisampling;

+ (Class)layerClass { return [CAEAGLLayer class]; }

+ (id)viewWithFrame:(CGRect)frame { return [[[self alloc] initWithFrame:frame] autorelease]; }
+ (id)viewWithFrame:(CGRect)frame pixelFormat:(NSString *)format { return [[[self alloc] initWithFrame:frame pixelFormat:format] autorelease]; }

+ (id)viewWithFrame:(CGRect)frame pixelFormat:(NSString *)format depthFormat:(GLuint)depth
{
	return [[[self alloc] initWithFrame:frame pixelFormat:format depthFormat:depth preserveBackbuffer:NO sharegroup:nil multiSampling:NO numberOfSamples:0] autorelease];
}

+ (id)viewWithFrame:(CGRect)frame pixelFormat:(NSString *)format depthFormat:(GLuint)depth preserveBackbuffer:(BOOL)retained sharegroup:(EAGLSharegroup *)sharegroup multiSampling:(BOOL)multisampling numberOfSamples:(unsigned int)samples
{
	return [[[self alloc] initWithFrame:frame pixelFormat:format depthFormat:depth preserveBackbuffer:retained sharegroup:sharegroup multiSampling:multisampling numberOfSamples:samples] autorelease];
}

- (id)initWithFrame:(CGRect)frame
{
	return [self initWithFrame:frame pixelFormat:kEAGLColorFormatRGB565 depthFormat:0 preserveBackbuffer:NO sharegroup:nil multiSampling:NO numberOfSamples:0];
}

- (id)initWithFrame:(CGRect)frame pixelFormat:(NSString *)format
{
	return [self initWithFrame:frame pixelFormat:format depthFormat:0 preserveBackbuffer:NO sharegroup:nil multiSampling:NO numberOfSamples:0];
}

- (id)initWithFrame:(CGRect)frame pixelFormat:(NSString *)format depthFormat:(GLuint)depth preserveBackbuffer:(BOOL)retained sharegroup:(EAGLSharegroup *)sharegroup multiSampling:(BOOL)sampling numberOfSamples:(unsigned int)nSamples
{
	(void)sharegroup;
	if ((self = [super initWithFrame:frame])) {
		_pixelformat = format;
		_depthFormat = depth;
		_multisampling = sampling;
		_requestedSamples = nSamples;
		_preserveBackbuffer = retained;
		_size = frame.size;
		_context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
	}
	return self;
}

- (void)dealloc
{
	[_context release];
	[super dealloc];
}

- (void)swapBuffers {}
- (void)lockOpenGLContext {}
- (void)unlockOpenGLContext {}
- (CGPoint)convertPointFromViewToSurface:(CGPoint)point { return point; }
- (CGRect)convertRectFromViewToSurface:(CGRect)rect { return rect; }

- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event
{
	if (_touchDelegate) [_touchDelegate touchesBegan:touches withEvent:event];
}

- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event
{
	if (_touchDelegate) [_touchDelegate touchesMoved:touches withEvent:event];
}

- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event
{
	if (_touchDelegate) [_touchDelegate touchesEnded:touches withEvent:event];
}

- (void)touchesCancelled:(NSSet *)touches withEvent:(UIEvent *)event
{
	if (_touchDelegate) [_touchDelegate touchesCancelled:touches withEvent:event];
}

@end

/* ---- classes that are referenced but never instantiated by the game --- */

#import "CCRenderTexture.h"
@implementation CCRenderTexture
@end

@interface UIImage : NSObject
@end
@implementation UIImage
@end
