/*
 * Reference harness: the rest of the Foundation stand-in -- bundle and file
 * access, XML and property-list reading, keyed archiving, and inert stubs
 * for threads, run loops and notifications.
 */
#import <Foundation/Foundation.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

/* Harness configuration (set by the driver before the game starts). */
const char *ref_resources_dir = "Assets";
const char *ref_documents_dir = "/tmp";

NSString * const NSDefaultRunLoopMode = @"NSDefaultRunLoopMode";
NSString * const NSRunLoopCommonModes = @"NSRunLoopCommonModes";
NSString * const NSInternalInconsistencyException = @"NSInternalInconsistencyException";
NSString * const NSInvalidArgumentException = @"NSInvalidArgumentException";
NSString * const NSRangeException = @"NSRangeException";

/* ---- small inert classes ---------------------------------------------- */

@implementation NSError
- (NSString *)localizedDescription { return @"error"; }
@end

@implementation NSMethodSignature
@end

@implementation NSException

+ (void)raise:(NSString *)name format:(NSString *)format, ...
{
	extern char *_ref_vformat(const char *f, va_list ap);
	va_list ap;
	va_start(ap, format);
	char *s = _ref_vformat([format UTF8String], ap);
	va_end(ap);
	_ref_fatal("uncaught exception '%s': %s", [name UTF8String], s);
}

+ (NSException *)exceptionWithName:(NSString *)name reason:(NSString *)reason userInfo:(NSDictionary *)userInfo
{
	(void)userInfo;
	NSException *e = [[[self alloc] init] autorelease];
	e->_name = [name copy];
	e->_reason = [reason copy];
	return e;
}

- (void)dealloc { [_name release]; [_reason release]; [super dealloc]; }
- (NSString *)name { return _name; }
- (NSString *)reason { return _reason; }
- (void)raise { _ref_fatal("uncaught exception '%s': %s", [_name UTF8String], [_reason UTF8String]); }

@end

@implementation NSURL
+ (id)fileURLWithPath:(NSString *)path { return [[[self alloc] initFileURLWithPath:path] autorelease]; }
- (id)initFileURLWithPath:(NSString *)path { _path = [path copy]; return self; }
- (void)dealloc { [_path release]; [super dealloc]; }
- (NSString *)path { return _path; }
- (NSString *)description { return _path; }
@end

@implementation NSBundle

static NSBundle *main_bundle = nil;

+ (NSBundle *)mainBundle
{
	if (!main_bundle) main_bundle = [[self alloc] init];
	return main_bundle;
}

- (NSString *)bundlePath { return [NSString stringWithUTF8String:ref_resources_dir]; }
- (NSString *)resourcePath { return [self bundlePath]; }
- (NSDictionary *)infoDictionary { return [NSDictionary dictionary]; }
- (id)objectForInfoDictionaryKey:(NSString *)key { (void)key; return nil; }
- (NSString *)bundleIdentifier { return @"com.fal4.Whaley"; }

- (NSString *)pathForResource:(NSString *)name ofType:(NSString *)ext { return [self pathForResource:name ofType:ext inDirectory:nil]; }

- (NSString *)pathForResource:(NSString *)name ofType:(NSString *)ext inDirectory:(NSString *)subpath
{
	if (!name || [name length] == 0) return nil;
	NSString *p = [self bundlePath];
	if (subpath && [subpath length]) p = [p stringByAppendingPathComponent:subpath];
	p = [p stringByAppendingPathComponent:name];
	if (ext && [ext length]) p = [p stringByAppendingPathExtension:ext];
	return access([p UTF8String], R_OK) == 0 ? p : nil;
}

@end

@implementation NSFileManager

static NSFileManager *default_manager = nil;

+ (NSFileManager *)defaultManager
{
	if (!default_manager) default_manager = [[self alloc] init];
	return default_manager;
}

- (BOOL)fileExistsAtPath:(NSString *)path { return path && access([path UTF8String], F_OK) == 0; }

- (BOOL)fileExistsAtPath:(NSString *)path isDirectory:(BOOL *)isDirectory
{
	struct stat st;
	if (!path || stat([path UTF8String], &st) != 0) return NO;
	if (isDirectory) *isDirectory = S_ISDIR(st.st_mode);
	return YES;
}

- (BOOL)removeItemAtPath:(NSString *)path error:(NSError **)error
{
	if (error) *error = nil;
	return unlink([path UTF8String]) == 0;
}

