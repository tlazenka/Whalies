/*
 * Reference harness: NSArray, NSDictionary, NSSet, NSEnumerator, NSNumber,
 * NSNull, NSData.  Containers retain their contents; dictionaries copy
 * their keys.  Dictionaries and sets enumerate in insertion order.
 */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

/* ---- NSEnumerator ------------------------------------------------------ */

@interface NSEnumerator (RefPrivate)
+ (id)ref_enumeratorWithArray:(NSArray *)a;
@end

@implementation NSEnumerator

+ (id)ref_enumeratorWithArray:(NSArray *)a
{
	NSEnumerator *e = [[[self alloc] init] autorelease];
	e->_items = [[NSArray alloc] initWithArray:a];
	return e;
}

- (void)dealloc
{
	[_items release];
	[super dealloc];
}

- (id)nextObject
{
	if (_pos >= [_items count]) return nil;
	return [_items objectAtIndex:_pos++];
}

- (NSArray *)allObjects
{
	NSMutableArray *a = [NSMutableArray array];
	id o;
	while ((o = [self nextObject])) [a addObject:o];
	return a;
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)stackbuf count:(NSUInteger)len
{
	static unsigned long dummy;
	state->itemsPtr = stackbuf;
	state->mutationsPtr = &dummy;
	state->state = 1;
	NSUInteger n = 0;
	id o;
	while (n < len && (o = [self nextObject])) stackbuf[n++] = o;
	return n;
}

@end

/* ---- NSArray ----------------------------------------------------------- */

@implementation NSArray

+ (id)alloc
{
	if (self == [NSArray class]) return [NSMutableArray alloc];
	return [super alloc];
}

static void arr_reserve(NSArray *a, NSUInteger n)
{
	if (n > a->_cap) {
		a->_cap = n < 8 ? 8 : n * 2;
		a->_items = realloc(a->_items, a->_cap * sizeof(id));
	}
}

static void arr_insert(NSArray *a, id obj, NSUInteger idx)
{
	if (!obj) _ref_fatal("attempt to insert nil into an array");
	if (idx > a->_count) _ref_fatal("array insert index %lu beyond bounds (%lu)", idx, a->_count);
	arr_reserve(a, a->_count + 1);
	memmove(a->_items + idx + 1, a->_items + idx, (a->_count - idx) * sizeof(id));
	a->_items[idx] = [obj retain];
	a->_count++;
	a->_mutations++;
}

static void arr_remove_at(NSArray *a, NSUInteger idx)
{
	if (idx >= a->_count) _ref_fatal("array remove index %lu beyond bounds (%lu)", idx, a->_count);
	id obj = a->_items[idx];
	memmove(a->_items + idx, a->_items + idx + 1, (a->_count - idx - 1) * sizeof(id));
	a->_count--;
	a->_mutations++;
	[obj release];
}

+ (id)array { return [[[self alloc] init] autorelease]; }
+ (id)arrayWithCapacity:(NSUInteger)numItems { return [[[self alloc] initWithCapacity:numItems] autorelease]; }
+ (id)arrayWithArray:(NSArray *)array { return [[[self alloc] initWithArray:array] autorelease]; }

+ (id)arrayWithObject:(id)anObject
{
	NSArray *a = [self array];
	arr_insert(a, anObject, 0);
	return a;
}

+ (id)arrayWithObjects:(id)firstObj, ...
{
	NSArray *a = [self array];
	va_list ap;
	va_start(ap, firstObj);
	for (id o = firstObj; o; o = va_arg(ap, id)) arr_insert(a, o, a->_count);
	va_end(ap);
	return a;
}

+ (id)arrayWithObjects:(const id *)objects count:(NSUInteger)cnt
{
	NSArray *a = [self array];
	for (NSUInteger i = 0; i < cnt; i++) arr_insert(a, objects[i], a->_count);
	return a;
}

- (id)init { return self; }
- (id)initWithCapacity:(NSUInteger)numItems { arr_reserve(self, numItems); return self; }

- (id)initWithArray:(NSArray *)array
{
	NSUInteger n = [array count];
	for (NSUInteger i = 0; i < n; i++) arr_insert(self, [array objectAtIndex:i], _count);
	return self;
}

- (id)initWithObjects:(id)firstObj, ...
{
	va_list ap;
	va_start(ap, firstObj);
	for (id o = firstObj; o; o = va_arg(ap, id)) arr_insert(self, o, _count);
	va_end(ap);
	return self;
}

