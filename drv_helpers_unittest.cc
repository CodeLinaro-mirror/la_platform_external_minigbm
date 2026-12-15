/* Copyright 2026 The ChromiumOS Authors
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 *
 * Test buffer layout computations in drv_helpers.c using gtest.
 */

#include <cerrno>
#include <cstdint>
#include <gtest/gtest.h>

extern "C" {
#include "drv_helpers.h"
#include "drv_priv.h"
}

namespace
{

struct bo make_bo(uint32_t width, uint32_t height, uint32_t format)
{
	struct bo bo = {};

	bo.meta.width = width;
	bo.meta.height = height;
	bo.meta.format = format;
	bo.meta.num_planes = drv_num_planes_from_format(format);
	return bo;
}

} // namespace

TEST(drv_helpers_unit_test, bo_from_format_argb8888)
{
	struct bo bo = make_bo(256, 128, DRM_FORMAT_ARGB8888);

	ASSERT_EQ(drv_bo_from_format(&bo, 1024, 1, 128, DRM_FORMAT_ARGB8888), 0);

	EXPECT_EQ(bo.meta.strides[0], 1024u);
	EXPECT_EQ(bo.meta.sizes[0], 1024u * 128u);
	EXPECT_EQ(bo.meta.offsets[0], 0u);
	EXPECT_EQ(bo.meta.total_size, 1024u * 128u);
}

TEST(drv_helpers_unit_test, bo_from_format_nv12)
{
	struct bo bo = make_bo(64, 64, DRM_FORMAT_NV12);

	ASSERT_EQ(drv_bo_from_format(&bo, 64, 1, 64, DRM_FORMAT_NV12), 0);

	EXPECT_EQ(bo.meta.strides[0], 64u);
	EXPECT_EQ(bo.meta.sizes[0], 64u * 64u);
	EXPECT_EQ(bo.meta.offsets[0], 0u);
	EXPECT_EQ(bo.meta.strides[1], 64u);
	EXPECT_EQ(bo.meta.sizes[1], 64u * 32u);
	EXPECT_EQ(bo.meta.offsets[1], 64u * 64u);
	EXPECT_EQ(bo.meta.total_size, 64u * 64u + 64u * 32u);
}

TEST(drv_helpers_unit_test, bo_from_format_yvu420_android)
{
	struct bo bo = make_bo(64, 64, DRM_FORMAT_YVU420_ANDROID);

	ASSERT_EQ(drv_bo_from_format(&bo, 64, 1, 64, DRM_FORMAT_YVU420_ANDROID), 0);

	EXPECT_EQ(bo.meta.strides[0], 64u);
	EXPECT_EQ(bo.meta.sizes[0], 64u * 64u);
	EXPECT_EQ(bo.meta.strides[1], 32u);
	EXPECT_EQ(bo.meta.sizes[1], 32u * 32u);
	EXPECT_EQ(bo.meta.offsets[1], 64u * 64u);
	EXPECT_EQ(bo.meta.strides[2], 32u);
	EXPECT_EQ(bo.meta.sizes[2], 32u * 32u);
	EXPECT_EQ(bo.meta.offsets[2], 64u * 64u + 32u * 32u);
	EXPECT_EQ(bo.meta.total_size, 64u * 64u + 2u * (32u * 32u));
}

TEST(drv_helpers_unit_test, bo_from_format_rejects_plane_size_overflow)
{
	const uint32_t width = 0x8001u;
	const uint32_t height = 0x8000u;
	struct bo bo = make_bo(width, height, DRM_FORMAT_ARGB8888);
	uint32_t stride = drv_stride_from_format(DRM_FORMAT_ARGB8888, width, 0);

	ASSERT_EQ(stride, 0x8001u * 4u);

	/* stride * height exceeds 32 bits. */
	EXPECT_EQ(drv_bo_from_format(&bo, stride, 1, height, DRM_FORMAT_ARGB8888), -EINVAL);
	EXPECT_EQ(bo.meta.strides[0], 0u);
	EXPECT_EQ(bo.meta.total_size, 0u);
}

TEST(drv_helpers_unit_test, bo_from_format_rejects_total_size_overflow)
{
	const uint32_t stride = 0x10000u;
	const uint32_t height = 0xc000u;
	struct bo bo = make_bo(stride, height, DRM_FORMAT_NV12);

	/*
	 * Each plane size fits in 32 bits (Y: 0xc0000000, UV: 0x60000000),
	 * but their sum does not. Verify bo->meta is left untouched.
	 */
	EXPECT_EQ(drv_bo_from_format(&bo, stride, 1, height, DRM_FORMAT_NV12), -EINVAL);
	EXPECT_EQ(bo.meta.strides[0], 0u);
	EXPECT_EQ(bo.meta.sizes[0], 0u);
	EXPECT_EQ(bo.meta.total_size, 0u);
}

TEST(drv_helpers_unit_test, bo_from_format_and_padding_rejects_padding_overflow)
{
	const uint32_t stride = 0x20000u;
	const uint32_t height = 0x7fffu;
	uint32_t padding[DRV_MAX_PLANES] = { 0x30000u, 0, 0, 0 };
	struct bo bo = make_bo(stride / 4u, height, DRM_FORMAT_ARGB8888);

	/* stride * height fits in 32 bits, but not once padding is added. */
	EXPECT_EQ(
	    drv_bo_from_format_and_padding(&bo, stride, 1, height, DRM_FORMAT_ARGB8888, padding),
	    -EINVAL);
	EXPECT_EQ(bo.meta.total_size, 0u);
}
