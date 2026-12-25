#import "KeyedArchiver.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* What stands for nil among the values of a coder */
static OFString *const NilValue = @"nil";

@interface KeyedCoder ()
@property (nonatomic, readonly) OFMutableArray *keys;
@property (nonatomic, readonly) OFMutableDictionary *values;
- (void)setValue:(id)value forEncodedKey:(OFString *)key;
@end

/* An object in the file: its class, and its values as they are written there. */
@interface EncodedObject : OFObject {
@public
	OFString *_className;
	KeyedCoder *_coder;
}
@end

@implementation EncodedObject

- (void)dealloc {
	[_className release];
	[_coder release];
	[super dealloc];
}

@end

@implementation KeyedCoder

@synthesize keys = _keys, values = _values;

- (id)init {
	if ((self = [super init])) {
		_keys = [[OFMutableArray alloc] init];
		_values = [[OFMutableDictionary alloc] init];
	}
	return self;
}

- (void)dealloc {
	[_keys release];
	[_values release];
	[super dealloc];
}

- (void)setValue:(id)value forEncodedKey:(OFString *)key {
	[_keys addObject:key];
	[_values setObject:value forKey:key];
}

/* Numbers are kept as the line that is written for them. */

- (void)encodeInt:(int)value forKey:(OFString *)key {
	[self setValue:[OFString stringWithFormat:@"int %d", value] forEncodedKey:key];
}

- (void)encodeBool:(BOOL)value forKey:(OFString *)key {
	[self setValue:[OFString stringWithFormat:@"bool %d", value] forEncodedKey:key];
}

- (void)encodeFloat:(float)value forKey:(OFString *)key {
	uint32_t bits;

	memcpy(&bits, &value, sizeof(bits));
	[self setValue:[OFString stringWithFormat:@"float %08" PRIx32, bits] forEncodedKey:key];
}

- (void)encodeObject:(id)value forKey:(OFString *)key {
	if (value == nil) {
		[self setValue:NilValue forEncodedKey:key];
		return;
	}
	if (value == [OFNull null]) {
		[self setValue:value forEncodedKey:key];
		return;
	}
	if ([value isKindOfClass:[OFString class]]) {
		[self setValue:[OFString stringWithFormat:@"str %zu\n%@", [value UTF8StringLength], value] forEncodedKey:key];
		return;
	}

	EncodedObject *object = [[[EncodedObject alloc] init] autorelease];
	KeyedCoder *coder = object->_coder = [[KeyedCoder alloc] init];

	if ([value isKindOfClass:[OFNumber class]]) {
		object->_className = @"NSNumber";
		[coder encodeInt:[value intValue] forKey:@"v"];
	}
	else if ([value isKindOfClass:[OFArray class]]) {
		int i = 0;

		object->_className = @"NSMutableArray";
		[coder encodeInt:(int)[(OFArray *)value count] forKey:@"NS.count"];
		for (id item in value)
			[coder encodeObject:item forKey:[OFString stringWithFormat:@"NS.object.%d", i++]];
	}
	else if ([value isKindOfClass:[OFDictionary class]]) {
		int i = 0;

		object->_className = @"NSMutableDictionary";
		[coder encodeInt:(int)[(OFDictionary *)value count] forKey:@"NS.count"];
		/* A dictionary's own order is another one each time the game starts. */
		for (OFString *itemKey in [[value allKeys] sortedArray]) {
			[coder encodeObject:itemKey forKey:[OFString stringWithFormat:@"NS.key.%d", i]];
			[coder encodeObject:[value objectForKey:itemKey] forKey:[OFString stringWithFormat:@"NS.object.%d", i++]];
		}
	}
	else {
		object->_className = [[value className] copy];
		[value encodeWithCoder:coder];
	}
	[self setValue:object forEncodedKey:key];
}

/* When loading, the values are numbers and finished objects. */

- (int)decodeIntForKey:(OFString *)key {
	return [[_values objectForKey:key] intValue];
}

- (BOOL)decodeBoolForKey:(OFString *)key {
	return [[_values objectForKey:key] intValue] != 0;
}

- (float)decodeFloatForKey:(OFString *)key {
	return [[_values objectForKey:key] floatValue];
}

- (id)decodeObjectForKey:(OFString *)key {
	id value = [_values objectForKey:key];

	return value == NilValue ? nil : value;
}

@end

@implementation KeyedArchiver

static void appendValue(OFMutableString *string, id value) {
	if (value == [OFNull null])
		[string appendString:@"null\n"];
	else if ([value isKindOfClass:[OFString class]])
		[string appendFormat:@"%@\n", value];
	else {
		EncodedObject *object = value;

		[string appendFormat:@"obj %@ %zu\n", object->_className, object->_coder.keys.count];
		for (OFString *key in object->_coder.keys) {
			[string appendFormat:@"key %@\n", key];
			appendValue(string, [object->_coder.values objectForKey:key]);
		}
	}
}

