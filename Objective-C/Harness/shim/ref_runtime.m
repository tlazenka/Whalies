/*
 * Reference harness: root class, reference counting, autorelease pools.
 *
 * Objects are reference counted exactly like under manual retain/release on
 * iOS, so that -dealloc side effects in the original sources (stopping
 * sounds, purging caches, unscheduling) happen at the same points.  Freed
 * objects are turned into zombies instead of being returned to the heap:
 * any later message to one aborts with a diagnostic, and no address is ever
 * reused (cocos2d keys several tables by object address).
 */
#import <Foundation/Foundation.h>
#include <execinfo.h>
#include <unistd.h>

typedef struct {
	long extra_retains;       /* retainCount - 1 */
	unsigned long magic;
} ref_hdr;

#define REF_MAGIC 0x5245464f424a4543UL
#define REF_ZOMBIE 0x5a4f4d4249452121UL

unsigned long _ref_dealloc_count = 0;
static unsigned long ref_alloc_count = 0;

static inline ref_hdr *HDR(id obj) { return ((ref_hdr *)obj) - 1; }

static void ref_backtrace(void)
{
	void *frames[48];
	int n = backtrace(frames, 48);
	backtrace_symbols_fd(frames, n, STDERR_FILENO);
}

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));
void _ref_fatal(const char *fmt, ...)
{
	va_list ap;
	fflush(stdout);
	fprintf(stderr, "\n*** reference harness fatal: ");
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fprintf(stderr, "\n");
	ref_backtrace();
	abort();
}

/* ---- zombies and unrecognised selectors ------------------------------- */

@interface _RefZombie {
	Class isa;
}
@end
@implementation _RefZombie
+ (void)initialize {}
@end

static id ref_unrecognized(id self, SEL _cmd, ...)
{
	Class cls = object_getClass(self);
	if (cls == objc_getClass("_RefZombie"))
		_ref_fatal("message '%s' sent to deallocated object %p", sel_getName(_cmd), self);
	_ref_fatal("unrecognized selector %c[%s %s] (object %p)",
	           class_isMetaClass(cls) ? '+' : '-', class_getName(cls), sel_getName(_cmd), self);
}

static IMP ref_forward2(id receiver, SEL sel)
{
	(void)receiver; (void)sel;
	return (IMP)ref_unrecognized;
}

__attribute__((constructor)) static void ref_install_hooks(void)
{
	__objc_msg_forward2 = ref_forward2;
}

/* ---- NSObject --------------------------------------------------------- */

@implementation NSObject

+ (void)initialize {}
+ (void)load {}

+ (id)alloc
{
	size_t size = class_getInstanceSize(self);
	ref_hdr *h = calloc(1, sizeof(ref_hdr) + size);
	if (!h) _ref_fatal("out of memory");
	h->magic = REF_MAGIC;
	id obj = (id)(h + 1);
	object_setClass(obj, self);
	ref_alloc_count++;
	return obj;
}

+ (id)allocWithZone:(NSZone *)zone { (void)zone; return [self alloc]; }
+ (id)new { return [[self alloc] init]; }
- (id)init { return self; }

- (void)dealloc
{
	ref_hdr *h = HDR(self);
	if (h->magic != REF_MAGIC)
		_ref_fatal("-dealloc of a non-heap or already freed object %p", self);
	h->magic = REF_ZOMBIE;
	_ref_dealloc_count++;
	object_setClass(self, objc_getClass("_RefZombie"));
}

- (id)retain
{
	ref_hdr *h = HDR(self);
	if (h->magic != REF_MAGIC) _ref_fatal("-retain on invalid object %p", self);
	h->extra_retains++;
	return self;
}

- (oneway void)release
{
	ref_hdr *h = HDR(self);
	if (h->magic != REF_MAGIC) _ref_fatal("-release on invalid object %p", self);
	if (h->extra_retains == 0)
		[self dealloc];
	else
		h->extra_retains--;
}

- (id)autorelease
{
	[NSAutoreleasePool addObject:self];
	return self;
}

- (NSUInteger)retainCount { return (NSUInteger)HDR(self)->extra_retains + 1; }

- (id)copy { return [(id<NSCopying>)self copyWithZone:NULL]; }
- (id)mutableCopy { return [(id<NSMutableCopying>)self mutableCopyWithZone:NULL]; }

+ (Class)class { return self; }
- (Class)class { return object_getClass(self); }
+ (Class)superclass { return class_getSuperclass(self); }
- (Class)superclass { return class_getSuperclass(object_getClass(self)); }
- (id)self { return self; }

- (BOOL)isEqual:(id)object { return self == object; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self >> 4; }

+ (BOOL)isSubclassOfClass:(Class)aClass
{
	for (Class c = self; c; c = class_getSuperclass(c))
		if (c == aClass) return YES;
	return NO;
}

- (BOOL)isKindOfClass:(Class)aClass
{
	for (Class c = object_getClass(self); c; c = class_getSuperclass(c))
		if (c == aClass) return YES;
	return NO;
}

/* +isKindOfClass: on a class object, as [SomeClass isKindOfClass:...] */
+ (BOOL)isKindOfClass:(Class)aClass
{
	for (Class c = object_getClass(self); c; c = class_getSuperclass(c))
		if (c == aClass) return YES;
	return NO;
}

- (BOOL)isMemberOfClass:(Class)aClass { return object_getClass(self) == aClass; }

+ (BOOL)conformsToProtocol:(Protocol *)protocol
{
	for (Class c = self; c; c = class_getSuperclass(c))
		if (class_conformsToProtocol(c, protocol)) return YES;
	return NO;
}

