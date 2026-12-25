#ifndef REF_GLES2_EXT_H
#define REF_GLES2_EXT_H
#include <OpenGLES/ES2/gl.h>
#define GL_WRITE_ONLY_OES 0x88B9
#define GL_DEPTH_COMPONENT24_OES 0x81A6
#define GL_DEPTH24_STENCIL8_OES 0x88F0
#define GL_MAX_SAMPLES_APPLE 0x8D57
#define GL_RENDERBUFFER_SAMPLES_APPLE 0x8CAB
#define GL_READ_FRAMEBUFFER_APPLE 0x8CA8
#define GL_DRAW_FRAMEBUFFER_APPLE 0x8CA9
#define GL_BGRA 0x80E1
#define GL_BGRA_EXT 0x80E1
#define GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG 0x8C00
#define GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG 0x8C01
#define GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG 0x8C02
#define GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG 0x8C03
#define GL_VERTEX_ARRAY_BINDING_OES 0x85B5
void *glMapBufferOES(GLenum target, GLenum access);
GLboolean glUnmapBufferOES(GLenum target);
void glBindVertexArrayOES(GLuint array);
void glDeleteVertexArraysOES(GLsizei n, const GLuint *arrays);
void glGenVertexArraysOES(GLsizei n, GLuint *arrays);
void glDiscardFramebufferEXT(GLenum target, GLsizei numAttachments, const GLenum *attachments);
void glRenderbufferStorageMultisampleAPPLE(GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height);
void glResolveMultisampleFramebufferAPPLE(void);
#endif
