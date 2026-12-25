/*
 * Reference harness: NSString / NSMutableString / NSCharacterSet.
 *
 * Strings are byte strings (the game's data is pure ASCII); -length and
 * -characterAtIndex: work on bytes.  Every non-literal string is an
 * NSMutableString instance.
 */
#import <Foundation/Foundation.h>
#include <ctype.h>

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

/* ---- printf-style formatting with %@ ---------------------------------- */

typedef struct { char *buf; size_t len, cap; } sbuf;

static void sb_put(sbuf *b, const char *s, size_t n)
{
	if (b->len + n + 1 > b->cap) {
		b->cap = (b->len + n + 1) * 2 + 32;
		b->buf = realloc(b->buf, b->cap);
	}
	memcpy(b->buf + b->len, s, n);
	b->len += n;
	b->buf[b->len] = 0;
}

char *_ref_vformat(const char *f, va_list ap)
{
	sbuf out = { NULL, 0, 0 };
	sb_put(&out, "", 0);
	while (*f) {
		if (*f != '%') {
			const char *e = strchr(f, '%');
			size_t n = e ? (size_t)(e - f) : strlen(f);
			sb_put(&out, f, n);
			f += n;
			continue;
		}
		/* parse one conversion specification */
		char spec[64];
		size_t sl = 0;
		spec[sl++] = *f++;
		while (*f && strchr("-+ #0", *f) && sl < 40) spec[sl++] = *f++;
		while (*f && (isdigit((unsigned char)*f) || *f == '.') && sl < 50) spec[sl++] = *f++;
		int lcount = 0, hcount = 0, zmod = 0, qmod = 0;
		for (;;) {
			if (*f == 'l') { lcount++; spec[sl++] = *f++; }
			else if (*f == 'h') { hcount++; spec[sl++] = *f++; }
			else if (*f == 'z' || *f == 't') { zmod = 1; spec[sl++] = *f++; }
			else if (*f == 'q') { qmod = 1; f++; spec[sl++] = 'l'; spec[sl++] = 'l'; }
			else if (*f == 'L') { spec[sl++] = *f++; }
			else break;
		}
		char conv = *f ? *f++ : 0;
		spec[sl++] = conv;
		spec[sl] = 0;
		char tmp[512];
		switch (conv) {
		case '%':
			sb_put(&out, "%", 1);
			break;
		case '@': {
			id obj = va_arg(ap, id);
			const char *s = obj ? [[obj description] UTF8String] : "(null)";
			sb_put(&out, s, strlen(s));
			break;
		}
		case 'd': case 'i':
			if (lcount >= 2 || qmod) snprintf(tmp, sizeof tmp, spec, va_arg(ap, long long));
			else if (lcount == 1 || zmod) snprintf(tmp, sizeof tmp, spec, va_arg(ap, long));
			else snprintf(tmp, sizeof tmp, spec, va_arg(ap, int));
			sb_put(&out, tmp, strlen(tmp));
			break;
		case 'u': case 'x': case 'X': case 'o':
			if (lcount >= 2 || qmod) snprintf(tmp, sizeof tmp, spec, va_arg(ap, unsigned long long));
			else if (lcount == 1 || zmod) snprintf(tmp, sizeof tmp, spec, va_arg(ap, unsigned long));
			else snprintf(tmp, sizeof tmp, spec, va_arg(ap, unsigned int));
			sb_put(&out, tmp, strlen(tmp));
			break;
		case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
			snprintf(tmp, sizeof tmp, spec, va_arg(ap, double));
			sb_put(&out, tmp, strlen(tmp));
			break;
		case 'c':
			snprintf(tmp, sizeof tmp, spec, va_arg(ap, int));
			sb_put(&out, tmp, strlen(tmp));
			break;
		case 'C': {
			char ch = (char)va_arg(ap, int);
			sb_put(&out, &ch, 1);
			break;
		}
		case 's': {
			const char *s = va_arg(ap, const char *);
			if (!s) s = "(null)";
			sb_put(&out, s, strlen(s));
			break;
		}
		case 'p':
			snprintf(tmp, sizeof tmp, "%p", va_arg(ap, void *));
			sb_put(&out, tmp, strlen(tmp));
			break;
		default:
			_ref_fatal("unsupported format conversion '%s'", spec);
		}
	}
	return out.buf;
}