- (void)dealloc
{
	for (NSUInteger i = 0; i < _count; i++) [_items[i] release];
	free(_items);
	_items = NULL;
	_count = 0;
	[super dealloc];
}

- (NSUInteger)count { return _count; }

- (id)objectAtIndex:(NSUInteger)index
{
	if (index >= _count) _ref_fatal("-[NSArray objectAtIndex:]: index %lu beyond bounds (%lu)", index, _count);
	return _items[index];
}

- (id)lastObject { return _count ? _items[_count - 1] : nil; }
- (id)firstObject { return _count ? _items[0] : nil; }

- (NSUInteger)indexOfObject:(id)anObject
{
	for (NSUInteger i = 0; i < _count; i++)
		if (_items[i] == anObject || [_items[i] isEqual:anObject]) return i;
	return NSNotFound;
}

- (NSUInteger)indexOfObjectIdenticalTo:(id)anObject
{
	for (NSUInteger i = 0; i < _count; i++)
		if (_items[i] == anObject) return i;
	return NSNotFound;
}

- (BOOL)containsObject:(id)anObject { return [self indexOfObject:anObject] != NSNotFound; }

- (NSEnumerator *)objectEnumerator { return [NSEnumerator ref_enumeratorWithArray:self]; }

- (NSEnumerator *)reverseObjectEnumerator
{
	NSMutableArray *r = [NSMutableArray arrayWithCapacity:_count];
	for (NSUInteger i = _count; i-- > 0;) [r addObject:_items[i]];
	return [NSEnumerator ref_enumeratorWithArray:r];
}

- (void)makeObjectsPerformSelector:(SEL)aSelector
{
	NSArray *snapshot = [[NSArray alloc] initWithArray:self];
	for (NSUInteger i = 0; i < snapshot->_count; i++) [snapshot->_items[i] performSelector:aSelector];
	[snapshot release];
}

- (void)makeObjectsPerformSelector:(SEL)aSelector withObject:(id)argument
{
	NSArray *snapshot = [[NSArray alloc] initWithArray:self];
	for (NSUInteger i = 0; i < snapshot->_count; i++) [snapshot->_items[i] performSelector:aSelector withObject:argument];
	[snapshot release];
}

- (NSString *)componentsJoinedByString:(NSString *)separator
{
	NSMutableString *s = [NSMutableString string];
	for (NSUInteger i = 0; i < _count; i++) {
		if (i) [s appendString:separator];
		[s appendString:[_items[i] description]];
	}
	return s;
}

- (NSArray *)sortedArrayUsingSelector:(SEL)comparator
{
	NSMutableArray *a = [NSMutableArray arrayWithArray:self];
	[a sortUsingSelector:comparator];
	return a;
}

- (BOOL)isEqualToArray:(NSArray *)otherArray
{
	if (_count != [otherArray count]) return NO;
	for (NSUInteger i = 0; i < _count; i++)
		if (![_items[i] isEqual:[otherArray objectAtIndex:i]]) return NO;
	return YES;
}

- (BOOL)isEqual:(id)object
{
	return object == self || ([object isKindOfClass:[NSArray class]] && [self isEqualToArray:object]);
}

- (NSString *)description
{
	NSMutableString *s = [NSMutableString stringWithString:@"("];
	for (NSUInteger i = 0; i < _count; i++) [s appendFormat:@"%s%@", i ? ", " : "", _items[i]];
	[s appendString:@")"];
	return s;
}

- (id)copyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableArray alloc] initWithArray:self]; }
- (id)mutableCopyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableArray alloc] initWithArray:self]; }

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)stackbuf count:(NSUInteger)len
{
	(void)stackbuf; (void)len;
	if (state->state) return 0;
	state->state = 1;
	state->itemsPtr = _items;
	state->mutationsPtr = &_mutations;
	return _count;
}

- (void)encodeWithCoder:(NSCoder *)aCoder
{
	[aCoder encodeInteger:(NSInteger)_count forKey:@"NS.count"];
	for (NSUInteger i = 0; i < _count; i++)
		[aCoder encodeObject:_items[i] forKey:[NSString stringWithFormat:@"NS.object.%lu", i]];
}

