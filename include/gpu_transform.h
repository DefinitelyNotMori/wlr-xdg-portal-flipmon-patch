#ifndef XDPW_GPU_TRANSFORM_H
#define XDPW_GPU_TRANSFORM_H

#include "screencast_common.h"

bool xdpw_gpu_prepare(struct xdpw_screencast_instance *cast);
bool xdpw_gpu_attach(struct xdpw_screencast_instance *cast, struct xdpw_buffer *buffer);
bool xdpw_gpu_draw(struct xdpw_buffer *buffer, uint32_t transform, bool invert);
void xdpw_gpu_detach(struct xdpw_buffer *buffer);
void xdpw_gpu_destroy(struct xdpw_gpu *gpu);

#endif
