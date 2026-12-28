#include "gpu_transform.h"
#include "transform.h"
#include "logger.h"

#ifdef HAVE_GPU_TRANSFORM
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include "transform_shader.h"
#include <GLES2/gl2ext.h>
#include <fcntl.h>
#include <libdrm/drm_fourcc.h>
#include <unistd.h>

struct xdpw_gpu {
	struct gbm_device *device;
	EGLDisplay display;
	EGLContext context;
	PFNGLEGLIMAGETARGETTEXTURE2DOESPROC bind_image;
	GLint orientation;
};

static bool activate(struct xdpw_gpu *gpu) {
	return eglMakeCurrent(gpu->display, EGL_NO_SURFACE, EGL_NO_SURFACE, gpu->context);
}

void xdpw_gpu_destroy(struct xdpw_gpu *gpu) {
	if (!gpu) {
		return;
	}
	if (gpu->display) {
		if (gpu->context) {
			if (eglGetCurrentContext() == gpu->context) {
				eglMakeCurrent(gpu->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			}
			eglDestroyContext(gpu->display, gpu->context);
		}
		eglTerminate(gpu->display);
	}
	if (gpu->device) {
		int fd = gbm_device_get_fd(gpu->device);
		gbm_device_destroy(gpu->device);
		close(fd);
	}
	free(gpu);
}

bool xdpw_gpu_prepare(struct xdpw_screencast_instance *cast) {
	if (cast->gpu) {
		return true;
	}
	if (!cast->ctx->gbm) {
		return false;
	}
	// Own the display independently of other streams and GBM device updates.
	struct xdpw_gpu *gpu = calloc(1, sizeof(*gpu));
	if (!gpu) {
		return false;
	}
	int fd = fcntl(gbm_device_get_fd(cast->ctx->gbm), F_DUPFD_CLOEXEC, 0);
	if (fd < 0) {
		goto fail;
	}
	gpu->device = gbm_create_device(fd);
	if (!gpu->device) {
		close(fd);
		goto fail;
	}
	gpu->display = eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, gpu->device, NULL);
	if (!gpu->display || !eglInitialize(gpu->display, NULL, NULL)) {
		goto fail;
	}
	const char *extensions = eglQueryString(gpu->display, EGL_EXTENSIONS);
	if (!extensions || !strstr(extensions, "EGL_EXT_image_dma_buf_import_modifiers")) {
		goto fail;
	}
	EGLConfig config;
	EGLint count;
	const EGLint attrs[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
		EGL_SURFACE_TYPE, 0, EGL_NONE };
	if (!eglChooseConfig(gpu->display, attrs, &config, 1, &count) || !count) {
		goto fail;
	}
	const EGLint version[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
	gpu->context = eglCreateContext(gpu->display, config, EGL_NO_CONTEXT, version);
	gpu->bind_image = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");
	if (!gpu->context || !gpu->bind_image || !activate(gpu) || !setup_program(&gpu->orientation)) {
		goto fail;
	}
	cast->gpu = gpu;
	return true;
fail:
	logprint(WARN, "screencast: GPU transform unavailable, using SHM");
	xdpw_gpu_destroy(gpu);
	return false;
}

static GLuint import_texture(struct xdpw_gpu *gpu, uint32_t format, int fd,
		uint32_t width, uint32_t height, uint32_t offset, uint32_t stride) {
	const EGLAttrib attrs[] = {
		EGL_WIDTH, width, EGL_HEIGHT, height, EGL_LINUX_DRM_FOURCC_EXT, format,
		EGL_DMA_BUF_PLANE0_FD_EXT, fd, EGL_DMA_BUF_PLANE0_OFFSET_EXT, offset,
		EGL_DMA_BUF_PLANE0_PITCH_EXT, stride, EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, 0,
		EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, 0, EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE
	};
	EGLImage image = eglCreateImage(gpu->display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, attrs);
	if (!image) {
		return 0;
	}
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	gpu->bind_image(GL_TEXTURE_2D, image);
	eglDestroyImage(gpu->display, image);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	if (glGetError() != GL_NO_ERROR) {
		glDeleteTextures(1, &texture);
		return 0;
	}
	return texture;
}

void xdpw_gpu_detach(struct xdpw_buffer *buffer) {
	if (buffer->gpu && activate(buffer->gpu)) {
		glDeleteFramebuffers(1, &buffer->framebuffer);
		glDeleteTextures(1, &buffer->texture);
	}
	buffer->gpu = NULL;
}

bool xdpw_gpu_attach(struct xdpw_screencast_instance *cast, struct xdpw_buffer *buffer) {
	struct xdpw_gpu *gpu = cast->gpu;
	if (!gpu || buffer->modifier != DRM_FORMAT_MOD_LINEAR || buffer->plane_count != 1 ||
			!activate(gpu)) {
		return false;
	}
	uint32_t w = cast->pwr_format.size.width, h = cast->pwr_format.size.height;
	uint64_t linear = DRM_FORMAT_MOD_LINEAR;
	struct gbm_bo *out = gbm_bo_create_with_modifiers2(gpu->device, w, h,
		buffer->format, &linear, 1, GBM_BO_USE_RENDERING);
	if (!out) {
		return false;
	}
	int fd = gbm_bo_get_fd(out);
	uint32_t stride = gbm_bo_get_stride(out), offset = gbm_bo_get_offset(out, 0);
	gbm_bo_destroy(out);
	if (fd < 0) {
		return false;
	}
	buffer->gpu = gpu;
	buffer->texture = import_texture(gpu, buffer->format, buffer->fd[0],
		buffer->width, buffer->height, buffer->offset[0], buffer->stride[0]);
	GLuint target = import_texture(gpu, buffer->format, fd, w, h, offset, stride);
	glGenFramebuffers(1, &buffer->framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, buffer->framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteTextures(1, &target); // The framebuffer retains its attachment.
	if (!buffer->texture || !target || !complete || glGetError() != GL_NO_ERROR) {
		close(fd);
		xdpw_gpu_detach(buffer);
		return false;
	}
	// Wayland and the input texture retain the original DMA-BUF.
	close(buffer->fd[0]);
	buffer->fd[0] = fd;
	buffer->stride[0] = stride;
	buffer->offset[0] = offset;
	buffer->output_width = w;
	buffer->output_height = h;
	return true;
}

bool xdpw_gpu_draw(struct xdpw_buffer *buffer, uint32_t transform, bool invert) {
	struct xdpw_gpu *gpu = buffer->gpu;
	if (!activate(gpu)) {
		return false;
	}
	return draw_transform(gpu->orientation, buffer->framebuffer, buffer->texture,
		buffer->output_width, buffer->output_height, transform, invert);
}
#else
bool xdpw_gpu_prepare(struct xdpw_screencast_instance *cast) { return false; }
bool xdpw_gpu_attach(struct xdpw_screencast_instance *cast, struct xdpw_buffer *buffer) { return false; }
bool xdpw_gpu_draw(struct xdpw_buffer *buffer, uint32_t transform, bool invert) { return false; }
void xdpw_gpu_detach(struct xdpw_buffer *buffer) {}
void xdpw_gpu_destroy(struct xdpw_gpu *gpu) {}
#endif