+ (OFString *)archivedStringWithRootObject:(id<KeyedCoding>)object {
	KeyedCoder *root = [[[KeyedCoder alloc] init] autorelease];
	OFMutableString *string = [OFMutableString string];

	[root encodeObject:object forKey:@""];
	appendValue(string, [root.values objectForKey:@""]);
	return string;
}

+ (void)archiveRootObject:(id<KeyedCoding>)object toFile:(OFString *)path {
	OFString *newPath = [path stringByAppendingString:@".new"];

	/* Beside the old file and then in its place, so that there always is a whole one. That takes C's rename(), as
	 * ObjFW doesn't move a file over another one. */
	[[self archivedStringWithRootObject:object] writeToFile:newPath];
	if (rename(newPath.UTF8String, path.UTF8String) != 0) {
		/* Nor does Windows. */
		[[OFFileManager defaultManager] removeItemAtPath:path];
		[[OFFileManager defaultManager] moveItemAtPath:newPath toPath:path];
	}
}

@end

@implementation KeyedUnarchiver

- (id)initWithString:(OFString *)string classes:(OFArray *)classes {
	if ((self = [super init])) {
		_lines = [[string componentsSeparatedByString:@"\n"] retain];
		_classes = [classes copy];
	}
	return self;
}

- (void)dealloc {
	[_lines release];
	[_classes release];
	[super dealloc];
}

- (OFString *)nextLine {
	if (_line >= _lines.count)
		@throw [OFInvalidFormatException exception];
	return [_lines objectAtIndex:_line++];
}

- (id)readValue {
	OFArray *words = [[self nextLine] componentsSeparatedByString:@" "];
	OFString *kind = words.firstObject;

	if ([kind isEqual:@"nil"])
		return NilValue;
	if ([kind isEqual:@"null"])
		return [OFNull null];
	if (words.count < 2)
		@throw [OFInvalidFormatException exception];

	OFString *argument = [words objectAtIndex:1];

	if ([kind isEqual:@"int"] || [kind isEqual:@"bool"])
		return [OFNumber numberWithInt:[argument intValue]];
	if ([kind isEqual:@"float"]) {
		uint32_t bits = [argument unsignedIntValueWithBase:16];
		float value;

		memcpy(&value, &bits, sizeof(value));
		return [OFNumber numberWithFloat:value];
	}
	if ([kind isEqual:@"str"])
		return [self readStringOfLength:(size_t)[argument unsignedLongLongValue]];
	if ([kind isEqual:@"obj"] && words.count == 3)
		return [self readObjectOfClass:argument count:(size_t)[[words objectAtIndex:2] unsignedLongLongValue]];
	@throw [OFInvalidFormatException exception];
}

- (OFString *)readStringOfLength:(size_t)length {
	OFMutableString *string = [OFMutableString stringWithString:[self nextLine]];

	/* It may have line breaks. */
	while (string.UTF8StringLength < length)
		[string appendFormat:@"\n%@", [self nextLine]];
	if (string.UTF8StringLength != length)
		@throw [OFInvalidFormatException exception];
	return string;
}

- (id)readObjectOfClass:(OFString *)className count:(size_t)count {
	KeyedCoder *coder = [[[KeyedCoder alloc] init] autorelease];

	for (size_t i = 0; i < count; i++) {
		OFString *line = [self nextLine];

		if (![line hasPrefix:@"key "])
			@throw [OFInvalidFormatException exception];
		[coder setValue:[self readValue] forEncodedKey:[line substringFromIndex:4]];
	}

	if ([className isEqual:@"NSNumber"])
		return [OFNumber numberWithInt:[coder decodeIntForKey:@"v"]];

	int items = [coder decodeIntForKey:@"NS.count"];

	if ([className isEqual:@"NSMutableArray"]) {
		OFMutableArray *array = [OFMutableArray array];

		for (int i = 0; i < items; i++)
			[array addObject:[coder decodeObjectForKey:[OFString stringWithFormat:@"NS.object.%d", i]]];
		return array;
	}
	if ([className isEqual:@"NSMutableDictionary"]) {
		OFMutableDictionary *dictionary = [OFMutableDictionary dictionary];

		for (int i = 0; i < items; i++)
			[dictionary setObject:[coder decodeObjectForKey:[OFString stringWithFormat:@"NS.object.%d", i]]
			               forKey:[coder decodeObjectForKey:[OFString stringWithFormat:@"NS.key.%d", i]]];
		return dictionary;
	}

	/* Not objc_lookUpClass(): the name comes from a file, and ObjFW's runtime also goes by the address of the name,
	 * which another one may have had before. */
	for (Class class in _classes)
		if ([className isEqual:[class className]])
			return [[[class alloc] initWithCoder:coder] autorelease];
	@throw [OFInvalidFormatException exception];
}

+ (id)unarchiveObjectWithFile:(OFString *)path classes:(OFArray *)classes {
	if (![[OFFileManager defaultManager] fileExistsAtPath:path])
		return nil;

	KeyedUnarchiver *unarchiver = [[[self alloc] initWithString:[OFString stringWithContentsOfFile:path]
	                                                    classes:classes] autorelease];
	id value = [unarchiver readValue];

	return value == NilValue ? nil : value;
}

@end
