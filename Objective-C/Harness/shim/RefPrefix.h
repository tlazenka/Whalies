/* Reference harness: what Whaley/Prefix.pch gives every source file on iOS. */
#import <Availability.h>
#import <TargetConditionals.h>
#ifdef __OBJC__
#import <UIKit/UIKit.h>
#import <Foundation/Foundation.h>
#endif
