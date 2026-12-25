/*
 * Minimal Foundation stand-in for the headless reference harness.
 *
 * This is NOT Apple's Foundation.  It implements just enough of the API for
 * the original Whaley sources and the bundled cocos2d-iphone 2.2 to compile
 * and run unmodified on Linux (clang + the GCC Objective-C runtime), using
 * the 64-bit iOS data model: NSInteger is 64-bit, CGFloat is double and BOOL
 * is a real C bool.
 */
#ifndef REF_FOUNDATION_H
#define REF_FOUNDATION_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <float.h>
#include <math.h>
#include <sys/types.h>

#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- 64-bit iOS data model ------------------------------------------- */

/* On arm64 iOS, BOOL is the C99 bool (so (BOOL)2 == 1).  The GCC runtime's
 * headers typedef it to unsigned char; everything compiled after this point
 * sees the iOS definition instead. */
#undef BOOL
#undef YES
#undef NO
#define BOOL bool
#define YES ((BOOL)1)
#define NO  ((BOOL)0)

typedef long NSInteger;
typedef unsigned long NSUInteger;
#define NSIntegerMax LONG_MAX
#define NSIntegerMin LONG_MIN
#define NSUIntegerMax ULONG_MAX
typedef double NSTimeInterval;
typedef unsigned short unichar;
typedef struct _NSZone NSZone;

#ifndef MIN
#define MIN(A,B) ({ __typeof__(A) __a = (A); __typeof__(B) __b = (B); __a < __b ? __a : __b; })
#endif
#ifndef MAX
#define MAX(A,B) ({ __typeof__(A) __a = (A); __typeof__(B) __b = (B); __a < __b ? __b : __a; })
#endif
#ifndef ABS
#define ABS(A) ({ __typeof__(A) __a = (A); __a < 0 ? -__a : __a; })
#endif

enum { NSNotFound = NSIntegerMax };

typedef enum { NSOrderedAscending = -1L, NSOrderedSame, NSOrderedDescending } NSComparisonResult;

typedef struct _NSRange { NSUInteger location; NSUInteger length; } NSRange;
static inline NSRange NSMakeRange(NSUInteger loc, NSUInteger len) { NSRange r = { loc, len }; return r; }

enum {
	NSASCIIStringEncoding = 1,
	NSUTF8StringEncoding = 4
};
typedef NSUInteger NSStringEncoding;

enum { NSCaseInsensitiveSearch = 1, NSLiteralSearch = 2, NSBackwardsSearch = 4 };
typedef NSUInteger NSStringCompareOptions;

enum { NSDocumentDirectory = 9, NSCachesDirectory = 13 };
enum { NSUserDomainMask = 1 };

#define NS_INLINE static inline
#define NS_REQUIRES_NIL_TERMINATION
#define NS_DESIGNATED_INITIALIZER
#define NS_RETURNS_RETAINED
#ifndef DEPRECATED_ATTRIBUTE
#define DEPRECATED_ATTRIBUTE
#endif
#ifndef UNAVAILABLE_ATTRIBUTE
#define UNAVAILABLE_ATTRIBUTE
#endif
#define NS_AVAILABLE(a,b)
#define NS_AVAILABLE_IOS(a)
#define NS_DEPRECATED_IOS(a,b)
#define NS_CLASS_AVAILABLE(a,b)
#define FOUNDATION_EXPORT extern
#define FOUNDATION_EXTERN extern
#define OBJC_EXPORT extern
#define oneway

@class NSString, NSArray, NSMutableArray, NSDictionary, NSMutableDictionary, NSData, NSEnumerator,
       NSCoder, NSError, NSSet, NSMutableSet, NSNumber, NSURL, NSBundle, NSThread, NSMethodSignature,
       NSException, NSDate, NSCharacterSet, NSMutableString;

/* ---- logging and assertions ------------------------------------------ */

void NSLog(NSString *format, ...);
void NSLogv(NSString *format, va_list args);
void _ref_assert_fail(const char *file, int line, const char *func, NSString *format, ...) __attribute__((noreturn));

