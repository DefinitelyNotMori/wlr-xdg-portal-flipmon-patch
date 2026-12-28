#undef NDEBUG
#include <assert.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include "transform_shader.h"

int main(void) {
	EGLDisplay display = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL);
	EGLConfig config;
	EGLint count;
	const EGLint attrs[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE };
	if (!display || !eglInitialize(display, NULL, NULL) ||
			!eglChooseConfig(display, attrs, &config, 1, &count) || !count) {
		return 77;
	}
	const EGLint version[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
	EGLContext ctx = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
	if (!ctx || !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
		return 77;
	}
	GLint orientation = -1;
	assert(setup_program(&orientation));
	uint8_t src[24], actual[24], expected[24];
	for (unsigned i = 0; i < sizeof(src); i++) {
		src[i] = i * 11;
	}
	GLuint texture, framebuffer;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 3, 2);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 3, 2, GL_RGBA, GL_UNSIGNED_BYTE, src);
	glGenFramebuffers(1, &framebuffer);
	for (int t = 0; t <= WL_OUTPUT_TRANSFORM_FLIPPED_270; t++) {
		int w = swaps_axes(t) ? 2 : 3, h = swaps_axes(t) ? 3 : 2;
		GLuint target;
		glGenTextures(1, &target);
		glBindTexture(GL_TEXTURE_2D, target);
		glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glDeleteTextures(1, &target);
		for (int invert = 0; invert < 2; invert++) {
			assert(draw_transform(orientation, framebuffer, texture, w, h, t, invert));
			glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, actual);
			assert(glGetError() == GL_NO_ERROR);
			transform_pixels(expected, src, 3, 2, 12, 4, t, invert, PIXEL_COPY);
			assert(memcmp(actual, expected, sizeof(actual)) == 0);
		}
	}
	eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	eglDestroyContext(display, ctx);
	eglTerminate(display);
}