@end

@implementation NSThread

static NSThread *main_thread = nil;

+ (NSThread *)currentThread
{
	if (!main_thread) main_thread = [[self alloc] init];
	return main_thread;
}

+ (NSThread *)mainThread { return [self currentThread]; }
+ (BOOL)isMainThread { return YES; }
- (BOOL)isMainThread { return YES; }

@end

@implementation NSRunLoop

static NSRunLoop *run_loop = nil;

+ (NSRunLoop *)currentRunLoop
{
	if (!run_loop) run_loop = [[self alloc] init];
	return run_loop;
}

+ (NSRunLoop *)mainRunLoop { return [self currentRunLoop]; }
- (void)run {}

@end

@implementation NSNotification
@end

@implementation NSNotificationCenter

static NSNotificationCenter *default_center = nil;

+ (NSNotificationCenter *)defaultCenter
{
	if (!default_center) default_center = [[self alloc] init];
	return default_center;
}

/* Nothing in the game observes notifications; cocos2d only registers for
 * application life-cycle events that the harness never generates. */
- (void)addObserver:(id)observer selector:(SEL)aSelector name:(NSString *)aName object:(id)anObject { (void)observer; (void)aSelector; (void)aName; (void)anObject; }
- (void)removeObserver:(id)observer { (void)observer; }
- (void)removeObserver:(id)observer name:(NSString *)aName object:(id)anObject { (void)observer; (void)aName; (void)anObject; }
- (void)postNotificationName:(NSString *)aName object:(id)anObject { (void)aName; (void)anObject; }
- (void)postNotificationName:(NSString *)aName object:(id)anObject userInfo:(NSDictionary *)aUserInfo { (void)aName; (void)anObject; (void)aUserInfo; }

@end

@implementation NSUserDefaults

static NSUserDefaults *std_defaults = nil;

+ (NSUserDefaults *)standardUserDefaults
{
	if (!std_defaults) std_defaults = [[self alloc] init];
	return std_defaults;
}

- (id)objectForKey:(NSString *)defaultName { (void)defaultName; return nil; }
- (void)setObject:(id)value forKey:(NSString *)defaultName { (void)value; (void)defaultName; }
- (BOOL)synchronize { return YES; }

@end

@implementation NSDate
+ (id)date { return [[[self alloc] init] autorelease]; }
- (NSTimeInterval)timeIntervalSince1970 { return 0; }
- (NSTimeInterval)timeIntervalSinceNow { return 0; }
@end

NSArray *NSSearchPathForDirectoriesInDomains(NSUInteger directory, NSUInteger domainMask, BOOL expandTilde)
{
	(void)directory; (void)domainMask; (void)expandTilde;
	return [NSArray arrayWithObject:[NSString stringWithUTF8String:ref_documents_dir]];
}

NSString *NSTemporaryDirectory(void) { return [NSString stringWithUTF8String:ref_documents_dir]; }
NSString *NSHomeDirectory(void) { return [NSString stringWithUTF8String:ref_documents_dir]; }

/* ---- a small non-validating XML tokenizer ------------------------------ */

typedef struct {
	void *ctx;
	void (*start)(void *ctx, NSString *name, NSDictionary *attrs);
	void (*end)(void *ctx, NSString *name);
	void (*text)(void *ctx, NSString *chars);
} xml_handlers;

static NSString *xml_unescape(const char *p, size_t n)
{
	NSMutableString *s = [NSMutableString stringWithCapacity:n];
	char *tmp = malloc(n + 1);
	size_t o = 0;
	for (size_t i = 0; i < n;) {
		if (p[i] == '&') {
			const char *semi = memchr(p + i, ';', n - i);
			size_t el = semi ? (size_t)(semi - (p + i)) + 1 : 0;
			if (el == 4 && !memcmp(p + i, "&lt;", 4)) { tmp[o++] = '<'; i += el; continue; }
			if (el == 4 && !memcmp(p + i, "&gt;", 4)) { tmp[o++] = '>'; i += el; continue; }
			if (el == 5 && !memcmp(p + i, "&amp;", 5)) { tmp[o++] = '&'; i += el; continue; }
			if (el == 6 && !memcmp(p + i, "&quot;", 6)) { tmp[o++] = '"'; i += el; continue; }
			if (el == 6 && !memcmp(p + i, "&apos;", 6)) { tmp[o++] = '\''; i += el; continue; }
			if (el > 3 && p[i + 1] == '#') {
				long v = (p[i + 2] == 'x') ? strtol(p + i + 3, NULL, 16) : strtol(p + i + 2, NULL, 10);
				if (v > 0 && v < 128) { tmp[o++] = (char)v; i += el; continue; }
				_ref_fatal("XML: non-ASCII character reference is not supported");
			}
		}
		tmp[o++] = p[i++];
	}
	tmp[o] = 0;
	[s setString:[NSString stringWithUTF8String:tmp]];
	free(tmp);
	return s;
}