- (id)initWithCoder:(NSCoder *)aDecoder
{
	NSUInteger n = (NSUInteger)[aDecoder decodeIntegerForKey:@"NS.count"];
	for (NSUInteger i = 0; i < n; i++)
		arr_insert(self, [aDecoder decodeObjectForKey:[NSString stringWithFormat:@"NS.object.%lu", i]], _count);
	return self;
}

@end

@implementation NSMutableArray

- (void)addObject:(id)anObject { arr_insert(self, anObject, _count); }

- (void)addObjectsFromArray:(NSArray *)otherArray
{
	NSUInteger n = [otherArray count];
	for (NSUInteger i = 0; i < n; i++) arr_insert(self, [otherArray objectAtIndex:i], _count);
}

- (void)insertObject:(id)anObject atIndex:(NSUInteger)index { arr_insert(self, anObject, index); }

- (void)removeLastObject
{
	if (_count == 0) _ref_fatal("removeLastObject on an empty array");
	arr_remove_at(self, _count - 1);
}

- (void)removeObjectAtIndex:(NSUInteger)index { arr_remove_at(self, index); }

- (void)removeObject:(id)anObject
{
	for (NSUInteger i = _count; i-- > 0;)
		if (_items[i] == anObject || [_items[i] isEqual:anObject]) arr_remove_at(self, i);
}

- (void)removeObjectIdenticalTo:(id)anObject
{
	for (NSUInteger i = _count; i-- > 0;)
		if (_items[i] == anObject) arr_remove_at(self, i);
}

- (void)removeObjectsInArray:(NSArray *)otherArray
{
	NSUInteger n = [otherArray count];
	for (NSUInteger i = 0; i < n; i++) [self removeObject:[otherArray objectAtIndex:i]];
}

- (void)removeAllObjects
{
	while (_count) arr_remove_at(self, _count - 1);
}

- (void)replaceObjectAtIndex:(NSUInteger)index withObject:(id)anObject
{
	if (!anObject) _ref_fatal("replaceObjectAtIndex:withObject: nil object");
	if (index >= _count) _ref_fatal("replaceObjectAtIndex: index %lu beyond bounds (%lu)", index, _count);
	id old = _items[index];
	_items[index] = [anObject retain];
	_mutations++;
	[old release];
}

- (void)exchangeObjectAtIndex:(NSUInteger)idx1 withObjectAtIndex:(NSUInteger)idx2
{
	if (idx1 >= _count || idx2 >= _count) _ref_fatal("exchangeObjectAtIndex: out of bounds");
	id t = _items[idx1]; _items[idx1] = _items[idx2]; _items[idx2] = t;
	_mutations++;
}

- (void)sortUsingSelector:(SEL)comparator
{
	/* stable insertion sort */
	for (NSUInteger i = 1; i < _count; i++) {
		id t = _items[i];
		NSUInteger j = i;
		while (j > 0 && (NSComparisonResult)(long)[_items[j - 1] performSelector:comparator withObject:t] == NSOrderedDescending) {
			_items[j] = _items[j - 1];
			j--;
		}
		_items[j] = t;
	}
	_mutations++;
}

- (void)sortUsingFunction:(NSInteger (*)(id, id, void *))compare context:(void *)context
{
	/* stable insertion sort */
	for (NSUInteger i = 1; i < _count; i++) {
		id t = _items[i];
		NSUInteger j = i;
		while (j > 0 && compare(_items[j - 1], t, context) == NSOrderedDescending) {
			_items[j] = _items[j - 1];
			j--;
		}
		_items[j] = t;
	}
	_mutations++;
}

- (void)setArray:(NSArray *)otherArray
{
	NSArray *copy = [[NSArray alloc] initWithArray:otherArray];
	[self removeAllObjects];
	[self addObjectsFromArray:copy];
	[copy release];
}

@end

/* ---- NSDictionary ------------------------------------------------------ */

@implementation NSDictionary

+ (id)alloc
{
	if (self == [NSDictionary class]) return [NSMutableDictionary alloc];
	return [super alloc];
}

static NSUInteger dict_find(NSDictionary *d, id key)
{
	if (!key) return NSNotFound;
	for (NSUInteger i = 0; i < d->_count; i++)
		if (d->_keys[i] == key || [d->_keys[i] isEqual:key]) return i;
	return NSNotFound;
}

