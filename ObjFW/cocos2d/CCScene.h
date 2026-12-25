/*
 * CCScene, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "CCNode.h"

/** CCScene is a subclass of CCNode that is used only as an abstract concept.

 CCScene an CCNode are almost identical with the difference that CCScene has its
 anchor point (by default) at the center of the screen.

 For the moment CCScene has no other logic than that, but in future releases it might have
 additional logic.

 It is a good practice to use and CCScene as the parent of all your nodes.
*/
@interface CCScene : CCNode

/** initializes a node.
 The node will be created as "autorelease".
 */
-(id) init;
@end
