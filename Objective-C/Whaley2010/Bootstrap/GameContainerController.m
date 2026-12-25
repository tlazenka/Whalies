#import "GameContainerController.h"

@implementation GameContainerController

- (id)initWithDirector:(UIViewController *)director
{
	if( (self = [super init]) ) {
		director_ = [director retain];
		screen_ = director.view.bounds.size;
	}
	return self;
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	self.view.backgroundColor = [UIColor blackColor];
	[self addChildViewController:director_];
	[self.view addSubview:director_.view];
	[director_ didMoveToParentViewController:self];
}

// Called again when the window or its safe area changes (an iPad does both).
- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	CGRect room = UIEdgeInsetsInsetRect(self.view.bounds, self.view.safeAreaInsets);
	CGFloat scale = MIN(room.size.width / screen_.width, room.size.height / screen_.height);
	if( ! (scale > 0) )
		return;
	director_.view.transform = CGAffineTransformMakeScale(scale, scale);
	director_.view.center = CGPointMake(CGRectGetMidX(room), CGRectGetMidY(room));
}

- (BOOL)prefersStatusBarHidden
{
	return YES;
}

- (BOOL)prefersHomeIndicatorAutoHidden
{
	return YES;
}

// Bubbles are placed and dragged near the bottom of the screen: the first swipe up there is the game's.
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures
{
	return UIRectEdgeBottom;
}

- (void)dealloc
{
	[director_ release];
	[super dealloc];
}

@end
