#ifndef XDPW_TRANSFORM_H
#define XDPW_TRANSFORM_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <wayland-client-protocol.h>

static inline bool swaps_axes(enum wl_output_transform transform) {
	return transform & 1;
}

static inline bool flip_x(enum wl_output_transform transform) {
	return transform == WL_OUTPUT_TRANSFORM_270 ||
		transform == WL_OUTPUT_TRANSFORM_180 || transform == WL_OUTPUT_TRANSFORM_FLIPPED ||
		transform == WL_OUTPUT_TRANSFORM_FLIPPED_270;
}

static inline bool flip_y(enum wl_output_transform transform) {
	return transform == WL_OUTPUT_TRANSFORM_180 ||
		transform == WL_OUTPUT_TRANSFORM_90 || transform == WL_OUTPUT_TRANSFORM_FLIPPED_180 ||
		transform == WL_OUTPUT_TRANSFORM_FLIPPED_270;
}

// Read the capture buffer in display order, keeping the destination tightly packed.
static inline void transform_pixels(uint8_t *dst, const uint8_t *src,
		uint32_t width, uint32_t height, size_t stride, int bpp,
		enum wl_output_transform transform, bool y_invert) {
	bool swap = swaps_axes(transform);
	bool reverse_x = flip_x(transform);
	bool reverse_y = flip_y(transform) ^ y_invert;

	if (reverse_x) {
		src += (width - 1) * bpp;
	}
	if (reverse_y) {
		src += (height - 1) * stride;
	}
	ptrdiff_t dx = reverse_x ? -bpp : bpp;
	ptrdiff_t dy = reverse_y ? -(ptrdiff_t)stride : (ptrdiff_t)stride;
	ptrdiff_t row_step = swap ? dx : dy;
	ptrdiff_t col_step = swap ? dy : dx;
	for (ptrdiff_t row = 0; row < (swap ? width : height); row++) {
		const uint8_t *line = src + row * row_step;
		for (ptrdiff_t col = 0; col < (swap ? height : width); col++) {
			const uint8_t *pixel = line + col * col_step;
			if (bpp == 4) {
				memcpy(dst, pixel, 4);
			} else {
				memcpy(dst, pixel, 3);
			}
			dst += bpp;
		}
	}
}

#endif
