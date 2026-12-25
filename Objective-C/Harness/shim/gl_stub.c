/*
 * Reference harness: OpenGL ES entry points that do nothing.
 *
 * Just enough behaviour for the original drawing code to run through:
 * object names are handed out, status queries succeed, and mapped buffers
 * point at scratch memory.
 */
#include <OpenGLES/ES2/gl.h>
#include <OpenGLES/ES2/glext.h>
#include <stdlib.h>
#include <string.h>

static GLuint next_name = 1;
static size_t buffer_size[2];           /* [0] array buffer, [1] element array buffer */
static void *scratch[2];
static size_t scratch_cap[2];

static int target_index(GLenum target) { return target == GL_ELEMENT_ARRAY_BUFFER ? 1 : 0; }

static void gen(GLsizei n, GLuint *names) { for (GLsizei i = 0; i < n; i++) names[i] = next_name++; }

void glActiveTexture(GLenum texture) { (void)texture; }
void glAttachShader(GLuint program, GLuint shader) { (void)program; (void)shader; }
void glBindAttribLocation(GLuint program, GLuint index, const GLchar *name) { (void)program; (void)index; (void)name; }
void glBindBuffer(GLenum target, GLuint buffer) { (void)target; (void)buffer; }
void glBindFramebuffer(GLenum target, GLuint framebuffer) { (void)target; (void)framebuffer; }
void glBindRenderbuffer(GLenum target, GLuint renderbuffer) { (void)target; (void)renderbuffer; }
void glBindTexture(GLenum target, GLuint texture) { (void)target; (void)texture; }
void glBlendEquation(GLenum mode) { (void)mode; }
void glBlendFunc(GLenum sfactor, GLenum dfactor) { (void)sfactor; (void)dfactor; }
void glBlendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d) { (void)a; (void)b; (void)c; (void)d; }
void glBufferData(GLenum target, GLsizeiptr size, const GLvoid *data, GLenum usage) { (void)data; (void)usage; buffer_size[target_index(target)] = (size_t)size; }
void glBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const GLvoid *data) { (void)target; (void)offset; (void)size; (void)data; }
GLenum glCheckFramebufferStatus(GLenum target) { (void)target; return GL_FRAMEBUFFER_COMPLETE; }
void glClear(GLbitfield mask) { (void)mask; }
void glClearColor(GLclampf r, GLclampf g, GLclampf b, GLclampf a) { (void)r; (void)g; (void)b; (void)a; }
void glClearDepthf(GLclampf depth) { (void)depth; }
void glClearStencil(GLint s) { (void)s; }
void glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) { (void)r; (void)g; (void)b; (void)a; }
void glCompileShader(GLuint shader) { (void)shader; }
void glCompressedTexImage2D(GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLint border, GLsizei imageSize, const GLvoid *data) { (void)target; (void)level; (void)internalformat; (void)width; (void)height; (void)border; (void)imageSize; (void)data; }
GLuint glCreateProgram(void) { return next_name++; }
GLuint glCreateShader(GLenum type) { (void)type; return next_name++; }
void glCullFace(GLenum mode) { (void)mode; }
void glDeleteBuffers(GLsizei n, const GLuint *buffers) { (void)n; (void)buffers; }
void glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers) { (void)n; (void)framebuffers; }
void glDeleteProgram(GLuint program) { (void)program; }
void glDeleteRenderbuffers(GLsizei n, const GLuint *renderbuffers) { (void)n; (void)renderbuffers; }
void glDeleteShader(GLuint shader) { (void)shader; }
void glDeleteTextures(GLsizei n, const GLuint *textures) { (void)n; (void)textures; }
void glDepthFunc(GLenum func) { (void)func; }
void glDepthMask(GLboolean flag) { (void)flag; }
void glDetachShader(GLuint program, GLuint shader) { (void)program; (void)shader; }
void glDisable(GLenum cap) { (void)cap; }
void glDisableVertexAttribArray(GLuint index) { (void)index; }
void glDrawArrays(GLenum mode, GLint first, GLsizei count) { (void)mode; (void)first; (void)count; }
void glDrawElements(GLenum mode, GLsizei count, GLenum type, const GLvoid *indices) { (void)mode; (void)count; (void)type; (void)indices; }
void glEnable(GLenum cap) { (void)cap; }
void glEnableVertexAttribArray(GLuint index) { (void)index; }
void glFinish(void) {}
void glFlush(void) {}
void glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer) { (void)target; (void)attachment; (void)renderbuffertarget; (void)renderbuffer; }
void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level) { (void)target; (void)attachment; (void)textarget; (void)texture; (void)level; }
void glGenBuffers(GLsizei n, GLuint *buffers) { gen(n, buffers); }
void glGenerateMipmap(GLenum target) { (void)target; }
void glGenFramebuffers(GLsizei n, GLuint *framebuffers) { gen(n, framebuffers); }
void glGenRenderbuffers(GLsizei n, GLuint *renderbuffers) { gen(n, renderbuffers); }
void glGenTextures(GLsizei n, GLuint *textures) { gen(n, textures); }
GLint glGetAttribLocation(GLuint program, const GLchar *name) { (void)program; (void)name; return 0; }
void glGetBooleanv(GLenum pname, GLboolean *params) { (void)pname; *params = GL_FALSE; }
GLenum glGetError(void) { return GL_NO_ERROR; }
void glGetFloatv(GLenum pname, GLfloat *params) { (void)pname; params[0] = params[1] = params[2] = params[3] = 0; }
void glGetIntegerv(GLenum pname, GLint *params)
{
	switch (pname) {
	case GL_MAX_TEXTURE_SIZE: *params = 4096; break;
	case GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS: *params = 8; break;
	case GL_MAX_SAMPLES_APPLE: *params = 4; break;
	default: *params = 0; break;
	}
}
void glGetProgramiv(GLuint program, GLenum pname, GLint *params) { (void)program; *params = (pname == GL_INFO_LOG_LENGTH) ? 0 : GL_TRUE; }
void glGetProgramInfoLog(GLuint program, GLsizei bufsize, GLsizei *length, GLchar *infolog) { (void)program; if (length) *length = 0; if (bufsize > 0) infolog[0] = 0; }
void glGetRenderbufferParameteriv(GLenum target, GLenum pname, GLint *params) { (void)target; (void)pname; *params = 0; }
void glGetShaderiv(GLuint shader, GLenum pname, GLint *params) { (void)shader; *params = (pname == GL_INFO_LOG_LENGTH || pname == GL_SHADER_SOURCE_LENGTH) ? 0 : GL_TRUE; }
void glGetShaderInfoLog(GLuint shader, GLsizei bufsize, GLsizei *length, GLchar *infolog) { (void)shader; if (length) *length = 0; if (bufsize > 0) infolog[0] = 0; }
void glGetShaderSource(GLuint shader, GLsizei bufsize, GLsizei *length, GLchar *source) { (void)shader; if (length) *length = 0; if (bufsize > 0) source[0] = 0; }
const GLubyte *glGetString(GLenum name)
{
	switch (name) {
	case GL_VENDOR: return (const GLubyte *)"reference harness";
	case GL_RENDERER: return (const GLubyte *)"no-op";
	case GL_VERSION: return (const GLubyte *)"OpenGL ES 2.0 (no-op)";
	default: return (const GLubyte *)"GL_OES_vertex_array_object GL_OES_mapbuffer";
	}
}
GLint glGetUniformLocation(GLuint program, const GLchar *name) { (void)program; (void)name; return 0; }
void glHint(GLenum target, GLenum mode) { (void)target; (void)mode; }
void glLineWidth(GLfloat width) { (void)width; }
void glLinkProgram(GLuint program) { (void)program; }
void glPixelStorei(GLenum pname, GLint param) { (void)pname; (void)param; }
void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels) { (void)x; (void)y; (void)width; (void)height; (void)format; (void)type; (void)pixels; }
void glRenderbufferStorage(GLenum target, GLenum internalformat, GLsizei width, GLsizei height) { (void)target; (void)internalformat; (void)width; (void)height; }
void glScissor(GLint x, GLint y, GLsizei width, GLsizei height) { (void)x; (void)y; (void)width; (void)height; }
void glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length) { (void)shader; (void)count; (void)string; (void)length; }
void glStencilFunc(GLenum func, GLint ref, GLuint mask) { (void)func; (void)ref; (void)mask; }
void glStencilMask(GLuint mask) { (void)mask; }
void glStencilOp(GLenum fail, GLenum zfail, GLenum zpass) { (void)fail; (void)zfail; (void)zpass; }
void glTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels) { (void)target; (void)level; (void)internalformat; (void)width; (void)height; (void)border; (void)format; (void)type; (void)pixels; }
void glTexParameterf(GLenum target, GLenum pname, GLfloat param) { (void)target; (void)pname; (void)param; }
void glTexParameteri(GLenum target, GLenum pname, GLint param) { (void)target; (void)pname; (void)param; }
void glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels) { (void)target; (void)level; (void)xoffset; (void)yoffset; (void)width; (void)height; (void)format; (void)type; (void)pixels; }
void glUniform1f(GLint location, GLfloat x) { (void)location; (void)x; }
void glUniform1i(GLint location, GLint x) { (void)location; (void)x; }
void glUniform2f(GLint location, GLfloat x, GLfloat y) { (void)location; (void)x; (void)y; }
void glUniform2fv(GLint location, GLsizei count, const GLfloat *v) { (void)location; (void)count; (void)v; }
void glUniform3f(GLint location, GLfloat x, GLfloat y, GLfloat z) { (void)location; (void)x; (void)y; (void)z; }
void glUniform3fv(GLint location, GLsizei count, const GLfloat *v) { (void)location; (void)count; (void)v; }
void glUniform4f(GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w) { (void)location; (void)x; (void)y; (void)z; (void)w; }
void glUniform4fv(GLint location, GLsizei count, const GLfloat *v) { (void)location; (void)count; (void)v; }
void glUniformMatrix4fv(GLint location, GLsizei count, GLboolean transpose, const GLfloat *value) { (void)location; (void)count; (void)transpose; (void)value; }
void glUseProgram(GLuint program) { (void)program; }
void glValidateProgram(GLuint program) { (void)program; }
void glVertexAttribPointer(GLuint indx, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *ptr) { (void)indx; (void)size; (void)type; (void)normalized; (void)stride; (void)ptr; }
void glViewport(GLint x, GLint y, GLsizei width, GLsizei height) { (void)x; (void)y; (void)width; (void)height; }

void *glMapBufferOES(GLenum target, GLenum access)
{
	(void)access;
	int i = target_index(target);
	if (scratch_cap[i] < buffer_size[i] || !scratch[i]) {
		scratch_cap[i] = buffer_size[i] ? buffer_size[i] : 16;
		scratch[i] = realloc(scratch[i], scratch_cap[i]);
	}
	return scratch[i];
}
GLboolean glUnmapBufferOES(GLenum target) { (void)target; return GL_TRUE; }
void glBindVertexArrayOES(GLuint array) { (void)array; }
void glDeleteVertexArraysOES(GLsizei n, const GLuint *arrays) { (void)n; (void)arrays; }
void glGenVertexArraysOES(GLsizei n, GLuint *arrays) { gen(n, arrays); }
void glDiscardFramebufferEXT(GLenum target, GLsizei numAttachments, const GLenum *attachments) { (void)target; (void)numAttachments; (void)attachments; }
void glRenderbufferStorageMultisampleAPPLE(GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height) { (void)target; (void)samples; (void)internalformat; (void)width; (void)height; }
void glResolveMultisampleFramebufferAPPLE(void) {}
