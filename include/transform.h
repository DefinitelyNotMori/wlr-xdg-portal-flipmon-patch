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

enum pixel_conversion {
	PIXEL_COPY,
	RGB24_TO_BGRA,
	BGR24_TO_BGRA,
	XRGB10_TO_BGRA,
	XBGR10_TO_BGRA,
};

static inline int output_bpp(int bpp, enum pixel_conversion conversion) {
	return conversion == PIXEL_COPY ? bpp : 4;
}

// Read the capture buffer in display order, keeping the destination tightly packed.
static inline void transform_pixels(uint8_t *dst, const uint8_t *src,
		uint32_t width, uint32_t height, size_t stride, int bpp,
		enum wl_output_transform transform, bool y_invert, enum pixel_conversion conversion) {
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
			if (conversion == RGB24_TO_BGRA || conversion == BGR24_TO_BGRA) {
				dst[0] = pixel[conversion == RGB24_TO_BGRA ? 2 : 0];
				dst[1] = pixel[1];
				dst[2] = pixel[conversion == RGB24_TO_BGRA ? 0 : 2];
				dst[3] = 255;
			} else if (conversion != PIXEL_COPY) {
				// DRM [AX][RB]G[BR]2101010 is little-endian. Keep the high
				// eight bits of each channel and make monitor pixels opaque.
				uint32_t value = pixel[0] | ((uint32_t)pixel[1] << 8) |
					((uint32_t)pixel[2] << 16) | ((uint32_t)pixel[3] << 24);
				dst[0] = value >> (conversion == XRGB10_TO_BGRA ? 2 : 22);
				dst[1] = value >> 12;
				dst[2] = value >> (conversion == XRGB10_TO_BGRA ? 22 : 2);
				dst[3] = 255;
			} else if (bpp == 4) {
				memcpy(dst, pixel, 4);
			} else {
				memcpy(dst, pixel, 3);
			}
			dst += output_bpp(bpp, conversion);
		}
	}
}

#endif
