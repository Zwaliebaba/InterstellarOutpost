#ifndef _included_ogl_extensions_h
#define _included_ogl_extensions_h

#include <stddef.h>

// Extension 1: GL_ARB_multitexture
#define GL_COMBINE_EXT                    0x8570
#define GL_COMBINE_RGB_EXT                0x8571
#define GL_COMBINE_ALPHA_EXT              0x8572
#define GL_ADD_SIGNED_EXT                 0x8574
#define GL_INTERPOLATE_EXT                0x8575
#define GL_CONSTANT_EXT                   0x8576
#define GL_SOURCE0_ALPHA_ARB              0x8588
#define GL_TEXTURE0_ARB                   0x84C0
#define GL_TEXTURE1_ARB                   0x84C1
using MultiTexCoord2fARB = void(__stdcall *)(int, float, float);
using ActiveTextureARB = void(__stdcall *)(int);
extern MultiTexCoord2fARB gglMultiTexCoord2fARB;
extern ActiveTextureARB gglActiveTextureARB;

// Extension 11: WGL_ARB_pbuffer
//DECLARE_HANDLE(HPBUFFERARB);
//typedef HPBUFFERARB glCreatePbufferARB(HDC hDC,
//				int iPixelFormat,
//				int iWidth,
//				int iHeight,
//				const int *piAttribList);
//HDC wglGetPbufferDCARB(HPBUFFERARB hPbuffer);
//int wglReleasePbufferDCARB(HPBUFFERARB hPbuffer, HDC hDC);
//BOOL wglDestroyPbufferARB(HPBUFFERARB hPbuffer);
//BOOL wglQueryPbufferARB(HPBUFFERARB hPbuffer,	int iAttribute,	int *piValue);

// Extension 28: GL_ARB_vertex_buffer_object
#define GL_ARRAY_BUFFER_ARB                             0x8892

#define GL_STATIC_DRAW_ARB                              0x88E4

using GLintptrARB = ptrdiff_t;
using GLsizeiptrARB = ptrdiff_t;

using glBindBufferARB = void(__stdcall *)(GLenum, GLuint);
using glDeleteBuffersARB = void(__stdcall *)(GLsizei, const GLuint*);
using glGenBuffersARB = void(__stdcall *)(GLsizei, GLuint*);
using glIsBufferARB = GLboolean(__stdcall *)(GLuint);
using glBufferDataARB = void(__stdcall *)(GLenum, GLsizeiptrARB, const GLvoid*, GLenum);
using glBufferSubDataARB = void(__stdcall *)(GLenum, GLintptrARB, GLsizeiptrARB, const GLvoid*);
using glGetBufferSubDataARB = void(__stdcall *)(GLenum, GLintptrARB, GLsizeiptrARB, GLvoid*);
using glMapBufferARB = GLvoid* (__stdcall *)(GLenum, GLenum);
using glUnmapBufferARB = GLboolean(__stdcall *)(GLenum);
using glGetBufferParameterivARB = void(__stdcall *)(GLenum, GLenum, GLint*);
using glGetBufferPointervARB = void(__stdcall *)(GLenum, GLenum, GLvoid* *);

extern glBindBufferARB gglBindBufferARB;
extern glDeleteBuffersARB gglDeleteBuffersARB;
extern glGenBuffersARB gglGenBuffersARB;
extern glIsBufferARB gglIsBufferARB;
extern glBufferDataARB gglBufferDataARB;
extern glBufferSubDataARB gglBufferSubDataARB;
extern glGetBufferSubDataARB gglGetBufferSubDataARB;
extern glMapBufferARB gglMapBufferARB;
extern glUnmapBufferARB gglUnmapBufferARB;
extern glGetBufferParameterivARB gglGetBufferParameterivARB;
extern glGetBufferPointervARB gglGetBufferPointervARB;

// Extension for full-screen anti-aliasing (Windows only)
#ifdef WIN32
using ChoosePixelFormatARB = bool(__stdcall *)(HDC, const int*, const float*, unsigned int, int*, unsigned int*);
extern ChoosePixelFormatARB gglChoosePixelFormatARB;
#endif

void InitializeOGLExtensions();
int IsOGLExtensionSupported(const char* extension);
int IsOGLExtensionPerfectlySupported(const char* extension);

#endif