static BOOL xml_parse(const char *p, size_t len, const xml_handlers *h)
{
	const char *end = p + len;
	while (p < end) {
		if (*p != '<') {
			const char *lt = memchr(p, '<', (size_t)(end - p));
			if (!lt) lt = end;
			if (h->text) h->text(h->ctx, xml_unescape(p, (size_t)(lt - p)));
			p = lt;
			continue;
		}
		if (end - p >= 4 && !memcmp(p, "<!--", 4)) {
			const char *e = strstr(p + 4, "-->");
			if (!e) return NO;
			p = e + 3;
			continue;
		}
		if (end - p >= 9 && !memcmp(p, "<![CDATA[", 9)) {
			const char *e = strstr(p + 9, "]]>");
			if (!e) return NO;
			if (h->text) h->text(h->ctx, [[[NSString alloc] initWithBytes:p + 9 length:(NSUInteger)(e - (p + 9)) encoding:NSUTF8StringEncoding] autorelease]);
			p = e + 3;
			continue;
		}
		if (p[1] == '?') {
			const char *e = strstr(p, "?>");
			if (!e) return NO;
			p = e + 2;
			continue;
		}
		if (p[1] == '!') {             /* DOCTYPE and friends */
			int depth = 0;
			const char *q = p;
			for (; q < end; q++) {
				if (*q == '[') depth++;
				else if (*q == ']') depth--;
				else if (*q == '>' && depth <= 0) break;
			}
			if (q >= end) return NO;
			p = q + 1;
			continue;
		}
		if (p[1] == '/') {
			const char *e = memchr(p, '>', (size_t)(end - p));
			if (!e) return NO;
			const char *a = p + 2, *b = e;
			while (b > a && isspace((unsigned char)b[-1])) b--;
			if (h->end) h->end(h->ctx, [[[NSString alloc] initWithBytes:a length:(NSUInteger)(b - a) encoding:NSUTF8StringEncoding] autorelease]);
			p = e + 1;
			continue;
		}
		/* start tag */
		const char *q = p + 1;
		const char *ns = q;
		while (q < end && !isspace((unsigned char)*q) && *q != '>' && *q != '/') q++;
		NSString *name = [[[NSString alloc] initWithBytes:ns length:(NSUInteger)(q - ns) encoding:NSUTF8StringEncoding] autorelease];
		NSMutableDictionary *attrs = [NSMutableDictionary dictionary];
		BOOL selfclose = NO;
		for (;;) {
			while (q < end && isspace((unsigned char)*q)) q++;
			if (q >= end) return NO;
			if (*q == '>') { q++; break; }
			if (*q == '/') { selfclose = YES; q++; continue; }
			const char *ks = q;
			while (q < end && *q != '=' && !isspace((unsigned char)*q) && *q != '>') q++;
			NSString *key = [[[NSString alloc] initWithBytes:ks length:(NSUInteger)(q - ks) encoding:NSUTF8StringEncoding] autorelease];
			while (q < end && isspace((unsigned char)*q)) q++;
			if (q >= end || *q != '=') return NO;
			q++;
			while (q < end && isspace((unsigned char)*q)) q++;
			if (q >= end || (*q != '"' && *q != '\'')) return NO;
			char quote = *q++;
			const char *vs = q;
			while (q < end && *q != quote) q++;
			if (q >= end) return NO;
			[attrs setObject:xml_unescape(vs, (size_t)(q - vs)) forKey:key];
			q++;
		}
		if (h->start) h->start(h->ctx, name, attrs);
		if (selfclose && h->end) h->end(h->ctx, name);
		p = q;
	}
	return YES;
}

/* ---- NSXMLParser ------------------------------------------------------- */

