/* Minimal QuartzCore stand-in: a display link the harness fires by hand. */
#ifndef REF_QUARTZCORE_H
#define REF_QUARTZCORE_H
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

typedef double CFTimeInterval;
CFTimeInterval CACurrentMediaTime(void);

@interface CALayer : NSObject
@end

@interface CAEAGLLayer : CALayer
@end

/* The harness owns the clock: it sets the timestamp and calls -fire once per
 * simulated vsync; the link honours the rate it is given like the real one. */
@interface CADisplayLink : NSObject {
	id _target;
	SEL _selector;
	NSInteger _frameInterval;
	NSInteger _countdown;
	CFTimeInterval _timestamp;
	BOOL _valid;
}
+ (CADisplayLink *)displayLinkWithTarget:(id)target selector:(SEL)sel;
- (void)addToRunLoop:(NSRunLoop *)runloop forMode:(NSString *)mode;
- (void)invalidate;
@property (nonatomic) NSInteger preferredFramesPerSecond;
- (CFTimeInterval)timestamp;
@property (nonatomic, readonly) CFTimeInterval duration;
@end

/* Harness side: deliver one vsync at time `t` to every live display link.
 * Returns how many links actually called their target. */
int ref_displaylink_vsync(CFTimeInterval t);
#endif