- (BOOL)conformsToProtocol:(Protocol *)aProtocol
{
	return [object_getClass(self) conformsToProtocol:aProtocol];
}

+ (BOOL)instancesRespondToSelector:(SEL)aSelector
{
	return aSelector && class_respondsToSelector(self, aSelector);
}

- (BOOL)respondsToSelector:(SEL)aSelector
{
	return aSelector && class_respondsToSelector(object_getClass(self), aSelector);
}

+ (BOOL)respondsToSelector:(SEL)aSelector
{
	return aSelector && class_respondsToSelector(object_getClass(self), aSelector);
}

+ (IMP)instanceMethodForSelector:(SEL)aSelector
{
	return class_getMethodImplementation(self, aSelector);
}

- (IMP)methodForSelector:(SEL)aSelector
{
	return class_getMethodImplementation(object_getClass(self), aSelector);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	if (![self respondsToSelector:aSelector]) return nil;
	return [[[NSMethodSignature alloc] init] autorelease];
}

- (id)performSelector:(SEL)aSelector
{
	IMP imp = [self methodForSelector:aSelector];
	return ((id (*)(id, SEL))imp)(self, aSelector);
}

- (id)performSelector:(SEL)aSelector withObject:(id)object
{
	IMP imp = [self methodForSelector:aSelector];
	return ((id (*)(id, SEL, id))imp)(self, aSelector, object);
}

- (id)performSelector:(SEL)aSelector withObject:(id)object1 withObject:(id)object2
{
	IMP imp = [self methodForSelector:aSelector];
	return ((id (*)(id, SEL, id, id))imp)(self, aSelector, object1, object2);
}

- (void)performSelector:(SEL)aSelector onThread:(NSThread *)thr withObject:(id)arg waitUntilDone:(BOOL)wait
{
	/* Single threaded harness: always the calling thread, always synchronous. */
	(void)thr; (void)wait;
	[self performSelector:aSelector withObject:arg];
}

- (void)performSelectorOnMainThread:(SEL)aSelector withObject:(id)arg waitUntilDone:(BOOL)wait
{
	(void)wait;
	[self performSelector:aSelector withObject:arg];
}

- (void)performSelector:(SEL)aSelector withObject:(id)anArgument afterDelay:(NSTimeInterval)delay
{
	(void)anArgument; (void)delay;
	_ref_fatal("performSelector:%s afterDelay: is not supported by the harness", sel_getName(aSelector));
}

+ (NSString *)description { return NSStringFromClass(self); }

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%s: %p>", class_getName(object_getClass(self)), self];
}

- (void)doesNotRecognizeSelector:(SEL)aSelector
{
	_ref_fatal("doesNotRecognizeSelector: %s", sel_getName(aSelector));
}

- (id)valueForKey:(NSString *)key
{
	SEL sel = sel_registerName([key UTF8String]);
	if ([self respondsToSelector:sel])
		return [self performSelector:sel];
	_ref_fatal("valueForKey:%s unsupported on %s", [key UTF8String], class_getName(object_getClass(self)));
}

- (void)setValue:(id)value forKey:(NSString *)key
{
	(void)value;
	_ref_fatal("setValue:forKey:%s unsupported on %s", [key UTF8String], class_getName(object_getClass(self)));
}

- (void)willChangeValueForKey:(NSString *)key { (void)key; }
- (void)didChangeValueForKey:(NSString *)key { (void)key; }

@end

NSString *NSStringFromClass(Class aClass)
{
	return aClass ? [NSString stringWithUTF8String:class_getName(aClass)] : nil;
}

Class NSClassFromString(NSString *aClassName)
{
	return aClassName ? objc_lookUpClass([aClassName UTF8String]) : Nil;
}

NSString *NSStringFromSelector(SEL aSelector)
{
	return aSelector ? [NSString stringWithUTF8String:sel_getName(aSelector)] : nil;
}

SEL NSSelectorFromString(NSString *aSelectorName)
{
	return aSelectorName ? sel_registerName([aSelectorName UTF8String]) : NULL;
}

/* ---- NSAutoreleasePool ------------------------------------------------ */

static NSAutoreleasePool *ref_top_pool = nil;

@implementation NSAutoreleasePool

- (id)init
{
	if ((self = [super init])) {
		_parent = ref_top_pool;
		ref_top_pool = self;
	}
	return self;
}

+ (void)addObject:(id)anObject
{
	if (!ref_top_pool)
		_ref_fatal("autorelease with no pool in place (object %p of class %s)",
		           anObject, class_getName(object_getClass(anObject)));
	[ref_top_pool addObject:anObject];
}

- (void)addObject:(id)anObject
{
	if (_count == _cap) {
		_cap = _cap ? _cap * 2 : 256;
		_objs = realloc(_objs, _cap * sizeof(id));
	}
	_objs[_count++] = anObject;
}

- (void)ref_pop
{
	/* Pools above this one on the stack go first, as with the real thing. */
	while (ref_top_pool != self) {
		if (!ref_top_pool) _ref_fatal("autorelease pool stack corrupted");
		[ref_top_pool release];
	}
	/* Newest first, as the Objective-C runtime pops its pool pages.  Objects
	 * released here may autorelease more objects into this pool. */
	while (_count > 0) {
		id obj = _objs[--_count];
		[obj release];
	}
	free(_objs);
	_objs = NULL; _cap = 0;
	ref_top_pool = _parent;
}

- (void)drain { [self release]; }
- (id)retain { _ref_fatal("NSAutoreleasePool cannot be retained"); }
- (id)autorelease { _ref_fatal("NSAutoreleasePool cannot be autoreleased"); }

- (oneway void)release
{
	[self ref_pop];
	[self dealloc];
}

@end