void NSLogv(NSString *format, va_list args)
{
	char *s = _ref_vformat([format UTF8String], args);
	if (getenv("REF_NSLOG")) fprintf(stderr, "NSLog: %s\n", s);
	free(s);
}

void NSLog(NSString *format, ...)
{
	va_list ap;
	va_start(ap, format);
	NSLogv(format, ap);
	va_end(ap);
}

void _ref_assert_fail(const char *file, int line, const char *func, NSString *format, ...)
{
	va_list ap;
	va_start(ap, format);
	char *s = _ref_vformat([format UTF8String], ap);
	va_end(ap);
	_ref_fatal("assertion failed in %s (%s:%d): %s", func, file, line, s);
}

/* ---- helpers ----------------------------------------------------------- */

@interface NSMutableString (RefPrivate)
- (void)ref_setBytes:(const char *)bytes length:(size_t)n;
- (void)ref_appendBytes:(const char *)bytes length:(size_t)n;
@end

static NSMutableString *mk(const char *bytes, size_t n)
{
	NSMutableString *s = [[NSMutableString alloc] initWithCapacity:n];
	[s ref_setBytes:bytes length:n];
	return [s autorelease];
}

/* ---- NSString ---------------------------------------------------------- */

@implementation NSString

+ (id)alloc
{
	/* class cluster: every heap string is an NSMutableString */
	if (self == [NSString class]) return [NSMutableString alloc];
	return [super alloc];
}

+ (id)string { return mk("", 0); }
+ (id)stringWithString:(NSString *)string { return mk([string UTF8String], [string length]); }
+ (id)stringWithUTF8String:(const char *)cString { return cString ? mk(cString, strlen(cString)) : nil; }
+ (id)stringWithCString:(const char *)cString encoding:(NSStringEncoding)enc { (void)enc; return [self stringWithUTF8String:cString]; }

+ (id)stringWithCharacters:(const unichar *)chars length:(NSUInteger)length
{
	NSMutableString *s = [NSMutableString stringWithCapacity:length];
	for (NSUInteger i = 0; i < length; i++) { char c = (char)chars[i]; [s ref_appendBytes:&c length:1]; }
	return s;
}

+ (id)stringWithFormat:(NSString *)format, ...
{
	va_list ap;
	va_start(ap, format);
	char *s = _ref_vformat([format UTF8String], ap);
	va_end(ap);
	NSString *r = mk(s, strlen(s));
	free(s);
	return r;
}

+ (id)stringWithContentsOfFile:(NSString *)path encoding:(NSStringEncoding)enc error:(NSError **)error
{
	return [[[self alloc] initWithContentsOfFile:path encoding:enc error:error] autorelease];
}

- (id)initWithString:(NSString *)aString { [(NSMutableString *)self ref_setBytes:[aString UTF8String] length:[aString length]]; return self; }
- (id)initWithUTF8String:(const char *)cString { [(NSMutableString *)self ref_setBytes:cString length:strlen(cString)]; return self; }
- (id)initWithCString:(const char *)cString encoding:(NSStringEncoding)enc { (void)enc; return [self initWithUTF8String:cString]; }
- (id)initWithBytes:(const void *)bytes length:(NSUInteger)len encoding:(NSStringEncoding)encoding { (void)encoding; [(NSMutableString *)self ref_setBytes:bytes length:len]; return self; }
- (id)initWithData:(NSData *)data encoding:(NSStringEncoding)encoding { return [self initWithBytes:[data bytes] length:[data length] encoding:encoding]; }

- (id)initWithFormat:(NSString *)format arguments:(va_list)argList
{
	char *s = _ref_vformat([format UTF8String], argList);
	[(NSMutableString *)self ref_setBytes:s length:strlen(s)];
	free(s);
	return self;
}

- (id)initWithFormat:(NSString *)format, ...
{
	va_list ap;
	va_start(ap, format);
	self = [self initWithFormat:format arguments:ap];
	va_end(ap);
	return self;
}

- (id)initWithContentsOfFile:(NSString *)path encoding:(NSStringEncoding)enc error:(NSError **)error
{
	(void)enc;
	if (error) *error = nil;
	NSData *d = [NSData dataWithContentsOfFile:path];
	if (!d) { [self release]; return nil; }
	return [self initWithBytes:[d bytes] length:[d length] encoding:NSUTF8StringEncoding];
}

