/*
 * What rlgl.h wants to know of extensions of OpenGL ES 2. gles.c has two of them, which add no function: GL_OES_texture_npot and GL_OES_depth24.
 */
#ifndef WHALEY_GL2EXT_H
#define WHALEY_GL2EXT_H

#include "gl2.h"

#define GL_DEPTH_COMPONENT24_OES 0x81A6
#define GL_DEPTH_COMPONENT32_OES 0x81A7
#define GL_HALF_FLOAT_OES 0x8D61

/* These it has pointers for, which stay NULL. */
typedef void (*PFNGLGENVERTEXARRAYSOESPROC)(GLsizei n, GLuint *arrays);
typedef void (*PFNGLBINDVERTEXARRAYOESPROC)(GLuint array);
typedef void (*PFNGLDELETEVERTEXARRAYSOESPROC)(GLsizei n, const GLuint *arrays);
typedef void (*PFNGLDRAWARRAYSINSTANCEDEXTPROC)(GLenum shape, GLint first, GLsizei count, GLsizei instances);
typedef void (*PFNGLDRAWELEMENTSINSTANCEDEXTPROC)(GLenum shape, GLsizei count, GLenum type, const void *indices, GLsizei instances);
typedef void (*PFNGLVERTEXATTRIBDIVISOREXTPROC)(GLuint index, GLuint divisor);

#endif
