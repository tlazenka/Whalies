/* What the app around a game does with Metal's side of gpu.h */
#ifndef WHALEY_GPU_METAL_H
#define WHALEY_GPU_METAL_H

#import <QuartzCore/CAMetalLayer.h>

void gpu_layer(CAMetalLayer *layer);               /* What is on the screen is seen there. */
void gpu_settle(void);                             /* All that was drawn is on its way to the GPU. An app has to wait for that before it goes to the background. */

#endif
