/*
 * Saved games: what NSCoding, NSKeyedArchiver and NSKeyedUnarchiver do on iOS and ObjFW has nothing for.
 *
 * The file is text. A value is one of
 *
 *     int <n>   bool <0 or 1>   float <its 32 bits in hexadecimal>   nil   null
 *     str <bytes>, and the string on the next line
 *     obj <class> <n>, and n times: key <name>, and the value on the next line
 *
 * Arrays, dictionaries and numbers are objects by the names they have on iOS. Every port of the game writes these
 * files, so a game can be saved with one and continued with another.
 */
#import <ObjFW/ObjFW.h>

@class KeyedCoder;

/** An object that can be saved */
@protocol KeyedCoding <OFObject>
- (void)encodeWithCoder:(KeyedCoder *)coder;
- (id)initWithCoder:(KeyedCoder *)coder;
@end

/** The values of one object, while it is saved or loaded. A key that is not there is 0, NO or nil. */
@interface KeyedCoder : OFObject {
	OFMutableArray *_keys;
	OFMutableDictionary *_values;
}

- (void)encodeInt:(int)value forKey:(OFString *)key;
- (void)encodeBool:(BOOL)value forKey:(OFString *)key;
- (void)encodeFloat:(float)value forKey:(OFString *)key;
/* A KeyedCoding object, or an OFString, OFNumber with an int, OFNull, OFArray or OFDictionary with strings as keys. */
- (void)encodeObject:(id)value forKey:(OFString *)key;

- (int)decodeIntForKey:(OFString *)key;
- (BOOL)decodeBoolForKey:(OFString *)key;
- (float)decodeFloatForKey:(OFString *)key;
- (id)decodeObjectForKey:(OFString *)key;

@end

@interface KeyedArchiver : OFObject

+ (OFString *)archivedStringWithRootObject:(id<KeyedCoding>)object;
+ (void)archiveRootObject:(id<KeyedCoding>)object toFile:(OFString *)path;

@end

@interface KeyedUnarchiver : OFObject {
	OFArray *_lines;
	size_t _line;
	OFArray *_classes;
}

/* Objects are only made of these classes. nil is returned if there is no such file, and an exception thrown if it isn't
 * what the archiver writes. */
+ (id)unarchiveObjectWithFile:(OFString *)path classes:(OFArray *)classes;

@end