#ifdef NS_BLOCK_ASSERTIONS
#define NSAssert(cond, desc, ...) do {} while (0)
#define NSCAssert(cond, desc, ...) do {} while (0)
#define NSParameterAssert(cond) do {} while (0)
#else
#define NSAssert(cond, desc, ...) do { if (!(cond)) _ref_assert_fail(__FILE__, __LINE__, __func__, (desc), ##__VA_ARGS__); } while (0)
#define NSCAssert(cond, desc, ...) do { if (!(cond)) _ref_assert_fail(__FILE__, __LINE__, __func__, (desc), ##__VA_ARGS__); } while (0)
#define NSParameterAssert(cond) do { if (!(cond)) _ref_assert_fail(__FILE__, __LINE__, __func__, @"Invalid parameter not satisfying: %s", #cond); } while (0)
#endif
#define NSAssert1 NSAssert
#define NSAssert2 NSAssert
#define NSAssert3 NSAssert
#define NSCAssert1 NSCAssert
#define NSCAssert2 NSCAssert

/* ---- protocols ------------------------------------------------------- */

@protocol NSObject
- (BOOL)isEqual:(id)object;
- (NSUInteger)hash;
- (Class)class;
- (Class)superclass;
- (id)self;
- (id)performSelector:(SEL)aSelector;
- (id)performSelector:(SEL)aSelector withObject:(id)object;
- (id)performSelector:(SEL)aSelector withObject:(id)object1 withObject:(id)object2;
- (BOOL)isKindOfClass:(Class)aClass;
- (BOOL)isMemberOfClass:(Class)aClass;
- (BOOL)conformsToProtocol:(Protocol *)aProtocol;
- (BOOL)respondsToSelector:(SEL)aSelector;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (NSUInteger)retainCount;
- (NSString *)description;
@end

@protocol NSCopying
- (id)copyWithZone:(NSZone *)zone;
@end

@protocol NSMutableCopying
- (id)mutableCopyWithZone:(NSZone *)zone;
@end

@protocol NSCoding
- (void)encodeWithCoder:(NSCoder *)aCoder;
- (id)initWithCoder:(NSCoder *)aDecoder;
@end

typedef struct {
	unsigned long state;
	id *itemsPtr;
	unsigned long *mutationsPtr;
	unsigned long extra[5];
} NSFastEnumerationState;

@protocol NSFastEnumeration
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)stackbuf count:(NSUInteger)len;
@end

/* ---- NSObject -------------------------------------------------------- */

@interface NSObject <NSObject> {
	Class isa;
}
+ (void)initialize;
+ (void)load;
+ (id)alloc;
+ (id)allocWithZone:(NSZone *)zone;
+ (id)new;
- (id)init;
- (void)dealloc;
- (id)copy;
- (id)mutableCopy;
+ (Class)class;
+ (Class)superclass;
+ (BOOL)isSubclassOfClass:(Class)aClass;
+ (BOOL)instancesRespondToSelector:(SEL)aSelector;
+ (BOOL)conformsToProtocol:(Protocol *)protocol;
+ (IMP)instanceMethodForSelector:(SEL)aSelector;
- (IMP)methodForSelector:(SEL)aSelector;
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector;
+ (NSString *)description;
- (void)doesNotRecognizeSelector:(SEL)aSelector;
- (void)performSelector:(SEL)aSelector onThread:(NSThread *)thr withObject:(id)arg waitUntilDone:(BOOL)wait;
- (void)performSelector:(SEL)aSelector withObject:(id)anArgument afterDelay:(NSTimeInterval)delay;
- (void)performSelectorOnMainThread:(SEL)aSelector withObject:(id)arg waitUntilDone:(BOOL)wait;
/* KVC / KVO (only what the sources touch) */
- (id)valueForKey:(NSString *)key;
- (void)setValue:(id)value forKey:(NSString *)key;
- (void)willChangeValueForKey:(NSString *)key;
- (void)didChangeValueForKey:(NSString *)key;
@end

NSString *NSStringFromClass(Class aClass);
Class NSClassFromString(NSString *aClassName);
NSString *NSStringFromSelector(SEL aSelector);
SEL NSSelectorFromString(NSString *aSelectorName);

/* Total number of objects that reached -dealloc (harness statistic). */
extern unsigned long _ref_dealloc_count;

/* ---- NSAutoreleasePool ----------------------------------------------- */

@interface NSAutoreleasePool : NSObject {
	id *_objs;
	NSUInteger _count, _cap;
	NSAutoreleasePool *_parent;
}
+ (void)addObject:(id)anObject;
- (void)addObject:(id)anObject;
- (void)drain;
@end