static void nsxml_start(void *ctx, NSString *name, NSDictionary *attrs)
{
	NSXMLParser *parser = (NSXMLParser *)ctx;
	id d = [parser delegate];
	if ([d respondsToSelector:@selector(parser:didStartElement:namespaceURI:qualifiedName:attributes:)])
		[d parser:parser didStartElement:name namespaceURI:nil qualifiedName:nil attributes:attrs];
}

static void nsxml_end(void *ctx, NSString *name)
{
	NSXMLParser *parser = (NSXMLParser *)ctx;
	id d = [parser delegate];
	if ([d respondsToSelector:@selector(parser:didEndElement:namespaceURI:qualifiedName:)])
		[d parser:parser didEndElement:name namespaceURI:nil qualifiedName:nil];
}

static void nsxml_text(void *ctx, NSString *chars)
{
	NSXMLParser *parser = (NSXMLParser *)ctx;
	id d = [parser delegate];
	if ([chars length] && [d respondsToSelector:@selector(parser:foundCharacters:)])
		[d parser:parser foundCharacters:chars];
}

@implementation NSXMLParser

- (id)initWithData:(NSData *)data
{
	_data = [data retain];
	return self;
}

- (id)initWithContentsOfURL:(NSURL *)url
{
	return [self initWithData:[NSData dataWithContentsOfFile:[url path]]];
}

- (void)dealloc
{
	[_data release];
	[_error release];
	[super dealloc];
}

- (void)setDelegate:(id)delegate { _delegate = delegate; }
- (id)delegate { return _delegate; }
- (void)setShouldProcessNamespaces:(BOOL)v { (void)v; }
- (void)setShouldReportNamespacePrefixes:(BOOL)v { (void)v; }
- (void)setShouldResolveExternalEntities:(BOOL)v { (void)v; }
- (NSError *)parserError { return _error; }
- (NSInteger)lineNumber { return 0; }

- (BOOL)parse
{
	xml_handlers h = { self, nsxml_start, nsxml_end, nsxml_text };
	BOOL ok = _data && xml_parse([_data bytes], [_data length], &h);
	if (!ok) {
		_error = [[NSError alloc] init];
		if ([_delegate respondsToSelector:@selector(parser:parseErrorOccurred:)])
			[_delegate parser:self parseErrorOccurred:_error];
	}
	return ok;
}

@end

/* ---- XML property lists ------------------------------------------------ */

typedef struct {
	NSMutableArray *stack;      /* containers being filled */
	NSMutableArray *keys;       /* pending <key> per dict level (NSNull when none) */
	NSMutableString *text;
	id root;
} plist_ctx;

static void plist_add(plist_ctx *c, id value)
{
	if ([c->stack count] == 0) { c->root = value; return; }
	id top = [c->stack lastObject];
	if ([top isKindOfClass:[NSMutableDictionary class]]) {
		id key = [c->keys lastObject];
		if (key == [NSNull null]) _ref_fatal("plist: value without a key");
		[top setObject:value forKey:key];
		[c->keys replaceObjectAtIndex:[c->keys count] - 1 withObject:[NSNull null]];
	} else {
		[top addObject:value];
	}
}

static void plist_start(void *ctx, NSString *name, NSDictionary *attrs)
{
	(void)attrs;
	plist_ctx *c = ctx;
	[c->text setString:@""];
	if ([name isEqualToString:@"dict"]) {
		NSMutableDictionary *d = [NSMutableDictionary dictionary];
		plist_add(c, d);
		[c->stack addObject:d];
		[c->keys addObject:[NSNull null]];
	} else if ([name isEqualToString:@"array"]) {
		NSMutableArray *a = [NSMutableArray array];
		plist_add(c, a);
		[c->stack addObject:a];
		[c->keys addObject:[NSNull null]];
	}
}

static void plist_end(void *ctx, NSString *name)
{
	plist_ctx *c = ctx;
	if ([name isEqualToString:@"dict"] || [name isEqualToString:@"array"]) {
		[c->stack removeLastObject];
		[c->keys removeLastObject];
	} else if ([name isEqualToString:@"key"]) {
		[c->keys replaceObjectAtIndex:[c->keys count] - 1 withObject:[NSString stringWithString:c->text]];
	} else if ([name isEqualToString:@"string"]) {
		plist_add(c, [NSString stringWithString:c->text]);
	} else if ([name isEqualToString:@"integer"]) {
		plist_add(c, [NSNumber numberWithLongLong:[c->text longLongValue]]);
	} else if ([name isEqualToString:@"real"]) {
		plist_add(c, [NSNumber numberWithDouble:[c->text doubleValue]]);
	} else if ([name isEqualToString:@"true"]) {
		plist_add(c, [NSNumber numberWithBool:YES]);
	} else if ([name isEqualToString:@"false"]) {
		plist_add(c, [NSNumber numberWithBool:NO]);
	}
	[c->text setString:@""];
}

