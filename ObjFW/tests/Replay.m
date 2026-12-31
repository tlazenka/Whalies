/*
 * Plays a recording of the original game (Recording.h) on this port: is everything the same?
 *
 *     replay [--resources=DIR] [--pictures=FILE] [--out=FILE] RECORDING.trace.gz
 *
 * What comes of each step has to be what the recording has, line by line. It stops at the first difference; with --out
 * it plays on, and writes down what this port does.
 *
 * The recordings have no pictures. The C port, which has played them all too, has a digest of all that it draws: that is
 * the last column of the file for --pictures, Recordings/pictures.txt.
 */
#import "cocos2d.h"
#import "KeyedArchiver.h"
#import "Level.h"
#import "Recording.h"
#import "Replay.h"

#include "State.h"

#include <string.h>

@interface Replay : OFObject <OFApplicationDelegate>
@end

OF_APPLICATION_DELEGATE(Replay)

static Recording *recording;
static size_t framesDrawn;

/* ---- what comes of a step ----------------------------------------------- */

static char step[256];
static BOOL isDifferent;
static FILE *out;

/* What the port has done: that has to be the next line of the recording. */
static void compare(const char *format, ...)
{
	static char line[4096];
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(line, sizeof(line), format, arguments);
	va_end(arguments);
	if (out != NULL)
		fprintf(out, "%s\n", line);
	if (strcmp(line, recording.line) != 0 && !isDifferent) {
		isDifferent = YES;
		[OFStdErr writeFormat:@"%@: different after \"%s\"\n    recorded, line %zu: %s\n    done:%*s%s\n",
		    recording.name, step, recording.lineNumber, recording.line,
		    (int)[OFString stringWithFormat:@"%zu", recording.lineNumber].length + 11, "", line];
		if (out == NULL)
			exit(1);
	}
	[recording skipLine];
}

/* Sounds and saved games come at the end of the step they are in. */
static OFMutableArray *events;

void writeEvent(const char *format, ...)
{
	char event[512];
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(event, sizeof(event), format, arguments);
	va_end(arguments);
	[events addObject:[OFString stringWithUTF8String:event]];
}

/* The recordings go by the length and the digest of a saved game. This takes the place of the method of KeyedArchiver,
 * and calls it. */
static void (*archive)(Class self, SEL cmd, id object, OFString *path);

@interface RecordingArchiver : KeyedArchiver
@end

@implementation RecordingArchiver

+ (void)archiveRootObject:(id<KeyedCoding>)object toFile:(OFString *)path {
	const char *text = [self archivedStringWithRootObject:object].UTF8String;
	uint64_t digest = 14695981039346656037ULL;

	for (const char *c = text; *c != 0; c++)
		digest = (digest ^ (unsigned char)*c) * 1099511628211ULL;
	writeEvent("save %zu %016llx", strlen(text), (unsigned long long)digest);
	archive(self, _cmd, object, path);
}

@end

/* ---- pictures ----------------------------------------------------------- */

static uint64_t pictures;

static void mix(uint64_t word)
{
	pictures = (pictures ^ word) * 1099511628211ULL;
	pictures ^= pictures >> 32;
}

static void mixIntegers(uint32_t high, uint32_t low)
{
	mix((uint64_t)high << 32 | low);
}

static void mixFloats(float high, float low)
{
	uint32_t bits[2];

	memcpy(&bits[0], &high, 4);
	memcpy(&bits[1], &low, 4);
	mixIntegers(bits[0], bits[1]);
}

static void mixDouble(double value)
{
	uint64_t bits;

	memcpy(&bits, &value, 8);
	mix(bits);
}

/* What fold_things() of C/tests/replay.c does with the C port's drawings */
static void mixDraw(const CCDraw *d)
{
	mix(d->kind);
	if (d->texture != nil)
		for (const char *c = d->texture.path.lastPathComponent.UTF8String; *c != 0; c++)
			mix((unsigned char)*c);
	mixFloats(d->sourceX, d->sourceY);
	mixFloats(d->sourceWidth, d->sourceHeight);
	mixFloats(d->x, d->y);
	mixFloats(d->width, d->height);
	mixDouble(d->transform.a);
	mixDouble(d->transform.b);
	mixDouble(d->transform.c);
	mixDouble(d->transform.d);
	mixDouble(d->transform.tx);
	mixDouble(d->transform.ty);
	mixIntegers((uint32_t)d->color.r << 24 | (uint32_t)d->color.g << 16 | (uint32_t)d->color.b << 8 | d->color.a,
	    (d->flipX ? 1 : 0) | (d->flipY ? 2 : 0) | (d->additive ? 4 : 0));

	if (d->kind == kCCDrawTiles) {
		CCTMXLayer *layer = (CCTMXLayer *)d->node;
		size_t columns = layer.layerSize.width, rows = layer.layerSize.height;

		mixIntegers((uint32_t)columns, (uint32_t)rows);
		for (size_t row = 0; row < rows; row++)
			for (size_t column = 0; column < columns; column++)
				mix([layer drawnGIDAtColumn:column row:row]);
	}
	if (d->kind == kCCDrawGridBegin) {
		size_t columns = d->grid.gridSize.width, rows = d->grid.gridSize.height;

		mixIntegers((uint32_t)columns, (uint32_t)rows);
		for (size_t i = 0; i < columns * rows; i++)
			mix([d->grid isTileOn:i]);
	}
}