/* ---- NSString -------------------------------------------------------- */

@interface NSString : NSObject <NSCopying, NSMutableCopying>
+ (id)string;
+ (id)stringWithString:(NSString *)string;
+ (id)stringWithFormat:(NSString *)format, ...;
+ (id)stringWithUTF8String:(const char *)cString;
+ (id)stringWithCString:(const char *)cString encoding:(NSStringEncoding)enc;
+ (id)stringWithCharacters:(const unichar *)chars length:(NSUInteger)length;
+ (id)stringWithContentsOfFile:(NSString *)path encoding:(NSStringEncoding)enc error:(NSError **)error;
- (id)initWithString:(NSString *)aString;
- (id)initWithFormat:(NSString *)format, ...;
- (id)initWithFormat:(NSString *)format arguments:(va_list)argList;
- (id)initWithUTF8String:(const char *)cString;
- (id)initWithCString:(const char *)cString encoding:(NSStringEncoding)enc;
- (id)initWithBytes:(const void *)bytes length:(NSUInteger)len encoding:(NSStringEncoding)encoding;
- (id)initWithData:(NSData *)data encoding:(NSStringEncoding)encoding;
- (id)initWithContentsOfFile:(NSString *)path encoding:(NSStringEncoding)enc error:(NSError **)error;
- (NSUInteger)length;
- (unichar)characterAtIndex:(NSUInteger)index;
- (const char *)UTF8String;
- (const char *)cStringUsingEncoding:(NSStringEncoding)encoding;
- (BOOL)isEqualToString:(NSString *)aString;
- (NSComparisonResult)compare:(NSString *)string;
- (NSComparisonResult)compare:(NSString *)string options:(NSStringCompareOptions)mask;
- (NSComparisonResult)caseInsensitiveCompare:(NSString *)string;
- (BOOL)hasPrefix:(NSString *)aString;
- (BOOL)hasSuffix:(NSString *)aString;
- (NSRange)rangeOfString:(NSString *)aString;
- (NSRange)rangeOfString:(NSString *)aString options:(NSStringCompareOptions)mask;
- (NSString *)substringFromIndex:(NSUInteger)from;
- (NSString *)substringToIndex:(NSUInteger)to;
- (NSString *)substringWithRange:(NSRange)range;
- (NSString *)stringByAppendingString:(NSString *)aString;
- (NSString *)stringByAppendingFormat:(NSString *)format, ...;
- (NSString *)stringByAppendingPathComponent:(NSString *)str;
- (NSString *)stringByAppendingPathExtension:(NSString *)str;
- (NSString *)stringByDeletingLastPathComponent;
- (NSString *)stringByDeletingPathExtension;
- (NSString *)stringByReplacingOccurrencesOfString:(NSString *)target withString:(NSString *)replacement;
- (NSString *)stringByPaddingToLength:(NSUInteger)newLength withString:(NSString *)padString startingAtIndex:(NSUInteger)padIndex;
- (NSString *)stringByTrimmingCharactersInSet:(NSCharacterSet *)set;
- (NSString *)stringByStandardizingPath;
- (NSString *)lastPathComponent;
- (NSString *)pathExtension;
- (NSArray *)pathComponents;
- (BOOL)isAbsolutePath;
- (NSArray *)componentsSeparatedByString:(NSString *)separator;
- (NSArray *)componentsSeparatedByCharactersInSet:(NSCharacterSet *)separator;
- (NSString *)lowercaseString;
- (NSString *)uppercaseString;
- (int)intValue;
- (NSInteger)integerValue;
- (long long)longLongValue;
- (float)floatValue;
- (double)doubleValue;
- (BOOL)boolValue;
- (NSData *)dataUsingEncoding:(NSStringEncoding)encoding;
- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)useAuxiliaryFile encoding:(NSStringEncoding)enc error:(NSError **)error;
@end

/* Layout fixed by the compiler (-fconstant-string-class=NSConstantString). */
@interface NSConstantString : NSString {
	char *c_string;
	unsigned int len;
}
@end