static void plist_text(void *ctx, NSString *chars)
{
	plist_ctx *c = ctx;
	[c->text appendString:chars];
}

id _ref_plist_from_file(NSString *path)
{
	NSData *data = [NSData dataWithContentsOfFile:path];
	if (!data) return nil;
	plist_ctx c = { [NSMutableArray array], [NSMutableArray array], [NSMutableString string], nil };
	xml_handlers h = { &c, plist_start, plist_end, plist_text };
	if (!xml_parse([data bytes], [data length], &h)) return nil;
	return c.root;
}

@implementation NSArray (RefPlist)
+ (id)arrayWithContentsOfFile:(NSString *)path
{
	id root = _ref_plist_from_file(path);
	return [root isKindOfClass:[NSArray class]] ? root : nil;
}
@end

/* ---- keyed archiving ----------------------------------------------------
 * A real (if simple) archive, so that saved games survive between harness
 * runs.  The on-disk form is a line-oriented text tree:
 *
 *     obj <Class> <n>        followed by n "key <name>" + value pairs
 *     str <len>\n<bytes>
 *     int <v> | bool <v> | float <hex32> | double <hex64> | nil | null
 */

@interface _RefArchiveNode : NSObject {
@public
	NSString *cls;
	NSMutableArray *keys;
	NSMutableArray *vals;
}
@end

@implementation _RefArchiveNode
- (id)init { keys = [[NSMutableArray alloc] init]; vals = [[NSMutableArray alloc] init]; return self; }
- (void)dealloc { [cls release]; [keys release]; [vals release]; [super dealloc]; }
@end

@interface _RefScalar : NSObject {
@public
	char kind;          /* 'i' int, 'b' bool, 'f' float, 'd' double */
	long long i;
	float f;
	double d;
}
@end
@implementation _RefScalar
@end

static _RefScalar *scalar(char kind) { _RefScalar *s = [[[_RefScalar alloc] init] autorelease]; s->kind = kind; return s; }

@implementation NSCoder

- (id)init { _values = [[NSMutableDictionary alloc] init]; return self; }
- (void)dealloc { [_values release]; [super dealloc]; }

static id archive_object(id obj);

- (void)encodeObject:(id)objv forKey:(NSString *)key { [_values setObject:(objv ? archive_object(objv) : (id)@"__nil__") forKey:key]; }
- (void)encodeBool:(BOOL)boolv forKey:(NSString *)key { _RefScalar *s = scalar('b'); s->i = boolv; [_values setObject:s forKey:key]; }
- (void)encodeInt:(int)intv forKey:(NSString *)key { _RefScalar *s = scalar('i'); s->i = intv; [_values setObject:s forKey:key]; }
- (void)encodeInteger:(NSInteger)intv forKey:(NSString *)key { _RefScalar *s = scalar('i'); s->i = intv; [_values setObject:s forKey:key]; }
- (void)encodeFloat:(float)realv forKey:(NSString *)key { _RefScalar *s = scalar('f'); s->f = realv; [_values setObject:s forKey:key]; }
- (void)encodeDouble:(double)realv forKey:(NSString *)key { _RefScalar *s = scalar('d'); s->d = realv; [_values setObject:s forKey:key]; }

- (BOOL)containsValueForKey:(NSString *)key { return [_values objectForKey:key] != nil; }

static id unarchive_node(id node);

- (id)decodeObjectForKey:(NSString *)key
{
	id v = [_values objectForKey:key];
	if (!v || [v isKindOfClass:[_RefScalar class]]) return nil;
	return unarchive_node(v);
}

static _RefScalar *get_scalar(NSDictionary *values, NSString *key)
{
	id v = [values objectForKey:key];
	return [v isKindOfClass:[_RefScalar class]] ? v : nil;
}

static long long scalar_ll(_RefScalar *s) { return !s ? 0 : s->kind == 'f' ? (long long)s->f : s->kind == 'd' ? (long long)s->d : s->i; }
static double scalar_d(_RefScalar *s) { return !s ? 0 : s->kind == 'f' ? (double)s->f : s->kind == 'd' ? s->d : (double)s->i; }

