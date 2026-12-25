/*
 * The smallest program with this cocos2d and raylib: hello-raylib [FOLDER]
 *
 * A scene as in cocos2d's own project template, and the loop that UIKit has on a phone. There is nothing of the game in it
 * but a font and a picture, from FOLDER or ../Assets.
 */
#import "CCRaylibPainter.h"

@interface HelloWorld : CCLayer
@end

@implementation HelloWorld

-(id) init
{
	if( (self=[super init]) ) {
		CCSize size = [CCDirector sharedDirector].winSize;
		CCLabelBMFont *label = [CCLabelBMFont labelWithString:@"HELLO WORLD" fntFile:@"game_font.fnt"];
		CCSprite *frame = [CCSprite spriteWithFile:@"frame.png"];

		label.position = frame.position = ccp(size.width / 2, size.height / 2);
		frame.scale = 0.5f;
		[self addChild:frame];
		[self addChild:label];
		[frame runAction:[CCRepeatForever actionWithAction:[CCRotateBy actionWithDuration:4 angle:360]]];
	}
	return self;
}

@end

@interface HelloApp : OFObject <OFApplicationDelegate>
@end

OF_APPLICATION_DELEGATE(HelloApp)

@implementation HelloApp

-(void) applicationDidFinishLaunching:(OFNotification *)notification
{
	OFString *folder = [OFApplication arguments].firstObject;
	CCDirector *director = [CCDirector sharedDirector];
	CCScene *scene = [CCScene node];

	[CCFileUtils sharedFileUtils].resourcePath = folder != nil ? folder : @"../Assets";
	director.winSize = CCSizeMake(320, 480);

	InitWindow(director.winSize.width, director.winSize.height, "Hello");
	SetTargetFPS(60);
	CCRaylibPainter *painter = [[CCRaylibPainter alloc] initWithSize:director.winSize];

	[scene addChild:[HelloWorld node]];
	[director runWithScene:scene];
	[director startAnimation];
	while( ! WindowShouldClose() )
		@autoreleasepool {
			[director displayDidRefresh:GetTime()];
			[painter paint:director.drawList];
			BeginDrawing();
			[painter show];
			EndDrawing();
		}

	[painter release];
	CloseWindow();
	[OFApplication terminate];
}

@end