- (NSUInteger)length { _ref_fatal("abstract -[NSString length]"); }
- (const char *)UTF8String { _ref_fatal("abstract -[NSString UTF8String]"); }
- (const char *)cStringUsingEncoding:(NSStringEncoding)encoding { (void)encoding; return [self UTF8String]; }

- (unichar)characterAtIndex:(NSUInteger)index
{
	if (index >= [self length]) _ref_fatal("characterAtIndex: %lu out of range (%lu)", index, [self length]);
	return (unsigned char)[self UTF8String][index];
}

- (NSString *)description { return self; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableString alloc] initWithString:self]; }
- (id)mutableCopyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableString alloc] initWithString:self]; }

- (NSUInteger)hash
{
	const unsigned char *p = (const unsigned char *)[self UTF8String];
	NSUInteger h = 5381, n = [self length];
	for (NSUInteger i = 0; i < n; i++) h = h * 33 + p[i];
	return h;
}

- (BOOL)isEqualToString:(NSString *)aString
{
	if (!aString) return NO;
	NSUInteger n = [self length];
	return n == [aString length] && memcmp([self UTF8String], [aString UTF8String], n) == 0;
}

- (BOOL)isEqual:(id)object
{
	if (object == self) return YES;
	if (![object isKindOfClass:[NSString class]]) return NO;
	return [self isEqualToString:object];
}

- (NSComparisonResult)compare:(NSString *)string
{
	int c = strcmp([self UTF8String], [string UTF8String]);
	return c < 0 ? NSOrderedAscending : c > 0 ? NSOrderedDescending : NSOrderedSame;
}

- (NSComparisonResult)compare:(NSString *)string options:(NSStringCompareOptions)mask
{
	if (mask & NSCaseInsensitiveSearch) return [self caseInsensitiveCompare:string];
	return [self compare:string];
}

- (NSComparisonResult)caseInsensitiveCompare:(NSString *)string
{
	int c = strcasecmp([self UTF8String], [string UTF8String]);
	return c < 0 ? NSOrderedAscending : c > 0 ? NSOrderedDescending : NSOrderedSame;
}

- (BOOL)hasPrefix:(NSString *)aString
{
	NSUInteger n = [aString length];
	return n <= [self length] && memcmp([self UTF8String], [aString UTF8String], n) == 0;
}

- (BOOL)hasSuffix:(NSString *)aString
{
	NSUInteger n = [aString length], m = [self length];
	return n <= m && memcmp([self UTF8String] + (m - n), [aString UTF8String], n) == 0;
}

- (NSRange)rangeOfString:(NSString *)aString { return [self rangeOfString:aString options:0]; }

- (NSRange)rangeOfString:(NSString *)aString options:(NSStringCompareOptions)mask
{
	const char *s = [self UTF8String], *t = [aString UTF8String];
	size_t n = strlen(s), m = strlen(t);
	if (m == 0 || m > n) return NSMakeRange(NSNotFound, 0);
	if (mask & NSBackwardsSearch) {
		for (size_t i = n - m + 1; i-- > 0;) {
			int eq = (mask & NSCaseInsensitiveSearch) ? strncasecmp(s + i, t, m) == 0 : memcmp(s + i, t, m) == 0;
			if (eq) return NSMakeRange(i, m);
		}
		return NSMakeRange(NSNotFound, 0);
	}
	for (size_t i = 0; i + m <= n; i++) {
		int eq = (mask & NSCaseInsensitiveSearch) ? strncasecmp(s + i, t, m) == 0 : memcmp(s + i, t, m) == 0;
		if (eq) return NSMakeRange(i, m);
	}
	return NSMakeRange(NSNotFound, 0);
}

- (NSString *)substringWithRange:(NSRange)range
{
	if (range.location + range.length > [self length]) _ref_fatal("substringWithRange: out of bounds");
	return mk([self UTF8String] + range.location, range.length);
}

- (NSString *)substringFromIndex:(NSUInteger)from { return [self substringWithRange:NSMakeRange(from, [self length] - from)]; }
- (NSString *)substringToIndex:(NSUInteger)to { return [self substringWithRange:NSMakeRange(0, to)]; }

- (NSString *)stringByAppendingString:(NSString *)aString
{
	NSMutableString *s = [NSMutableString stringWithString:self];
	[s appendString:aString];
	return s;
}