- (BOOL)decodeBoolForKey:(NSString *)key { return scalar_ll(get_scalar(_values, key)) != 0; }
- (int)decodeIntForKey:(NSString *)key { return (int)scalar_ll(get_scalar(_values, key)); }
- (NSInteger)decodeIntegerForKey:(NSString *)key { return (NSInteger)scalar_ll(get_scalar(_values, key)); }
- (float)decodeFloatForKey:(NSString *)key { return (float)scalar_d(get_scalar(_values, key)); }
- (double)decodeDoubleForKey:(NSString *)key { return scalar_d(get_scalar(_values, key)); }

@end

/* Turn a live object into an archive tree (strings, numbers and NSNull are leaves). */
static id archive_object(id obj)
{
	if ([obj isKindOfClass:[NSString class]]) return [NSString stringWithString:obj];
	if (obj == [NSNull null]) return obj;
	if ([obj isKindOfClass:[NSNumber class]]) {
		NSNumber *n = obj;
		_RefScalar *s = scalar(n->_kind == 'f' ? 'f' : n->_kind == 'd' ? 'd' : n->_kind == 'B' ? 'b' : 'i');
		s->i = n->_i; s->f = (float)n->_d; s->d = n->_d;
		_RefArchiveNode *node = [[[_RefArchiveNode alloc] init] autorelease];
		node->cls = [@"NSNumber" retain];
		[node->keys addObject:@"v"];
		[node->vals addObject:s];
		return node;
	}
	if (![obj conformsToProtocol:@protocol(NSCoding)] && ![obj respondsToSelector:@selector(encodeWithCoder:)])
		_ref_fatal("archiving: %s does not implement NSCoding", class_getName(object_getClass(obj)));
	NSKeyedArchiver *coder = [[[NSKeyedArchiver alloc] init] autorelease];
	[obj encodeWithCoder:coder];
	_RefArchiveNode *node = [[[_RefArchiveNode alloc] init] autorelease];
	node->cls = [NSStringFromClass([obj class]) retain];
	for (NSString *k in coder->_values) {
		[node->keys addObject:k];
		[node->vals addObject:[coder->_values objectForKey:k]];
	}
	return node;
}

static id unarchive_node(id node)
{
	if ([node isKindOfClass:[NSString class]]) {
		if ([node isEqualToString:@"__nil__"]) return nil;
		return [NSMutableString stringWithString:node];
	}
	if (node == [NSNull null]) return node;
	_RefArchiveNode *n = node;
	if ([n->cls isEqualToString:@"NSNumber"]) {
		_RefScalar *s = [n->vals objectAtIndex:0];
		switch (s->kind) {
		case 'f': return [NSNumber numberWithFloat:s->f];
		case 'd': return [NSNumber numberWithDouble:s->d];
		case 'b': return [NSNumber numberWithBool:s->i != 0];
		default: return [NSNumber numberWithLongLong:s->i];
		}
	}
	Class cls = NSClassFromString(n->cls);
	if (!cls) _ref_fatal("unarchiving: unknown class %s", [n->cls UTF8String]);
	NSKeyedUnarchiver *coder = [[[NSKeyedUnarchiver alloc] init] autorelease];
	for (NSUInteger i = 0; i < [n->keys count]; i++)
		[coder->_values setObject:[n->vals objectAtIndex:i] forKey:[n->keys objectAtIndex:i]];
	return [[[cls alloc] initWithCoder:coder] autorelease];
}

static void write_node(FILE *f, id node)
{
	if ([node isKindOfClass:[NSString class]]) {
		if ([node isEqualToString:@"__nil__"]) { fprintf(f, "nil\n"); return; }
		fprintf(f, "str %lu\n%s\n", [node length], [node UTF8String]);
	} else if (node == [NSNull null]) {
		fprintf(f, "null\n");
	} else if ([node isKindOfClass:[_RefScalar class]]) {
		_RefScalar *s = node;
		if (s->kind == 'i') fprintf(f, "int %lld\n", s->i);
		else if (s->kind == 'b') fprintf(f, "bool %lld\n", s->i);
		else if (s->kind == 'f') { uint32_t b; memcpy(&b, &s->f, 4); fprintf(f, "float %08x\n", b); }
		else { uint64_t b; memcpy(&b, &s->d, 8); fprintf(f, "double %016llx\n", (unsigned long long)b); }
	} else {
		_RefArchiveNode *n = node;
		fprintf(f, "obj %s %lu\n", [n->cls UTF8String], [n->keys count]);
		for (NSUInteger i = 0; i < [n->keys count]; i++) {
			fprintf(f, "key %s\n", [[n->keys objectAtIndex:i] UTF8String]);
			write_node(f, [n->vals objectAtIndex:i]);
		}
	}
}