static void dict_set(NSDictionary *d, id obj, id key)
{
	if (!obj || !key) _ref_fatal("attempt to insert nil %s into a dictionary", obj ? "key" : "value");
	NSUInteger i = dict_find(d, key);
	if (i != NSNotFound) {
		id old = d->_vals[i];
		d->_vals[i] = [obj retain];
		[old release];
		return;
	}
	if (d->_count == d->_cap) {
		d->_cap = d->_cap ? d->_cap * 2 : 8;
		d->_keys = realloc(d->_keys, d->_cap * sizeof(id));
		d->_vals = realloc(d->_vals, d->_cap * sizeof(id));
	}
	d->_keys[d->_count] = [key copyWithZone:NULL];
	d->_vals[d->_count] = [obj retain];
	d->_count++;
	d->_mutations++;
}

static void dict_remove(NSDictionary *d, id key)
{
	NSUInteger i = dict_find(d, key);
	if (i == NSNotFound) return;
	id k = d->_keys[i], v = d->_vals[i];
	memmove(d->_keys + i, d->_keys + i + 1, (d->_count - i - 1) * sizeof(id));
	memmove(d->_vals + i, d->_vals + i + 1, (d->_count - i - 1) * sizeof(id));
	d->_count--;
	d->_mutations++;
	[k release];
	[v release];
}

+ (id)dictionary { return [[[self alloc] init] autorelease]; }
+ (id)dictionaryWithCapacity:(NSUInteger)numItems { return [[[self alloc] initWithCapacity:numItems] autorelease]; }
+ (id)dictionaryWithDictionary:(NSDictionary *)dict { return [[[self alloc] initWithDictionary:dict] autorelease]; }
+ (id)dictionaryWithContentsOfFile:(NSString *)path { return [[[self alloc] initWithContentsOfFile:path] autorelease]; }

+ (id)dictionaryWithObject:(id)object forKey:(id)key
{
	NSDictionary *d = [self dictionary];
	dict_set(d, object, key);
	return d;
}

+ (id)dictionaryWithObjectsAndKeys:(id)firstObject, ...
{
	NSDictionary *d = [self dictionary];
	va_list ap;
	va_start(ap, firstObject);
	for (id o = firstObject; o; o = va_arg(ap, id)) {
		id k = va_arg(ap, id);
		dict_set(d, o, k);
	}
	va_end(ap);
	return d;
}

- (id)init { return self; }
- (id)initWithCapacity:(NSUInteger)numItems { (void)numItems; return self; }

- (id)initWithDictionary:(NSDictionary *)otherDictionary
{
	for (NSUInteger i = 0; i < otherDictionary->_count; i++)
		dict_set(self, otherDictionary->_vals[i], otherDictionary->_keys[i]);
	return self;
}

- (id)initWithObjectsAndKeys:(id)firstObject, ...
{
	va_list ap;
	va_start(ap, firstObject);
	for (id o = firstObject; o; o = va_arg(ap, id)) {
		id k = va_arg(ap, id);
		dict_set(self, o, k);
	}
	va_end(ap);
	return self;
}

extern id _ref_plist_from_file(NSString *path);

- (id)initWithContentsOfFile:(NSString *)path
{
	id root = _ref_plist_from_file(path);
	if (![root isKindOfClass:[NSDictionary class]]) { [self release]; return nil; }
	return [self initWithDictionary:root];
}

- (void)dealloc
{
	for (NSUInteger i = 0; i < _count; i++) { [_keys[i] release]; [_vals[i] release]; }
	free(_keys); free(_vals);
	_keys = _vals = NULL;
	_count = 0;
	[super dealloc];
}

- (NSUInteger)count { return _count; }

- (id)objectForKey:(id)aKey
{
	NSUInteger i = dict_find(self, aKey);
	return i == NSNotFound ? nil : _vals[i];
}

- (id)valueForKey:(NSString *)key { return [self objectForKey:key]; }

- (NSArray *)allKeys
{
	NSMutableArray *a = [NSMutableArray arrayWithCapacity:_count];
	for (NSUInteger i = 0; i < _count; i++) [a addObject:_keys[i]];
	return a;
}

- (NSArray *)allValues
{
	NSMutableArray *a = [NSMutableArray arrayWithCapacity:_count];
	for (NSUInteger i = 0; i < _count; i++) [a addObject:_vals[i]];
	return a;
}

- (NSEnumerator *)keyEnumerator { return [NSEnumerator ref_enumeratorWithArray:[self allKeys]]; }
- (NSEnumerator *)objectEnumerator { return [NSEnumerator ref_enumeratorWithArray:[self allValues]]; }