- (NSString *)stringByAppendingFormat:(NSString *)format, ...
{
	va_list ap;
	va_start(ap, format);
	char *t = _ref_vformat([format UTF8String], ap);
	va_end(ap);
	NSMutableString *s = [NSMutableString stringWithString:self];
	[s ref_appendBytes:t length:strlen(t)];
	free(t);
	return s;
}

/* ---- path utilities (POSIX separators) ---- */

static NSString *strip_trailing_slashes(NSString *s)
{
	const char *p = [s UTF8String];
	size_t n = strlen(p);
	while (n > 1 && p[n - 1] == '/') n--;
	return mk(p, n);
}

- (NSString *)lastPathComponent
{
	NSString *s = strip_trailing_slashes(self);
	const char *p = [s UTF8String];
	const char *slash = strrchr(p, '/');
	if (!slash || (slash == p && p[1] == 0)) return s;
	return mk(slash + 1, strlen(slash + 1));
}

- (NSString *)stringByDeletingLastPathComponent
{
	NSString *s = strip_trailing_slashes(self);
	const char *p = [s UTF8String];
	const char *slash = strrchr(p, '/');
	if (!slash) return mk("", 0);
	if (slash == p) return mk("/", 1);
	return mk(p, (size_t)(slash - p));
}

- (NSString *)pathExtension
{
	NSString *last = [self lastPathComponent];
	const char *p = [last UTF8String];
	const char *dot = strrchr(p, '.');
	if (!dot || dot == p) return mk("", 0);
	return mk(dot + 1, strlen(dot + 1));
}

- (NSString *)stringByDeletingPathExtension
{
	NSString *s = strip_trailing_slashes(self);
	const char *p = [s UTF8String];
	const char *slash = strrchr(p, '/');
	const char *base = slash ? slash + 1 : p;
	const char *dot = strrchr(base, '.');
	if (!dot || dot == base) return s;
	return mk(p, (size_t)(dot - p));
}

- (NSString *)stringByAppendingPathComponent:(NSString *)str
{
	const char *a = [self UTF8String], *b = [str UTF8String];
	size_t n = strlen(a);
	if (n == 0) return mk(b, strlen(b));
	if (*b == 0) return strip_trailing_slashes(self);
	NSMutableString *s = [NSMutableString stringWithString:self];
	if (a[n - 1] != '/' && b[0] != '/') [s ref_appendBytes:"/" length:1];
	else if (a[n - 1] == '/' && b[0] == '/') b++;
	[s ref_appendBytes:b length:strlen(b)];
	return strip_trailing_slashes(s);
}

- (NSString *)stringByAppendingPathExtension:(NSString *)str
{
	NSMutableString *s = [NSMutableString stringWithString:strip_trailing_slashes(self)];
	[s ref_appendBytes:"." length:1];
	[s appendString:str];
	return s;
}

- (NSString *)stringByStandardizingPath { return self; }
- (BOOL)isAbsolutePath { return [self length] > 0 && [self UTF8String][0] == '/'; }

- (NSArray *)pathComponents
{
	NSMutableArray *a = [NSMutableArray array];
	const char *p = [self UTF8String];
	if (*p == '/') [a addObject:@"/"];
	while (*p) {
		while (*p == '/') p++;
		const char *e = p;
		while (*e && *e != '/') e++;
		if (e > p) [a addObject:mk(p, (size_t)(e - p))];
		p = e;
	}
	return a;
}

- (NSArray *)componentsSeparatedByString:(NSString *)separator
{
	NSMutableArray *a = [NSMutableArray array];
	const char *p = [self UTF8String], *sep = [separator UTF8String];
	size_t m = strlen(sep);
	if (m == 0) { [a addObject:self]; return a; }
	for (;;) {
		const char *e = strstr(p, sep);
		if (!e) { [a addObject:mk(p, strlen(p))]; break; }
		[a addObject:mk(p, (size_t)(e - p))];
		p = e + m;
	}
	return a;
}

- (NSArray *)componentsSeparatedByCharactersInSet:(NSCharacterSet *)separator
{
	NSMutableArray *a = [NSMutableArray array];
	const char *p = [self UTF8String], *start = p;
	for (;; p++) {
		if (*p == 0 || [separator characterIsMember:(unsigned char)*p]) {
			[a addObject:mk(start, (size_t)(p - start))];
			if (*p == 0) break;
			start = p + 1;
		}
	}
	return a;
}

