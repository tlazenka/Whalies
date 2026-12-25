#import "Recording.h"
#import "AppDelegate.h"
#import "GameState.h"
#import "WhaleyScene.h"

#include <string.h>

@implementation Recording

@synthesize name = _name, line = _line, lineNumber = _lineNumber, refreshes = _refreshes;

- (id)initWithContentsOfFile:(OFString *)path {
	if ((self = [super init])) {
		OFFile *file = [OFFile fileWithPath:path mode:@"r"];

		_name = [[path.lastPathComponent componentsSeparatedByString:@"."].firstObject copy];
		_data = [[[OFGZIPStream streamWithStream:file mode:@"r"] readDataUntilEndOfStream] mutableCopy];
		[_data addItem:""];
		[_data addItem:""];
		_line = _data.items;
		_lineNumber = 1;
		for (char *c = _data.mutableItems; (c = strchr(c, '\n')) != NULL; c++)
			*c = 0;
		if (![self lineBeginsWith:"whaley-trace 1"])
			@throw [OFInvalidFormatException exception];
	}
	return self;
}

- (void)dealloc {
	[_name release];
	[_data release];
	[_app release];
	[_touch release];
	[super dealloc];
}

- (BOOL)lineBeginsWith:(const char *)start {
	return strncmp(_line, start, strlen(start)) == 0;
}

- (void)skipLine {
	if (*_line == 0)
		return;
	_line += strlen(_line) + 1;
	_lineNumber++;
}

- (void)fail {
	[OFStdErr writeFormat:@"%@: can't make sense of line %zu: %s\n", _name, _lineNumber, _line];
	@throw [OFInvalidFormatException exception];
}

- (void)prepare {
	OFMutableString *saved = nil;

	for (; strcmp(_line, "B") != 0; [self skipLine]) {
		if (*_line == 0)
			[self fail];
		sscanf(_line, "M screen %lfx%lf", &_screen.width, &_screen.height);
		sscanf(_line, "M entry level %ld %ld", &_level, &_mode);
		if ([self lineBeginsWith:"M save "])
			saved = [OFMutableString string];
		if ([self lineBeginsWith:"D "])
			[saved appendFormat:@"%s\n", _line + 2];
	}
	[saved writeToFile:[GameState makeSavePath]];
}

- (void)start {
	if (_level == 0) {
		_app = [[AppController alloc] init];
		[_app startOnScreen:_screen];
		[_app applicationWillEnterForeground];
		[_app applicationDidBecomeActive];
	}
	else {	/* past the app and its menu */
		CCDirector *director = [CCDirector sharedDirector];
		Level *level = [[GameState gameState].levels objectAtIndex:_level - 1];

		director.winSize = _screen;
		[director runWithScene:[Whaley scene:level withGameMode:_mode]];
		[director startAnimation];
	}
}

- (void)doTouch {
	CCTouchDispatcher *dispatcher = [CCDirector sharedDirector].touchDispatcher;
	CCPoint point;
	char kind;

	if (sscanf(_line, "I %c %lf %lf", &kind, &point.x, &point.y) != 3)
		[self fail];
	if (kind == 'b')
		_touch = [[CCTouch alloc] init];
	_touch.locationInView = point;
	switch (kind) {
	case 'b': [dispatcher touchBegan:_touch]; break;
	case 'm': [dispatcher touchMoved:_touch]; break;
	case 'e': [dispatcher touchEnded:_touch]; break;
	case 'c': [dispatcher touchCancelled:_touch]; break;
	default: [self fail];
	}
	if (kind == 'e' || kind == 'c') {
		[_touch release];
		_touch = nil;
	}
}

- (void)tellApp {
	if (strcmp(_line, "A resign") == 0)
		[_app applicationWillResignActive];
	else if (strcmp(_line, "A activate") == 0)
		[_app applicationDidBecomeActive];
	else if (strcmp(_line, "A background") == 0)
		[_app applicationDidEnterBackground];
	else if (strcmp(_line, "A foreground") == 0)
		[_app applicationWillEnterForeground];
	else if (strcmp(_line, "A timechange") == 0)
		[_app applicationSignificantTimeChange];
	else if (strcmp(_line, "A memwarn") == 0)
		[_app applicationDidReceiveMemoryWarning];
	else
		[self fail];
}

- (void)doStep {
	double time;

	switch (*_line) {
	case 'B':
		[self start];
		break;
	case 'V':
		if (sscanf(_line, "V %zu %lf", &_refreshes, &time) != 2)
			[self fail];
		[[CCDirector sharedDirector] displayDidRefresh:time];
		break;
	case 'I':
		[self doTouch];
		break;
	case 'A':
		[self tellApp];
		break;
	default:
		[self fail];
	}
	[self skipLine];
}

@end

static OFIRI *documents;

void makeDocuments(void)
{
	documents = [[[OFSystemInfo temporaryDirectoryIRI]
	    IRIByAppendingPathComponent:[@"whaley-" stringByAppendingString:[OFUUID UUID].UUIDString]
	                    isDirectory:YES] retain];
	[[OFFileManager defaultManager] createDirectoryAtIRI:documents];
	[GameState setDocumentsDirectory:documents.fileSystemRepresentation];
}

void removeDocuments(void)
{
	[[OFFileManager defaultManager] removeItemAtIRI:documents];
}
