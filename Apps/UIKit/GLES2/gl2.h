/*
 * OpenGL ES 2, as far as raylib takes it. gles.c does it, and there is no other here: a Mac with Catalyst has no OpenGL ES, and on an iPhone it
 * is deprecated. rlgl.h includes this as <GLES2/gl2.h>.
 *
 * The numbers are those of the specification. tests/gles_test.c holds them to the ones that raylib brings along for other platforms.
 */
#ifndef WHALEY_GL2_H
#define WHALEY_GL2_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void GLvoid;
typedef char GLchar;
typedef unsigned char GLboolean, GLubyte;
typedef unsigned short GLushort;
typedef int GLint, GLsizei;
typedef unsigned int GLuint, GLenum, GLbitfield;
typedef float GLfloat;
typedef intptr_t GLintptr;
typedef ptrdiff_t GLsizeiptr;

#define GL_FALSE 0
#define GL_TRUE 1

#define GL_NO_ERROR 0
#define GL_INVALID_ENUM 0x0500
#define GL_INVALID_VALUE 0x0501
#define GL_INVALID_OPERATION 0x0502

#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_COLOR_BUFFER_BIT 0x00004000

#define GL_LINES 0x0001
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005

#define GL_ZERO 0
#define GL_ONE 1
#define GL_SRC_COLOR 0x0300
#define GL_ONE_MINUS_SRC_COLOR 0x0301
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DST_ALPHA 0x0304
#define GL_ONE_MINUS_DST_ALPHA 0x0305
#define GL_DST_COLOR 0x0306
#define GL_ONE_MINUS_DST_COLOR 0x0307
#define GL_SRC_ALPHA_SATURATE 0x0308
#define GL_FUNC_ADD 0x8006
#define GL_FUNC_SUBTRACT 0x800A
#define GL_FUNC_REVERSE_SUBTRACT 0x800B

#define GL_NEVER 0x0200
#define GL_LESS 0x0201
#define GL_EQUAL 0x0202
#define GL_LEQUAL 0x0203
#define GL_GREATER 0x0204
#define GL_NOTEQUAL 0x0205
#define GL_GEQUAL 0x0206
#define GL_ALWAYS 0x0207

#define GL_FRONT 0x0404
#define GL_BACK 0x0405
#define GL_FRONT_AND_BACK 0x0408
#define GL_CW 0x0900
#define GL_CCW 0x0901

#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_SCISSOR_TEST 0x0C11

#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_MAX_TEXTURE_SIZE 0x0D33

#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_SHORT 0x1403
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_SHORT_4_4_4_4 0x8033
#define GL_UNSIGNED_SHORT_5_5_5_1 0x8034
#define GL_UNSIGNED_SHORT_5_6_5 0x8363

#define GL_DEPTH_COMPONENT 0x1902
#define GL_ALPHA 0x1906
#define GL_RGB 0x1907
#define GL_RGBA 0x1908
#define GL_LUMINANCE 0x1909
#define GL_LUMINANCE_ALPHA 0x190A
#define GL_DEPTH_COMPONENT16 0x81A5

#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_EXTENSIONS 0x1F03

#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE 0x1702
#define GL_TEXTURE_CUBE_MAP 0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X 0x8515
#define GL_TEXTURE0 0x84C0
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_LINEAR_MIPMAP_NEAREST 0x2701
#define GL_NEAREST_MIPMAP_LINEAR 0x2702
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_REPEAT 0x2901
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_MIRRORED_REPEAT 0x8370

#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STREAM_DRAW 0x88E0
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C

#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE 0x8CD0
#define GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME 0x8CD1
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT 0x8CD6
#define GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT 0x8CD7
#define GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS 0x8CD9
#define GL_FRAMEBUFFER_UNSUPPORTED 0x8CDD
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_STENCIL_ATTACHMENT 0x8D20
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41

/* What the next drawing is done with */
void glEnable(GLenum what);
void glDisable(GLenum what);
void glBlendEquation(GLenum mode);
void glBlendEquationSeparate(GLenum colour, GLenum alpha);
void glBlendFunc(GLenum source, GLenum destination);
void glBlendFuncSeparate(GLenum source_colour, GLenum destination_colour, GLenum source_alpha, GLenum destination_alpha);
void glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
void glCullFace(GLenum face);
void glDepthFunc(GLenum passes);
void glDepthMask(GLboolean writes);
void glFrontFace(GLenum turning);
void glLineWidth(GLfloat width);
void glPixelStorei(GLenum what, GLint value);
void glScissor(GLint x, GLint y, GLsizei width, GLsizei height);
void glViewport(GLint x, GLint y, GLsizei width, GLsizei height);

