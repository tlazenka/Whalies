#ifndef REF_EAGL_H
#define REF_EAGL_H
#import <Foundation/Foundation.h>
typedef enum { kEAGLRenderingAPIOpenGLES1 = 1, kEAGLRenderingAPIOpenGLES2 = 2 } EAGLRenderingAPI;
extern NSString * const kEAGLColorFormatRGB565;
extern NSString * const kEAGLColorFormatRGBA8;
extern NSString * const kEAGLDrawablePropertyRetainedBacking;
extern NSString * const kEAGLDrawablePropertyColorFormat;
@interface EAGLSharegroup : NSObject
@end
@interface EAGLContext : NSObject
- (id)initWithAPI:(EAGLRenderingAPI)api;
- (id)initWithAPI:(EAGLRenderingAPI)api sharegroup:(EAGLSharegroup *)sharegroup;
+ (BOOL)setCurrentContext:(EAGLContext *)context;
+ (EAGLContext *)currentContext;
- (EAGLSharegroup *)sharegroup;
- (BOOL)presentRenderbuffer:(NSUInteger)target;
@end
#endif