- (NSString *)stringByReplacingOccurrencesOfString:(NSString *)target withString:(NSString *)replacement
{
	NSMutableString *s = [NSMutableString stringWithString:self];
	[s replaceOccurrencesOfString:target withString:replacement options:0 range:NSMakeRange(0, [s length])];
	return s;
}

- (NSString *)stringByPaddingToLength:(NSUInteger)newLength withString:(NSString *)padString startingAtIndex:(NSUInteger)padIndex
{
	NSUInteger n = [self length], pn = [padString length];
	if (newLength <= n) return [self substringToIndex:newLength];
	NSMutableString *s = [NSMutableString stringWithString:self];
	if (pn == 0) _ref_fatal("stringByPaddingToLength: empty pad string");
	const char *pad = [padString UTF8String];
	for (NSUInteger i = n, k = padIndex % pn; i < newLength; i++, k = (k + 1) % pn)
		[s ref_appendBytes:pad + k length:1];
	return s;
}

- (NSString *)stringByTrimmingCharactersInSet:(NSCharacterSet *)set
{
	const char *p = [self UTF8String];
	size_t n = strlen(p), a = 0;
	while (a < n && [set characterIsMember:(unsigned char)p[a]]) a++;
	while (n > a && [set characterIsMember:(unsigned char)p[n - 1]]) n--;
	return mk(p + a, n - a);
}

- (NSString *)lowercaseString
{
	NSMutableString *s = [NSMutableString stringWithString:self];
	for (char *p = (char *)[s UTF8String]; *p; p++) *p = (char)tolower((unsigned char)*p);
	return s;
}

- (NSString *)uppercaseString
{
	NSMutableString *s = [NSMutableString stringWithString:self];
	for (char *p = (char *)[s UTF8String]; *p; p++) *p = (char)toupper((unsigned char)*p);
	return s;
}

/* Numeric scanning as NSString does it: skip leading whitespace, parse what
 * is there, 0 when nothing numeric starts the string, saturating. */
- (long long)longLongValue
{
	const char *p = [self UTF8String];
	while (isspace((unsigned char)*p)) p++;
	return strtoll(p, NULL, 10);
}

- (int)intValue
{
	long long v = [self longLongValue];
	if (v > INT_MAX) return INT_MAX;
	if (v < INT_MIN) return INT_MIN;
	return (int)v;
}

- (NSInteger)integerValue { return (NSInteger)[self longLongValue]; }

- (double)doubleValue
{
	const char *p = [self UTF8String];
	while (isspace((unsigned char)*p)) p++;
	/* decimal only: no hex floats, no "inf"/"nan" words */
	const char *q = p;
	if (*q == '+' || *q == '-') q++;
	if (!isdigit((unsigned char)*q) && *q != '.') return 0.0;
	if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) return 0.0;
	return strtod(p, NULL);
}

- (float)floatValue { return (float)[self doubleValue]; }

- (BOOL)boolValue
{
	const char *p = [self UTF8String];
	while (isspace((unsigned char)*p)) p++;
	if (*p == '+' || *p == '-') p++;
	while (*p == '0') p++;
	return *p == 'Y' || *p == 'y' || *p == 'T' || *p == 't' || (*p >= '1' && *p <= '9');
}

- (NSData *)dataUsingEncoding:(NSStringEncoding)encoding
{
	(void)encoding;
	return [NSData dataWithBytes:[self UTF8String] length:[self length]];
}

- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)useAuxiliaryFile encoding:(NSStringEncoding)enc error:(NSError **)error
{
	(void)useAuxiliaryFile; (void)enc;
	if (error) *error = nil;
	return [[self dataUsingEncoding:NSUTF8StringEncoding] writeToFile:path atomically:YES];
}

@end

/* ---- NSConstantString (compiler generated literals) -------------------- */

@implementation NSConstantString
- (NSUInteger)length { return len; }
- (const char *)UTF8String { return c_string; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (NSUInteger)retainCount { return NSUIntegerMax; }
- (void)dealloc { _ref_fatal("dealloc of a constant string"); }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return self; }
@end

/* ---- NSMutableString --------------------------------------------------- */

@implementation NSMutableString

+ (id)stringWithCapacity:(NSUInteger)capacity { return [[[self alloc] initWithCapacity:capacity] autorelease]; }

- (id)init { return [self initWithCapacity:0]; }

- (id)initWithCapacity:(NSUInteger)capacity
{
	if (!_buf) {
		_cap = capacity + 1;
		_buf = malloc(_cap);
		_buf[0] = 0;
		_len = 0;
	}
	return self;
}

