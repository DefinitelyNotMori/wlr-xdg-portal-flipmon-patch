#ifndef XDPW_TRANSFORM_SHADER_H
#define XDPW_TRANSFORM_SHADER_H

#include <GLES3/gl3.h>
#include "transform.h"

// Use a dedicated GLES context. The program remains current for its lifetime.
static inline bool setup_program(GLint *orientation) {
	const char *vertex =
		"#version 300 es\n"
		"void main() {\n"
		"  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
		"  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
		"}";
	// Both images use DMA-BUF row order. Sample exact texels, without filtering.
	const char *fragment =
		"#version 300 es\n"
		"precision highp float; precision highp int;\n"
		"uniform highp sampler2D frame; uniform bvec3 orientation;\n"
		"out vec4 color;\n"
		"void main() {\n"
		"  ivec2 p = ivec2(gl_FragCoord.xy);\n"
		"  if (orientation.x) p = p.yx;\n"
		"  ivec2 end = textureSize(frame, 0) - 1;\n"
		"  if (orientation.y) p.x = end.x - p.x;\n"
		"  if (orientation.z) p.y = end.y - p.y;\n"
		"  color = texelFetch(frame, p, 0);\n"
		"}";
	GLuint program = glCreateProgram();
	const char *sources[] = { vertex, fragment };
	for (int i = 0; i < 2; i++) {
		GLuint shader = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
		glShaderSource(shader, 1, &sources[i], NULL);
		glCompileShader(shader);
		glAttachShader(program, shader);
		glDeleteShader(shader);
	}
	glLinkProgram(program);
	GLint linked = 0;
	glGetProgramiv(program, GL_LINK_STATUS, &linked);
	if (linked) {
		glUseProgram(program);
		*orientation = glGetUniformLocation(program, "orientation");
		glDisable(GL_DITHER);
	}
	glDeleteProgram(program);
	return linked && *orientation >= 0 && glGetError() == GL_NO_ERROR;
}

static inline bool draw_transform(GLint orientation, GLuint framebuffer, GLuint texture,
		uint32_t width, uint32_t height, uint32_t transform, bool invert) {
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, width, height);
	glBindTexture(GL_TEXTURE_2D, texture);
	glUniform3i(orientation, swaps_axes(transform), flip_x(transform), flip_y(transform) ^ invert);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	// PipeWire consumers can read the buffer immediately after queueing.
	glFinish();
	return glGetError() == GL_NO_ERROR;
}
#endif