static id read_node(FILE *f)
{
	char line[1024], word[64];
	if (!fgets(line, sizeof line, f)) _ref_fatal("archive: unexpected end of file");
	if (sscanf(line, "%63s", word) != 1) _ref_fatal("archive: bad line");
	if (!strcmp(word, "nil")) return @"__nil__";
	if (!strcmp(word, "null")) return [NSNull null];
	if (!strcmp(word, "str")) {
		unsigned long n = 0;
		sscanf(line, "str %lu", &n);
		char *buf = malloc(n + 2);
		if (fread(buf, 1, n + 1, f) != n + 1) _ref_fatal("archive: short string");
		id s = [[[NSString alloc] initWithBytes:buf length:n encoding:NSUTF8StringEncoding] autorelease];
		free(buf);
		return s;
	}
	if (!strcmp(word, "int") || !strcmp(word, "bool")) {
		_RefScalar *s = scalar(word[0] == 'i' ? 'i' : 'b');
		sscanf(line, "%*s %lld", &s->i);
		return s;
	}
	if (!strcmp(word, "float")) {
		_RefScalar *s = scalar('f');
		unsigned b = 0;
		sscanf(line, "float %x", &b);
		uint32_t bb = b;
		memcpy(&s->f, &bb, 4);
		return s;
	}
	if (!strcmp(word, "double")) {
		_RefScalar *s = scalar('d');
		unsigned long long b = 0;
		sscanf(line, "double %llx", &b);
		uint64_t bb = b;
		memcpy(&s->d, &bb, 8);
		return s;
	}
	if (!strcmp(word, "obj")) {
		char cls[256];
		unsigned long n = 0;
		if (sscanf(line, "obj %255s %lu", cls, &n) != 2) _ref_fatal("archive: bad obj line");
		_RefArchiveNode *node = [[[_RefArchiveNode alloc] init] autorelease];
		node->cls = [[NSString alloc] initWithUTF8String:cls];
		for (unsigned long i = 0; i < n; i++) {
			char key[512];
			if (!fgets(line, sizeof line, f) || sscanf(line, "key %511s", key) != 1) _ref_fatal("archive: bad key line");
			[node->keys addObject:[NSString stringWithUTF8String:key]];
			[node->vals addObject:read_node(f)];
		}
		return node;
	}
	_ref_fatal("archive: unknown record '%s'", word);
}

@implementation NSKeyedArchiver

/* The bytes -archiveRootObject:toFile: would write for an object (malloc'ed). */
char *_ref_archive_bytes(id rootObject, size_t *length)
{
	char *bytes = NULL;
	FILE *f = open_memstream(&bytes, length);
	if (!f) _ref_fatal("archive: open_memstream failed");
	write_node(f, archive_object(rootObject));
	fclose(f);
	return bytes;
}

/* FNV-1a, 64 bits: how the trace identifies the contents of a save file */
unsigned long long _ref_fnv1a64(const void *data, size_t length)
{
	const unsigned char *p = data;
	unsigned long long h = 14695981039346656037ULL;
	for (size_t i = 0; i < length; i++) {
		h ^= p[i];
		h *= 1099511628211ULL;
	}
	return h;
}

+ (BOOL)archiveRootObject:(id)rootObject toFile:(NSString *)path
{
	extern void ref_event(const char *fmt, ...);
	size_t length = 0;
	char *bytes = _ref_archive_bytes(rootObject, &length);
	ref_event("save %zu %016llx", length, _ref_fnv1a64(bytes, length));
	FILE *f = fopen([path UTF8String], "wb");
	if (!f) { free(bytes); return NO; }
	fwrite(bytes, 1, length, f);
	fclose(f);
	free(bytes);
	return YES;
}

@end

@implementation NSKeyedUnarchiver

+ (id)unarchiveObjectWithFile:(NSString *)path
{
	FILE *f = fopen([path UTF8String], "rb");
	if (!f) return nil;
	id node = read_node(f);
	fclose(f);
	return unarchive_node(node);
}

@end