static void addPicture(CCDrawList *list)
{
	for (size_t i = 0; i < list.count; i++)
		mixDraw(&list.draws[i]);
	mix(list.count);
}

static void comparePictures(OFString *path)
{
	OFString *drawn = [OFString stringWithFormat:@"%zu %016llx", framesDrawn, (unsigned long long)pictures];
	OFString *recorded = @"none";

	for (OFString *line in [[OFString stringWithContentsOfFile:path] componentsSeparatedByString:@"\n"]) {
		OFArray *words = [line componentsSeparatedByString:@" " options:OFStringSkipEmptyComponents];

		if (words.count == 5 && [[words objectAtIndex:0] isEqual:recording.name])
			recorded = [OFString stringWithFormat:@"%@ %@", [words objectAtIndex:1], [words objectAtIndex:4]];
	}
	if (![recorded isEqual:drawn]) {
		isDifferent = YES;
		[OFStdErr writeFormat:@"%@: other pictures: %@ on record, %@ drawn\n", recording.name, recorded, drawn];
	}
}

/* ---- the recording ------------------------------------------------------ */

/* Writes what has come of a step. */
static void endStep(void)
{
	CCDirector *director = [CCDirector sharedDirector];
	BOOL hasDrawn = director.totalFrames > framesDrawn;

	for (OFString *event in events)
		compare("O %s", event.UTF8String);
	[events removeAllObjects];
	if (hasDrawn) {
		compare("F %zu %.17g", framesDrawn++, director.deltaTime);
		addPicture(director.drawList);
	}
	if (hasDrawn || step[0] != 'V') {
		putEverything();
		endState(compare);
	}
	if ([recording lineBeginsWith:"O "] || [recording lineBeginsWith:"F "] || [recording lineBeginsWith:"S "])
		compare("(nothing more)");
}

static void play(void)
{
	/* the names that four of the levels had when the recordings were made */
	[Level setName:@"DRYDOCK AT LIVERPOOL" ofLevel:1];
	[Level setName:@"LIFE LINE" ofLevel:2];
	[Level setName:@"HMS CALCUTTA" ofLevel:3];
	[Level setName:@"LA BELLE DAME" ofLevel:5];

	[recording prepare];
	while (![recording lineBeginsWith:"END"]) {
		snprintf(step, sizeof(step), "%s", recording.line);
		if (out != NULL)
			fprintf(out, "%s\n", step);
		@autoreleasepool {
			[recording doStep];
		}
		@autoreleasepool {
			endStep();
		}
	}
	compare("END %zu frames %zu vsyncs", framesDrawn, recording.refreshes);
}

@implementation Replay

- (void)applicationDidFinishLaunching:(OFNotification *)notification {
	OFString *resources, *picturesPath, *outPath;
	const OFOptionsParserOption options[] = {
		{ 'r', @"resources", 1, NULL, &resources },
		{ 'p', @"pictures", 1, NULL, &picturesPath },
		{ 'o', @"out", 1, NULL, &outPath },
		{ '\0', nil, 0, NULL, NULL }
	};
	OFOptionsParser *parser = [OFOptionsParser parserWithOptions:options];

	while ([parser nextOption] != '\0');
	if (parser.remainingArguments.count != 1) {
		[OFStdErr writeLine:@"usage: replay [--resources=DIR] [--pictures=FILE] [--out=FILE] RECORDING.trace.gz"];
		[OFApplication terminateWithStatus:2];
	}
	if (outPath != nil && (out = fopen(outPath.UTF8String, "w")) == NULL) {
		[OFStdErr writeFormat:@"can't write %@\n", outPath];
		[OFApplication terminateWithStatus:2];
	}

	[CCFileUtils sharedFileUtils].resourcePath = resources != nil ? resources : @"../Assets";
	archive = (void (*)(Class, SEL, id, OFString *))[KeyedArchiver replaceClassMethod:@selector(archiveRootObject:toFile:)
	                                                              withMethodFromClass:[RecordingArchiver class]];
	events = [[OFMutableArray alloc] init];
	recording = [[Recording alloc] initWithContentsOfFile:parser.remainingArguments.firstObject];
	makeDocuments();
	play();
	removeDocuments();

	if (picturesPath != nil)
		comparePictures(picturesPath);
	if (!isDifferent)
		[OFStdOut writeFormat:@"same       %@ (%zu frames, pictures %016llx)\n",
		    recording.name, framesDrawn, (unsigned long long)pictures];
	[OFApplication terminateWithStatus:isDifferent];
}

@end