- (NSString *)description
{
	NSMutableString *s = [NSMutableString stringWithString:@"{"];
	for (NSUInteger i = 0; i < _count; i++) [s appendFormat:@"%s%@ = %@", i ? "; " : "", _keys[i], _vals[i]];
	[s appendString:@"}"];
	return s;
}

- (id)copyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableDictionary alloc] initWithDictionary:self]; }
- (id)mutableCopyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableDictionary alloc] initWithDictionary:self]; }

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)stackbuf count:(NSUInteger)len
{
	(void)stackbuf; (void)len;
	if (state->state) return 0;
	state->state = 1;
	state->itemsPtr = _keys;
	state->mutationsPtr = &_mutations;
	return _count;
}

- (void)encodeWithCoder:(NSCoder *)aCoder
{
	[aCoder encodeInteger:(NSInteger)_count forKey:@"NS.count"];
	for (NSUInteger i = 0; i < _count; i++) {
		[aCoder encodeObject:_keys[i] forKey:[NSString stringWithFormat:@"NS.key.%lu", i]];
		[aCoder encodeObject:_vals[i] forKey:[NSString stringWithFormat:@"NS.object.%lu", i]];
	}
}

- (id)initWithCoder:(NSCoder *)aDecoder
{
	NSUInteger n = (NSUInteger)[aDecoder decodeIntegerForKey:@"NS.count"];
	for (NSUInteger i = 0; i < n; i++)
		dict_set(self, [aDecoder decodeObjectForKey:[NSString stringWithFormat:@"NS.object.%lu", i]],
		         [aDecoder decodeObjectForKey:[NSString stringWithFormat:@"NS.key.%lu", i]]);
	return self;
}

@end

@implementation NSMutableDictionary

- (void)setObject:(id)anObject forKey:(id)aKey { dict_set(self, anObject, aKey); }
- (void)setValue:(id)value forKey:(NSString *)key { if (value) dict_set(self, value, key); else dict_remove(self, key); }
- (void)removeObjectForKey:(id)aKey { dict_remove(self, aKey); }

- (void)removeAllObjects
{
	while (_count) dict_remove(self, _keys[_count - 1]);
}

- (void)removeObjectsForKeys:(NSArray *)keyArray
{
	NSUInteger n = [keyArray count];
	for (NSUInteger i = 0; i < n; i++) dict_remove(self, [keyArray objectAtIndex:i]);
}

- (void)addEntriesFromDictionary:(NSDictionary *)otherDictionary
{
	for (NSUInteger i = 0; i < otherDictionary->_count; i++)
		dict_set(self, otherDictionary->_vals[i], otherDictionary->_keys[i]);
}

- (void)setDictionary:(NSDictionary *)otherDictionary
{
	NSDictionary *copy = [[NSDictionary alloc] initWithDictionary:otherDictionary];
	[self removeAllObjects];
	[self addEntriesFromDictionary:copy];
	[copy release];
}

@end

/* ---- NSSet ------------------------------------------------------------- */

@implementation NSSet

+ (id)alloc
{
	if (self == [NSSet class]) return [NSMutableSet alloc];
	return [super alloc];
}

+ (id)set { return [[[self alloc] init] autorelease]; }
+ (id)setWithCapacity:(NSUInteger)numItems { return [[[self alloc] initWithCapacity:numItems] autorelease]; }
+ (id)setWithArray:(NSArray *)array { return [[[self alloc] initWithArray:array] autorelease]; }
+ (id)setWithSet:(NSSet *)set { return [[[self alloc] initWithArray:[set allObjects]] autorelease]; }

+ (id)setWithObject:(id)object
{
	NSSet *s = [self set];
	[(NSMutableSet *)s addObject:object];
	return s;
}

+ (id)setWithObjects:(id)firstObj, ...
{
	NSSet *s = [self set];
	va_list ap;
	va_start(ap, firstObj);
	for (id o = firstObj; o; o = va_arg(ap, id)) [(NSMutableSet *)s addObject:o];
	va_end(ap);
	return s;
}

- (id)init
{
	if (!_arr) _arr = [[NSMutableArray alloc] init];
	return self;
}

- (id)initWithCapacity:(NSUInteger)numItems { (void)numItems; return [self init]; }

