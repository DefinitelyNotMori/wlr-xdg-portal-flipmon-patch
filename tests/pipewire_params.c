#undef NDEBUG
#include <assert.h>
#include <spa/pod/dynamic.h>
#include "pipewire_params.h"

int main(void) {
	uint64_t storage[4];
	struct spa_pod_dynamic_builder builder;
	spa_pod_dynamic_builder_init(&builder, storage, sizeof(storage), 64);
	for (int i = 0; i < 80; i++) {
		assert(spa_pod_builder_int(&builder.b, i) >= 0);
	}
	assert(builder.b.data != storage);
	struct wl_array params;
	wl_array_init(&params);
	xdpw_collect_params(&builder.b, &params);
	const struct spa_pod **pod;
	int i = 0;
	wl_array_for_each(pod, &params) {
		int32_t value;
		assert(spa_pod_get_int(*pod, &value) == 0);
		assert(value == i++);
	}
	assert(i == 80);
	wl_array_release(&params);
	spa_pod_dynamic_builder_clean(&builder);
}
