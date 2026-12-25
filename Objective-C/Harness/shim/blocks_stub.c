/*
 * Reference harness: the two class symbols the compiler references for
 * block literals.  The harness only ever calls stack blocks directly
 * (CCFileUtils' dispatch_once and CCTextureAtlas' VAO setup), so no block
 * is ever copied and no real blocks runtime is needed.
 */
#include <stdio.h>
#include <stdlib.h>

void *_NSConcreteStackBlock[32];
void *_NSConcreteGlobalBlock[32];

void *_Block_copy(const void *block)
{
	(void)block;
	fprintf(stderr, "reference harness: _Block_copy is not supported\n");
	abort();
}

void _Block_release(const void *block) { (void)block; }
void _Block_object_assign(void *dest, const void *src, const int flags) { (void)flags; *(const void **)dest = src; }
void _Block_object_dispose(const void *object, const int flags) { (void)object; (void)flags; }