@interface NSMutableString : NSString {
	char *_buf;
	NSUInteger _len, _cap;
}
+ (id)stringWithCapacity:(NSUInteger)capacity;
- (id)initWithCapacity:(NSUInteger)capacity;
- (void)appendString:(NSString *)aString;
- (void)appendFormat:(NSString *)format, ...;
- (void)setString:(NSString *)aString;
- (void)deleteCharactersInRange:(NSRange)range;
- (void)insertString:(NSString *)aString atIndex:(NSUInteger)loc;
- (NSUInteger)replaceOccurrencesOfString:(NSString *)target withString:(NSString *)replacement options:(NSStringCompareOptions)options range:(NSRange)searchRange;
@end

@interface NSCharacterSet : NSObject {
	unsigned char _bits[256];
}
+ (id)whitespaceCharacterSet;
+ (id)whitespaceAndNewlineCharacterSet;
+ (id)newlineCharacterSet;
+ (id)characterSetWithCharactersInString:(NSString *)aString;
- (BOOL)characterIsMember:(unichar)aCharacter;
@end

/* ---- NSValue / NSNumber / NSNull ------------------------------------- */

@interface NSValue : NSObject <NSCopying>
@end

@interface NSNumber : NSValue {
@public
	char _kind;        /* 'i' integer, 'd' double, 'f' float, 'B' bool */
	long long _i;
	double _d;
}
+ (NSNumber *)numberWithInt:(int)value;
+ (NSNumber *)numberWithUnsignedInt:(unsigned int)value;
+ (NSNumber *)numberWithInteger:(NSInteger)value;
+ (NSNumber *)numberWithUnsignedInteger:(NSUInteger)value;
+ (NSNumber *)numberWithLong:(long)value;
+ (NSNumber *)numberWithLongLong:(long long)value;
+ (NSNumber *)numberWithFloat:(float)value;
+ (NSNumber *)numberWithDouble:(double)value;
+ (NSNumber *)numberWithBool:(BOOL)value;
+ (NSNumber *)numberWithChar:(char)value;
+ (NSNumber *)numberWithUnsignedChar:(unsigned char)value;
- (int)intValue;
- (unsigned int)unsignedIntValue;
- (NSInteger)integerValue;
- (NSUInteger)unsignedIntegerValue;
- (long)longValue;
- (long long)longLongValue;
- (float)floatValue;
- (double)doubleValue;
- (BOOL)boolValue;
- (char)charValue;
- (unsigned char)unsignedCharValue;
- (NSString *)stringValue;
- (NSComparisonResult)compare:(NSNumber *)otherNumber;
- (BOOL)isEqualToNumber:(NSNumber *)number;
@end

@interface NSNull : NSObject <NSCopying, NSCoding>
+ (NSNull *)null;
@end

/* ---- NSData ---------------------------------------------------------- */

@interface NSData : NSObject <NSCopying> {
	unsigned char *_bytes;
	NSUInteger _length;
}
+ (id)data;
+ (id)dataWithBytes:(const void *)bytes length:(NSUInteger)length;
+ (id)dataWithContentsOfFile:(NSString *)path;
+ (id)dataWithContentsOfURL:(NSURL *)url;
- (id)initWithBytes:(const void *)bytes length:(NSUInteger)length;
- (id)initWithContentsOfFile:(NSString *)path;
- (NSUInteger)length;
- (const void *)bytes;
- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)useAuxiliaryFile;
@end

/* ---- NSEnumerator ---------------------------------------------------- */

@interface NSEnumerator : NSObject <NSFastEnumeration> {
	NSArray *_items;
	NSUInteger _pos;
}
- (id)nextObject;
- (NSArray *)allObjects;
@end

/* ---- NSArray --------------------------------------------------------- */

