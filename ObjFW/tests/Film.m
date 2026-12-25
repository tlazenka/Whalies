/*
 * Plays a recording of the original game (Recording.h) and takes pictures: what does the game look like?
 *
 *     film [--resources=DIR] [--every=N] [--out=DIR] [--like=DIR] RECORDING.trace.gz
 *
 * Every Nth frame (every 60th if it isn't said) becomes a file: DIR/frame_00060.png. With --like the pictures are compared
 * with those of the same names in another folder, by their red, green and blue. The C version makes such files, too:
 *
 *     gray-whale-c-raylib --resources DIR --look 2010 --trace RECORDING.trace --shots DIR --shot-every N
 *
 * There are two of this program: film paints with SDL, and film-raylib with raylib. Neither needs a display. SDL is told so
 * with SDL_VIDEO_DRIVER=offscreen, and SDL_RENDER_DRIVER=software if there is no OpenGL either; raylib is built for it, with
 * PLATFORM=Memory.
 */
#import "Film.h"
#import "Recording.h"

@interface Film : OFObject <OFApplicationDelegate>
@end

OF_APPLICATION_DELEGATE(Film)

void writeEvent(const char *format, ...)
{
	(void)format;
}

/* How far apart two pictures are on average, in steps of 0 to 255 */
static double difference(OFData *a, OFData *b)
{
	const uint8_t *p = a.items, *q = b.items;
	uint64_t sum = 0;

	if (a.count != b.count)
		return 255;
	for (size_t i = 0; i < a.count; i++)
		sum += abs(p[i] - q[i]);
	return (double)sum / a.count;
}

@implementation Film

- (void)applicationDidFinishLaunching:(OFNotification *)notification {
	OFString *resources, *every, *out, *like;
	const OFOptionsParserOption options[] = {
		{ 'r', @"resources", 1, NULL, &resources },
		{ 'e', @"every", 1, NULL, &every },
		{ 'o', @"out", 1, NULL, &out },
		{ 'l', @"like", 1, NULL, &like },
		{ '\0', nil, 0, NULL, NULL }
	};
	OFOptionsParser *parser = [OFOptionsParser parserWithOptions:options];

	while ([parser nextOption] != '\0');
	if (parser.remainingArguments.count != 1 || (out == nil && like == nil)) {
		[OFStdErr writeLine:@"usage: film [--resources=DIR] [--every=N] [--out=DIR] [--like=DIR] RECORDING.trace.gz"];
		[OFApplication terminateWithStatus:2];
	}

	size_t interval = every != nil ? (size_t)[every unsignedLongLongValue] : 60;
	CCDirector *director = [CCDirector sharedDirector];
	Recording *recording = [[Recording alloc] initWithContentsOfFile:parser.remainingArguments.firstObject];
	size_t frames = 0, pictures = 0, others = 0;
	double sum = 0, most = 0;
	OFString *farthest = nil;

	[CCFileUtils sharedFileUtils].resourcePath = resources != nil ? resources : @"../Assets";
	if (out != nil)
		[[OFFileManager defaultManager] createDirectoryAtPath:out createParents:YES];
	makeDocuments();
	[recording prepare];
	while (![recording lineBeginsWith:"END"]) {
		@autoreleasepool {
			if ([recording lineBeginsWith:"O "] || [recording lineBeginsWith:"F "] || [recording lineBeginsWith:"S "]) {
				[recording skipLine];
				continue;
			}
			[recording doStep];
			if (director.totalFrames == frames)
				continue;
			if (frames == 0)
				beginPainting(director.winSize);
			if (frames++ % interval != 0)
				continue;

			OFString *file = [OFString stringWithFormat:@"frame_%05zu.png", frames - 1];
			OFData *picture = paintPicture(director.drawList);

			pictures++;
			if (out != nil)
				writePicture(picture, [out stringByAppendingPathComponent:file]);
			if (like != nil) {
				double apart = difference(picture, readPicture([like stringByAppendingPathComponent:file]));

				sum += apart;
				if (apart > 0)
					others++;
				if (apart > most) {
					most = apart;
					[farthest release];
					farthest = [file copy];
				}
			}
		}
	}
	removeDocuments();

	[OFStdOut writeFormat:@"%@: %zu pictures by %@", recording.name, pictures, endPainting()];
	if (others > 0)
		[OFStdOut writeFormat:@", %zu of them not the same as in %@. The difference is %.3f of 255 on average, and %.3f in %@\n",
		    others, like, sum / pictures, most, farthest];
	else
		[OFStdOut writeFormat:like != nil ? @", the same as in %@\n" : @"\n", like];
	[OFApplication terminateWithStatus:others > 0];
}

@end