- (id)initWithArray:(NSArray *)array
{
	self = [self init];
	NSUInteger n = [array count];
	for (NSUInteger i = 0; i < n; i++) [(NSMutableSet *)self addObject:[array objectAtIndex:i]];
	return self;
}

- (void)dealloc
{
	[_arr release];
	_arr = nil;
	[super dealloc];
}

- (NSUInteger)count { return [_arr count]; }

- (id)member:(id)object
{
	NSUInteger i = [_arr indexOfObject:object];
	return i == NSNotFound ? nil : [_arr objectAtIndex:i];
}

- (BOOL)containsObject:(id)anObject { return [self member:anObject] != nil; }
- (id)anyObject { return [_arr firstObject]; }
- (NSArray *)allObjects { return [NSArray arrayWithArray:_arr]; }
- (NSEnumerator *)objectEnumerator { return [_arr objectEnumerator]; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableSet alloc] initWithArray:_arr]; }
- (id)mutableCopyWithZone:(NSZone *)zone { (void)zone; return [[NSMutableSet alloc] initWithArray:_arr]; }

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)stackbuf count:(NSUInteger)len
{
	return [_arr countByEnumeratingWithState:state objects:stackbuf count:len];
}

@end

@implementation NSMutableSet

- (void)addObject:(id)object
{
	if (!_arr) [self init];
	if (![_arr containsObject:object]) [_arr addObject:object];
}

- (void)removeObject:(id)object { [_arr removeObject:object]; }
- (void)removeAllObjects { [_arr removeAllObjects]; }

- (void)unionSet:(NSSet *)otherSet
{
	for (id o in [otherSet allObjects]) [self addObject:o];
}

- (void)minusSet:(NSSet *)otherSet
{
	for (id o in [otherSet allObjects]) [self removeObject:o];
}

@end

/* ---- NSValue / NSNumber / NSNull --------------------------------------- */

@interface _RefGeomValue : NSValue {
@public
	char kind;
	CGRect r;
}
@end

@implementation NSValue
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
@end

@implementation _RefGeomValue
@end

@implementation NSValue (RefCGGeometry)
+ (NSValue *)valueWithCGPoint:(CGPoint)p { _RefGeomValue *v = [[[_RefGeomValue alloc] init] autorelease]; v->kind = 'p'; v->r.origin = p; return v; }
+ (NSValue *)valueWithCGSize:(CGSize)s { _RefGeomValue *v = [[[_RefGeomValue alloc] init] autorelease]; v->kind = 's'; v->r.size = s; return v; }
+ (NSValue *)valueWithCGRect:(CGRect)r { _RefGeomValue *v = [[[_RefGeomValue alloc] init] autorelease]; v->kind = 'r'; v->r = r; return v; }
- (CGPoint)CGPointValue { return ((_RefGeomValue *)self)->r.origin; }
- (CGSize)CGSizeValue { return ((_RefGeomValue *)self)->r.size; }
- (CGRect)CGRectValue { return ((_RefGeomValue *)self)->r; }
@end

@implementation NSNumber

static NSNumber *num_i(long long v) { NSNumber *n = [[[NSNumber alloc] init] autorelease]; n->_kind = 'i'; n->_i = v; n->_d = (double)v; return n; }

+ (NSNumber *)numberWithInt:(int)value { return num_i(value); }
+ (NSNumber *)numberWithUnsignedInt:(unsigned int)value { return num_i(value); }
+ (NSNumber *)numberWithInteger:(NSInteger)value { return num_i(value); }
+ (NSNumber *)numberWithUnsignedInteger:(NSUInteger)value { return num_i((long long)value); }
+ (NSNumber *)numberWithLong:(long)value { return num_i(value); }
+ (NSNumber *)numberWithLongLong:(long long)value { return num_i(value); }
+ (NSNumber *)numberWithChar:(char)value { return num_i(value); }
+ (NSNumber *)numberWithUnsignedChar:(unsigned char)value { return num_i(value); }
+ (NSNumber *)numberWithBool:(BOOL)value { NSNumber *n = num_i(value ? 1 : 0); n->_kind = 'B'; return n; }

+ (NSNumber *)numberWithFloat:(float)value
{
	NSNumber *n = [[[NSNumber alloc] init] autorelease];
	n->_kind = 'f'; n->_d = value; n->_i = (long long)value;
	return n;
}