/* What it is */
GLenum glGetError(void);
void glGetFloatv(GLenum what, GLfloat *value);
void glGetIntegerv(GLenum what, GLint *value);
const GLubyte *glGetString(GLenum what);

/* Drawing */
void glClear(GLbitfield what);
void glClearColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
void glClearDepthf(GLfloat depth);
void glDrawArrays(GLenum shape, GLint first, GLsizei count);
void glDrawElements(GLenum shape, GLsizei count, GLenum type, const void *indices);
void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels);

/* Vertices */
void glBindBuffer(GLenum target, GLuint buffer);
void glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
void glBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const void *data);
void glDeleteBuffers(GLsizei n, const GLuint *buffers);
void glGenBuffers(GLsizei n, GLuint *buffers);
void glDisableVertexAttribArray(GLuint index);
void glEnableVertexAttribArray(GLuint index);
void glVertexAttrib1fv(GLuint index, const GLfloat *v);
void glVertexAttrib2fv(GLuint index, const GLfloat *v);
void glVertexAttrib3fv(GLuint index, const GLfloat *v);
void glVertexAttrib4fv(GLuint index, const GLfloat *v);
void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *offset);

/* Textures */
void glActiveTexture(GLenum unit);
void glBindTexture(GLenum target, GLuint texture);
void glCompressedTexImage2D(GLenum target, GLint level, GLenum format, GLsizei width, GLsizei height, GLint border, GLsizei size, const void *data);
void glDeleteTextures(GLsizei n, const GLuint *textures);
void glGenTextures(GLsizei n, GLuint *textures);
void glGenerateMipmap(GLenum target);
void glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels);
void glTexParameterf(GLenum target, GLenum what, GLfloat value);
void glTexParameteri(GLenum target, GLenum what, GLint value);
void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels);

/* Textures to draw into */
void glBindFramebuffer(GLenum target, GLuint framebuffer);
void glBindRenderbuffer(GLenum target, GLuint renderbuffer);
GLenum glCheckFramebufferStatus(GLenum target);
void glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers);
void glDeleteRenderbuffers(GLsizei n, const GLuint *renderbuffers);
void glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum kind, GLuint renderbuffer);
void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum kind, GLuint texture, GLint level);
void glGenFramebuffers(GLsizei n, GLuint *framebuffers);
void glGenRenderbuffers(GLsizei n, GLuint *renderbuffers);
void glGetFramebufferAttachmentParameteriv(GLenum target, GLenum attachment, GLenum what, GLint *value);
void glRenderbufferStorage(GLenum target, GLenum format, GLsizei width, GLsizei height);

/* Programs, of which there is one: the one that raylib draws with if it isn't given another */
void glAttachShader(GLuint program, GLuint shader);
void glBindAttribLocation(GLuint program, GLuint index, const GLchar *name);
void glCompileShader(GLuint shader);
GLuint glCreateProgram(void);
GLuint glCreateShader(GLenum kind);
void glDeleteProgram(GLuint program);
void glDeleteShader(GLuint shader);
void glDetachShader(GLuint program, GLuint shader);
GLint glGetAttribLocation(GLuint program, const GLchar *name);
void glGetProgramInfoLog(GLuint program, GLsizei size, GLsizei *length, GLchar *log);
void glGetProgramiv(GLuint program, GLenum what, GLint *value);
void glGetShaderInfoLog(GLuint shader, GLsizei size, GLsizei *length, GLchar *log);
void glGetShaderiv(GLuint shader, GLenum what, GLint *value);
GLint glGetUniformLocation(GLuint program, const GLchar *name);
void glLinkProgram(GLuint program);
void glShaderSource(GLuint shader, GLsizei n, const GLchar *const *strings, const GLint *lengths);
void glUniform1fv(GLint location, GLsizei count, const GLfloat *v);
void glUniform1i(GLint location, GLint v);
void glUniform1iv(GLint location, GLsizei count, const GLint *v);
void glUniform2fv(GLint location, GLsizei count, const GLfloat *v);
void glUniform2iv(GLint location, GLsizei count, const GLint *v);
void glUniform3fv(GLint location, GLsizei count, const GLfloat *v);
void glUniform3iv(GLint location, GLsizei count, const GLint *v);
void glUniform4f(GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w);
void glUniform4fv(GLint location, GLsizei count, const GLfloat *v);
void glUniform4iv(GLint location, GLsizei count, const GLint *v);
void glUniformMatrix4fv(GLint location, GLsizei count, GLboolean transpose, const GLfloat *v);
void glUseProgram(GLuint program);

#ifdef __cplusplus
}
#endif

#endif