- (void)dealloc
{
	free(_buf);
	_buf = NULL;
	[super dealloc];
}

- (void)ref_reserve:(size_t)n
{
	if (n + 1 > _cap) {
		_cap = (n + 1) * 2;
		_buf = realloc(_buf, _cap);
	}
}

- (void)ref_setBytes:(const char *)bytes length:(size_t)n
{
	[self ref_reserve:n];
	if (n) memmove(_buf, bytes, n);
	_len = n;
	_buf[n] = 0;
}

- (void)ref_appendBytes:(const char *)bytes length:(size_t)n
{
	[self ref_reserve:_len + n];
	if (n) memmove(_buf + _len, bytes, n);
	_len += n;
	_buf[_len] = 0;
}

- (NSUInteger)length { return _len; }

- (const char *)UTF8String
{
	if (!_buf) [self initWithCapacity:0];
	return _buf;
}

- (void)appendString:(NSString *)aString
{
	if (!aString) _ref_fatal("appendString: nil argument");
	if (aString == self) {
		NSString *copy = [NSString stringWithString:self];
		[self ref_appendBytes:[copy UTF8String] length:[copy length]];
		return;
	}
	[self ref_appendBytes:[aString UTF8String] length:[aString length]];
}

- (void)appendFormat:(NSString *)format, ...
{
	va_list ap;
	va_start(ap, format);
	char *t = _ref_vformat([format UTF8String], ap);
	va_end(ap);
	[self ref_appendBytes:t length:strlen(t)];
	free(t);
}

- (void)setString:(NSString *)aString
{
	if (aString == self) return;
	[self ref_setBytes:[aString UTF8String] length:[aString length]];
}

- (void)deleteCharactersInRange:(NSRange)range
{
	if (range.location + range.length > _len) _ref_fatal("deleteCharactersInRange: out of bounds");
	memmove(_buf + range.location, _buf + range.location + range.length, _len - range.location - range.length + 1);
	_len -= range.length;
}

- (void)insertString:(NSString *)aString atIndex:(NSUInteger)loc
{
	if (loc > _len) _ref_fatal("insertString:atIndex: out of bounds");
	size_t n = [aString length];
	[self ref_reserve:_len + n];
	memmove(_buf + loc + n, _buf + loc, _len - loc + 1);
	memcpy(_buf + loc, [aString UTF8String], n);
	_len += n;
}

- (NSUInteger)replaceOccurrencesOfString:(NSString *)target withString:(NSString *)replacement options:(NSStringCompareOptions)options range:(NSRange)searchRange
{
	(void)options;
	const char *t = [target UTF8String], *r = [replacement UTF8String];
	size_t tn = strlen(t), rn = strlen(r);
	if (tn == 0) return 0;
	NSMutableString *out = [NSMutableString stringWithCapacity:_len];
	NSUInteger count = 0;
	size_t i = 0, end = searchRange.location + searchRange.length;
	[out ref_appendBytes:_buf length:searchRange.location];
	i = searchRange.location;
	while (i < end) {
		if (i + tn <= end && memcmp(_buf + i, t, tn) == 0) {
			[out ref_appendBytes:r length:rn];
			i += tn;
			count++;
		} else {
			[out ref_appendBytes:_buf + i length:1];
			i++;
		}
	}
	[out ref_appendBytes:_buf + end length:_len - end];
	[self ref_setBytes:[out UTF8String] length:[out length]];
	return count;
}

@end

/* ---- NSCharacterSet ---------------------------------------------------- */

@implementation NSCharacterSet

+ (id)characterSetWithCharactersInString:(NSString *)aString
{
	NSCharacterSet *cs = [[[self alloc] init] autorelease];
	for (const unsigned char *p = (const unsigned char *)[aString UTF8String]; *p; p++) cs->_bits[*p] = 1;
	return cs;
}

+ (id)whitespaceCharacterSet { return [self characterSetWithCharactersInString:@" \t"]; }
+ (id)whitespaceAndNewlineCharacterSet { return [self characterSetWithCharactersInString:@" \t\n\r\v\f"]; }
+ (id)newlineCharacterSet { return [self characterSetWithCharactersInString:@"\n\r\v\f"]; }
- (BOOL)characterIsMember:(unichar)aCharacter { return aCharacter < 256 && _bits[aCharacter]; }

@end
