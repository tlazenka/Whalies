/* What a test wants to know of the GPU in memory */
#ifndef WHALEY_GPU_MEMORY_H
#define WHALEY_GPU_MEMORY_H

#include <stddef.h>

typedef struct { long textures, buffers, passes, draws, shown; size_t memory; } gpu_counts;       /* the first two are how many there are now */
gpu_counts gpu_counted(void);

#endif
