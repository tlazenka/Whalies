/*
 * What Film.m has its pictures painted with: FilmSDL.m or FilmRaylib.m. A picture here is its pixels, row by row from the
 * top, with a byte each for red, green and blue.
 */
#import "cocos2d.h"

/* Before the first picture, for a screen of this size */
void beginPainting(CCSize screen);
OFData *paintPicture(CCDrawList *list);
/* After the last. Returns the name of what has painted them. */
OFString *endPainting(void);

void writePicture(OFData *pixels, OFString *path);
/* nil if there is no such file */
OFData *readPicture(OFString *path);