@interface NSArray : NSObject <NSCopying, NSMutableCopying, NSFastEnumeration, NSCoding> {
	id *_items;
	NSUInteger _count, _cap;
	unsigned long _mutations;
}
+ (id)array;
+ (id)arrayWithObject:(id)anObject;
+ (id)arrayWithObjects:(id)firstObj, ... NS_REQUIRES_NIL_TERMINATION;
+ (id)arrayWithObjects:(const id *)objects count:(NSUInteger)cnt;
+ (id)arrayWithArray:(NSArray *)array;
+ (id)arrayWithCapacity:(NSUInteger)numItems;
+ (id)arrayWithContentsOfFile:(NSString *)path;
- (id)initWithObjects:(id)firstObj, ... NS_REQUIRES_NIL_TERMINATION;
- (id)initWithArray:(NSArray *)array;
- (id)initWithCapacity:(NSUInteger)numItems;
- (NSUInteger)count;
- (id)objectAtIndex:(NSUInteger)index;
- (id)lastObject;
- (id)firstObject;
- (BOOL)containsObject:(id)anObject;
- (NSUInteger)indexOfObject:(id)anObject;
- (NSUInteger)indexOfObjectIdenticalTo:(id)anObject;
- (NSEnumerator *)objectEnumerator;
- (NSEnumerator *)reverseObjectEnumerator;
- (void)makeObjectsPerformSelector:(SEL)aSelector;
- (void)makeObjectsPerformSelector:(SEL)aSelector withObject:(id)argument;
- (NSString *)componentsJoinedByString:(NSString *)separator;
- (NSArray *)sortedArrayUsingSelector:(SEL)comparator;
- (BOOL)isEqualToArray:(NSArray *)otherArray;
@end

@interface NSMutableArray : NSArray
- (void)addObject:(id)anObject;
- (void)addObjectsFromArray:(NSArray *)otherArray;
- (void)insertObject:(id)anObject atIndex:(NSUInteger)index;
- (void)removeLastObject;
- (void)removeObjectAtIndex:(NSUInteger)index;
- (void)removeObject:(id)anObject;
- (void)removeObjectIdenticalTo:(id)anObject;
- (void)removeObjectsInArray:(NSArray *)otherArray;
- (void)removeAllObjects;
- (void)replaceObjectAtIndex:(NSUInteger)index withObject:(id)anObject;
- (void)exchangeObjectAtIndex:(NSUInteger)idx1 withObjectAtIndex:(NSUInteger)idx2;
- (void)sortUsingSelector:(SEL)comparator;
- (void)sortUsingFunction:(NSInteger (*)(id, id, void *))compare context:(void *)context;
- (void)setArray:(NSArray *)otherArray;
@end

/* ---- NSDictionary ----------------------------------------------------
 * Enumeration order is insertion order.  (Apple's order is an
 * implementation detail of CoreFoundation that the sources do not define.) */

@interface NSDictionary : NSObject <NSCopying, NSMutableCopying, NSFastEnumeration, NSCoding> {
	id *_keys;
	id *_vals;
	NSUInteger _count, _cap;
	unsigned long _mutations;
}
+ (id)dictionary;
+ (id)dictionaryWithObject:(id)object forKey:(id)key;
+ (id)dictionaryWithObjectsAndKeys:(id)firstObject, ... NS_REQUIRES_NIL_TERMINATION;
+ (id)dictionaryWithDictionary:(NSDictionary *)dict;
+ (id)dictionaryWithCapacity:(NSUInteger)numItems;
+ (id)dictionaryWithContentsOfFile:(NSString *)path;
- (id)initWithObjectsAndKeys:(id)firstObject, ... NS_REQUIRES_NIL_TERMINATION;
- (id)initWithDictionary:(NSDictionary *)otherDictionary;
- (id)initWithCapacity:(NSUInteger)numItems;
- (id)initWithContentsOfFile:(NSString *)path;
- (NSUInteger)count;
- (id)objectForKey:(id)aKey;
- (NSArray *)allKeys;
- (NSArray *)allValues;
- (NSEnumerator *)keyEnumerator;
- (NSEnumerator *)objectEnumerator;
@end

@interface NSMutableDictionary : NSDictionary
- (void)setObject:(id)anObject forKey:(id)aKey;
- (void)removeObjectForKey:(id)aKey;
- (void)removeAllObjects;
- (void)removeObjectsForKeys:(NSArray *)keyArray;
- (void)addEntriesFromDictionary:(NSDictionary *)otherDictionary;
- (void)setDictionary:(NSDictionary *)otherDictionary;
@end

/* ---- NSSet (insertion ordered) --------------------------------------- */

@interface NSSet : NSObject <NSCopying, NSMutableCopying, NSFastEnumeration> {
	NSMutableArray *_arr;
}
+ (id)set;
+ (id)setWithObject:(id)object;
+ (id)setWithObjects:(id)firstObj, ... NS_REQUIRES_NIL_TERMINATION;
+ (id)setWithArray:(NSArray *)array;
+ (id)setWithSet:(NSSet *)set;
+ (id)setWithCapacity:(NSUInteger)numItems;
- (id)initWithCapacity:(NSUInteger)numItems;
- (id)initWithArray:(NSArray *)array;
- (NSUInteger)count;
- (id)member:(id)object;
- (BOOL)containsObject:(id)anObject;
- (id)anyObject;
- (NSArray *)allObjects;
- (NSEnumerator *)objectEnumerator;
@end

