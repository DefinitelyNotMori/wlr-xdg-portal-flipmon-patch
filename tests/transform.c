#undef NDEBUG
#include <assert.h>
#include "transform.h"

int main(void) {
	// Two 10-bit pixels separated by row padding. Low bits and alpha
	// are discarded, and the 90-degree rotation reverses the rows.
	const uint8_t packed[] = { 0xff, 0x03, 0x08, 0xc0, 0, 0, 0, 0,
		0x00, 0x00, 0xf0, 0x3f };
	const uint8_t bgra[] = { 0, 0, 255, 255, 255, 128, 0, 255 };
	uint8_t result[8];
	transform_pixels(result, packed, 1, 2, 8, 4, WL_OUTPUT_TRANSFORM_90, false, XRGB10_TO_BGRA);
	assert(memcmp(result, bgra, sizeof(result)) == 0);
	transform_pixels(result, packed, 1, 2, 8, 4, WL_OUTPUT_TRANSFORM_90, true, XBGR10_TO_BGRA);
	const uint8_t reversed[] = { 0, 128, 255, 255, 255, 0, 0, 255 };
	assert(memcmp(result, reversed, sizeof(result)) == 0);

	// BG24 capture stores RGB bytes. Rotate 180 degrees and skip row padding.
	const uint8_t rgb[] = {1, 2, 3, 4, 5, 6, 0, 0, 7, 8, 9, 10, 11, 12};
	const uint8_t rotated[] = {12, 11, 10, 255, 9, 8, 7, 255, 6, 5, 4, 255, 3, 2, 1, 255};
	uint8_t expanded[16];
	transform_pixels(expanded, rgb, 2, 2, 8, 3, WL_OUTPUT_TRANSFORM_180, false, RGB24_TO_BGRA);
	assert(memcmp(expanded, rotated, sizeof(expanded)) == 0);
	transform_pixels(expanded, rgb, 2, 2, 8, 3, WL_OUTPUT_TRANSFORM_NORMAL, false, BGR24_TO_BGRA);
	const uint8_t opaque[] = {1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255};
	assert(memcmp(expanded, opaque, sizeof(expanded)) == 0);

	// Two rows of three pixels: ABC, DEF.
	const char *expected[] = {
		[WL_OUTPUT_TRANSFORM_NORMAL] = "ABCDEF",
		[WL_OUTPUT_TRANSFORM_90] = "DAEBFC",
		[WL_OUTPUT_TRANSFORM_180] = "FEDCBA",
		[WL_OUTPUT_TRANSFORM_270] = "CFBEAD",
		[WL_OUTPUT_TRANSFORM_FLIPPED] = "CBAFED",
		[WL_OUTPUT_TRANSFORM_FLIPPED_90] = "ADBECF",
		[WL_OUTPUT_TRANSFORM_FLIPPED_180] = "DEFABC",
		[WL_OUTPUT_TRANSFORM_FLIPPED_270] = "FCEBDA",
	};

	for (int bpp = 3; bpp <= 4; bpp++) {
		for (int invert = 0; invert <= 1; invert++) {
			uint8_t src[2][16] = {0}, dst[24];
			for (int i = 0; i < 6; i++) {
				memset(&src[(i / 3) ^ invert][i % 3 * bpp], 'A' + i, bpp);
			}
			for (int t = 0; t <= WL_OUTPUT_TRANSFORM_FLIPPED_270; t++) {
				transform_pixels(dst, &src[0][0], 3, 2, 16, bpp, t, invert, PIXEL_COPY);
				for (int i = 0; i < 6 * bpp; i++) {
					assert(dst[i] == expected[t][i / bpp]);
				}
			}
		}
	}
}
