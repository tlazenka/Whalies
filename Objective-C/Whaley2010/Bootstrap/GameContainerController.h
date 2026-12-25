#import <UIKit/UIKit.h>

// Shows the director's view as large as fits between the notch and the home indicator. The view is enlarged by its
// transform and keeps its size in points, which is the size of the game's world on screen.
@interface GameContainerController : UIViewController
{
	UIViewController *director_;
	CGSize screen_;
}

- (id)initWithDirector:(UIViewController *)director;

@end
