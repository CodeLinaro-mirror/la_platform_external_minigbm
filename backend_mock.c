/*
 * Copyright 2023 The Chromium OS Authors. All rights reserved.
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

#include <errno.h>

#include "drv_helpers.h"
#include "drv_priv.h"
#include "util.h"

static int backend_mock_init(struct driver *drv)
{
	struct format_metadata metadata = LINEAR_METADATA;

	drv_add_combination(drv, DRM_FORMAT_ARGB8888, &metadata, BO_USE_RENDER_MASK);
	drv_add_combination(drv, DRM_FORMAT_NV12, &metadata, BO_USE_TEXTURE_MASK);
	drv_add_combination(drv, DRM_FORMAT_R8, &metadata, BO_USE_TEXTURE_MASK);
	return 0;
}

static int backend_mock_bo_create(struct bo *bo, uint32_t width, uint32_t height, uint32_t format,
				  uint64_t use_flags)
{
	int ret;
	uint32_t stride;

	stride = drv_stride_from_format(format, width, 0);
	stride = ALIGN(stride, 64);

	ret = drv_bo_from_format(bo, stride, 1, height, format);
	if (ret)
		return ret;

	/* There is no kernel driver backing the mock, so use a fake handle. */
	bo->handle.u32 = 1;
	return 0;
}

static int backend_mock_bo_create_with_modifiers(struct bo *bo, uint32_t width, uint32_t height,
						 uint32_t format, const uint64_t *modifiers,
						 uint32_t count)
{
	if (!drv_has_modifier(modifiers, count, DRM_FORMAT_MOD_LINEAR))
		return -EINVAL;

	return backend_mock_bo_create(bo, width, height, format, BO_USE_NONE);
}

static int backend_mock_bo_destroy(struct bo *bo)
{
	return 0;
}

const struct backend backend_mock = {
	.name = "Mock Backend",
	.init = backend_mock_init,
	.bo_create = backend_mock_bo_create,
	.bo_create_with_modifiers = backend_mock_bo_create_with_modifiers,
	.bo_destroy = backend_mock_bo_destroy,
};