+ (NSNumber *)numberWithDouble:(double)value
{
	NSNumber *n = [[[NSNumber alloc] init] autorelease];
	n->_kind = 'd'; n->_d = value; n->_i = (long long)value;
	return n;
}

static inline BOOL num_is_real(NSNumber *n) { return n->_kind == 'f' || n->_kind == 'd'; }

- (long long)longLongValue { return num_is_real(self) ? (long long)_d : _i; }
- (int)intValue { return (int)[self longLongValue]; }
- (unsigned int)unsignedIntValue { return (unsigned int)[self longLongValue]; }
- (NSInteger)integerValue { return (NSInteger)[self longLongValue]; }
- (NSUInteger)unsignedIntegerValue { return (NSUInteger)[self longLongValue]; }
- (long)longValue { return (long)[self longLongValue]; }
- (char)charValue { return (char)[self longLongValue]; }
- (unsigned char)unsignedCharValue { return (unsigned char)[self longLongValue]; }
- (double)doubleValue { return num_is_real(self) ? _d : (double)_i; }
- (float)floatValue { return (float)[self doubleValue]; }
- (BOOL)boolValue { return num_is_real(self) ? _d != 0 : _i != 0; }

- (NSString *)stringValue
{
	if (_kind == 'f') return [NSString stringWithFormat:@"%.7g", _d];
	if (_kind == 'd') return [NSString stringWithFormat:@"%.16g", _d];
	return [NSString stringWithFormat:@"%lld", _i];
}

- (NSString *)description { return [self stringValue]; }

- (NSComparisonResult)compare:(NSNumber *)otherNumber
{
	double a = [self doubleValue], b = [otherNumber doubleValue];
	return a < b ? NSOrderedAscending : a > b ? NSOrderedDescending : NSOrderedSame;
}

- (BOOL)isEqualToNumber:(NSNumber *)number { return [self compare:number] == NSOrderedSame; }
- (BOOL)isEqual:(id)object { return object == self || ([object isKindOfClass:[NSNumber class]] && [self isEqualToNumber:object]); }
- (NSUInteger)hash { return (NSUInteger)(long long)[self doubleValue]; }

@end

@implementation NSNull

static NSNull *the_null = nil;

+ (NSNull *)null
{
	if (!the_null) the_null = [[self alloc] init];
	return the_null;
}

- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return self; }
- (NSString *)description { return @"<null>"; }
- (void)encodeWithCoder:(NSCoder *)aCoder { (void)aCoder; }
- (id)initWithCoder:(NSCoder *)aDecoder { (void)aDecoder; [super dealloc]; return [NSNull null]; }

@end

/* ---- NSData ------------------------------------------------------------ */

@implementation NSData

+ (id)data { return [[[self alloc] init] autorelease]; }
+ (id)dataWithBytes:(const void *)bytes length:(NSUInteger)length { return [[[self alloc] initWithBytes:bytes length:length] autorelease]; }
+ (id)dataWithContentsOfFile:(NSString *)path { return [[[self alloc] initWithContentsOfFile:path] autorelease]; }
+ (id)dataWithContentsOfURL:(NSURL *)url { return [self dataWithContentsOfFile:[url path]]; }

- (id)initWithBytes:(const void *)bytes length:(NSUInteger)length
{
	_bytes = malloc(length + 1);
	if (length) memcpy(_bytes, bytes, length);
	_bytes[length] = 0;
	_length = length;
	return self;
}

- (id)initWithContentsOfFile:(NSString *)path
{
	FILE *f = path ? fopen([path UTF8String], "rb") : NULL;
	if (!f) { [self release]; return nil; }
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	_bytes = malloc((size_t)n + 1);
	if (fread(_bytes, 1, (size_t)n, f) != (size_t)n) { fclose(f); [self release]; return nil; }
	fclose(f);
	_bytes[n] = 0;
	_length = (NSUInteger)n;
	return self;
}

- (void)dealloc
{
	free(_bytes);
	_bytes = NULL;
	[super dealloc];
}

- (NSUInteger)length { return _length; }
- (const void *)bytes { return _bytes; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }

- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)useAuxiliaryFile
{
	(void)useAuxiliaryFile;
	FILE *f = fopen([path UTF8String], "wb");
	if (!f) return NO;
	BOOL ok = fwrite(_bytes, 1, _length, f) == _length;
	fclose(f);
	return ok;
}

@end
