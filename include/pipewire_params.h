#ifndef XDPW_PIPEWIRE_PARAMS_H
#define XDPW_PIPEWIRE_PARAMS_H

#include <spa/pod/builder.h>
#include <spa/pod/iter.h>
#include <wayland-util.h>

// Dynamic builders may move their storage on every growth. Collect pointers
// only after writing the last pod, including any fixed format at the front.
static inline void xdpw_collect_params(struct spa_pod_builder *builder, struct wl_array *params) {
	const struct spa_pod *pod;
	if (builder->state.offset > builder->size) {
		return;
	}
	SPA_POD_FOREACH(builder->data, builder->state.offset, pod) {
		const struct spa_pod **entry = wl_array_add(params, sizeof(*entry));
		if (!entry) {
			return;
		}
		*entry = pod;
	}
}

#endif