@interface NSMutableSet : NSSet
- (void)addObject:(id)object;
- (void)removeObject:(id)object;
- (void)removeAllObjects;
- (void)unionSet:(NSSet *)otherSet;
- (void)minusSet:(NSSet *)otherSet;
@end

/* ---- misc small classes ---------------------------------------------- */

@interface NSError : NSObject
- (NSString *)localizedDescription;
@end

@interface NSException : NSObject {
	NSString *_name, *_reason;
}
+ (void)raise:(NSString *)name format:(NSString *)format, ...;
+ (NSException *)exceptionWithName:(NSString *)name reason:(NSString *)reason userInfo:(NSDictionary *)userInfo;
- (NSString *)name;
- (NSString *)reason;
- (void)raise;
@end
extern NSString * const NSInternalInconsistencyException;
extern NSString * const NSInvalidArgumentException;
extern NSString * const NSRangeException;

@interface NSMethodSignature : NSObject
@end

@interface NSURL : NSObject {
	NSString *_path;
}
+ (id)fileURLWithPath:(NSString *)path;
- (id)initFileURLWithPath:(NSString *)path;
- (NSString *)path;
@end

@interface NSBundle : NSObject
+ (NSBundle *)mainBundle;
- (NSString *)bundlePath;
- (NSString *)resourcePath;
- (NSString *)pathForResource:(NSString *)name ofType:(NSString *)ext;
- (NSString *)pathForResource:(NSString *)name ofType:(NSString *)ext inDirectory:(NSString *)subpath;
- (NSDictionary *)infoDictionary;
- (id)objectForInfoDictionaryKey:(NSString *)key;
- (NSString *)bundleIdentifier;
@end

@interface NSFileManager : NSObject
+ (NSFileManager *)defaultManager;
- (BOOL)fileExistsAtPath:(NSString *)path;
- (BOOL)fileExistsAtPath:(NSString *)path isDirectory:(BOOL *)isDirectory;
- (BOOL)removeItemAtPath:(NSString *)path error:(NSError **)error;
@end

@interface NSThread : NSObject
+ (NSThread *)currentThread;
+ (NSThread *)mainThread;
+ (BOOL)isMainThread;
- (BOOL)isMainThread;
@end

extern NSString * const NSDefaultRunLoopMode;
extern NSString * const NSRunLoopCommonModes;

@interface NSRunLoop : NSObject
+ (NSRunLoop *)currentRunLoop;
+ (NSRunLoop *)mainRunLoop;
- (void)run;
@end

@interface NSNotification : NSObject
@end

@interface NSNotificationCenter : NSObject
+ (NSNotificationCenter *)defaultCenter;
- (void)addObserver:(id)observer selector:(SEL)aSelector name:(NSString *)aName object:(id)anObject;
- (void)removeObserver:(id)observer;
- (void)removeObserver:(id)observer name:(NSString *)aName object:(id)anObject;
- (void)postNotificationName:(NSString *)aName object:(id)anObject;
- (void)postNotificationName:(NSString *)aName object:(id)anObject userInfo:(NSDictionary *)aUserInfo;
@end

@interface NSUserDefaults : NSObject
+ (NSUserDefaults *)standardUserDefaults;
- (id)objectForKey:(NSString *)defaultName;
- (void)setObject:(id)value forKey:(NSString *)defaultName;
- (BOOL)synchronize;
@end

@interface NSDate : NSObject
+ (id)date;
- (NSTimeInterval)timeIntervalSince1970;
- (NSTimeInterval)timeIntervalSinceNow;
@end

NSArray *NSSearchPathForDirectoriesInDomains(NSUInteger directory, NSUInteger domainMask, BOOL expandTilde);
NSString *NSTemporaryDirectory(void);
NSString *NSHomeDirectory(void);

/* ---- XML parsing ----------------------------------------------------- */

@class NSXMLParser;
@protocol NSXMLParserDelegate <NSObject>
@optional
- (void)parser:(NSXMLParser *)parser didStartElement:(NSString *)elementName namespaceURI:(NSString *)namespaceURI qualifiedName:(NSString *)qName attributes:(NSDictionary *)attributeDict;
- (void)parser:(NSXMLParser *)parser didEndElement:(NSString *)elementName namespaceURI:(NSString *)namespaceURI qualifiedName:(NSString *)qName;
- (void)parser:(NSXMLParser *)parser foundCharacters:(NSString *)string;
- (void)parser:(NSXMLParser *)parser parseErrorOccurred:(NSError *)parseError;
@end

@interface NSXMLParser : NSObject {
	NSData *_data;
	id _delegate;
	NSError *_error;
}
- (id)initWithContentsOfURL:(NSURL *)url;
- (id)initWithData:(NSData *)data;
- (void)setDelegate:(id)delegate;
- (id)delegate;
- (void)setShouldProcessNamespaces:(BOOL)shouldProcessNamespaces;
- (void)setShouldReportNamespacePrefixes:(BOOL)shouldReportNamespacePrefixes;
- (void)setShouldResolveExternalEntities:(BOOL)shouldResolveExternalEntities;
- (BOOL)parse;
- (NSError *)parserError;
- (NSInteger)lineNumber;
@end

/* ---- keyed archiving -------------------------------------------------- */

@interface NSCoder : NSObject {
@public
	NSMutableDictionary *_values;   /* current object's keyed values */
}
- (void)encodeObject:(id)objv forKey:(NSString *)key;
- (void)encodeBool:(BOOL)boolv forKey:(NSString *)key;
- (void)encodeInt:(int)intv forKey:(NSString *)key;
- (void)encodeInteger:(NSInteger)intv forKey:(NSString *)key;
- (void)encodeFloat:(float)realv forKey:(NSString *)key;
- (void)encodeDouble:(double)realv forKey:(NSString *)key;
- (id)decodeObjectForKey:(NSString *)key;
- (BOOL)decodeBoolForKey:(NSString *)key;
- (int)decodeIntForKey:(NSString *)key;
- (NSInteger)decodeIntegerForKey:(NSString *)key;
- (float)decodeFloatForKey:(NSString *)key;
- (double)decodeDoubleForKey:(NSString *)key;
- (BOOL)containsValueForKey:(NSString *)key;
@end

@interface NSKeyedArchiver : NSCoder
+ (BOOL)archiveRootObject:(id)rootObject toFile:(NSString *)path;
@end

@interface NSKeyedUnarchiver : NSCoder
+ (id)unarchiveObjectWithFile:(NSString *)path;
@end

/* ---- libdispatch / CoreFoundation crumbs ------------------------------ */

typedef struct ref_dispatch_queue *dispatch_queue_t;
typedef long dispatch_once_t;
static inline void dispatch_once(dispatch_once_t *predicate, void (^block)(void))
{
	if (!*predicate) { *predicate = 1; block(); }
}
static inline void dispatch_sync(dispatch_queue_t queue, void (^block)(void)) { (void)queue; block(); }
typedef const struct __CFData *CFDataRef;
typedef const void *CFTypeRef;
typedef unsigned char Boolean;
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

/* CFByteOrder.h (the harness host is little endian, like every iOS device) */
static inline uint16_t CFSwapInt16(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }
static inline uint32_t CFSwapInt32(uint32_t v) { return __builtin_bswap32(v); }
static inline uint16_t CFSwapInt16BigToHost(uint16_t v) { return CFSwapInt16(v); }
static inline uint32_t CFSwapInt32BigToHost(uint32_t v) { return CFSwapInt32(v); }
static inline uint16_t CFSwapInt16LittleToHost(uint16_t v) { return v; }
static inline uint32_t CFSwapInt32LittleToHost(uint32_t v) { return v; }
static inline uint16_t CFSwapInt16HostToBig(uint16_t v) { return CFSwapInt16(v); }
static inline uint32_t CFSwapInt32HostToBig(uint32_t v) { return CFSwapInt32(v); }
static inline uint32_t CFSwapInt32HostToLittle(uint32_t v) { return v; }

/* ---- harness hooks ---------------------------------------------------- */

extern const char *ref_resources_dir;   /* where the app bundle's resources live */
extern const char *ref_documents_dir;   /* where the app keeps its save file */

#ifdef __cplusplus
}
#endif

#endif /* REF_FOUNDATION_H */
