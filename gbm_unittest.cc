/* Copyright 2023 The ChromiumOS Authors
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 *
 * Test gbm.h module code using gtest.
 */

#include <cerrno>
#include <drm/drm_fourcc.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <xf86drm.h>

#include "gbm.h"
#include "util.h"

class MockDrm
{
      public:
	MOCK_METHOD(drmVersionPtr, drmGetVersion, (int fd));
	MOCK_METHOD(void, drmFreeVersion, (drmVersionPtr v));
};

// Define a mock version of drmGetVersion
drmVersionPtr drmGetVersion(int fd)
{
	drmVersionPtr mock_version = new drmVersion();
	mock_version->name = "Mock Backend";
	return mock_version;
}

// Define a mock version of drmFreeVersion
void drmFreeVersion(drmVersionPtr v)
{
	delete (v);
}

/* TODO : This is a protocol to add unit tests for the public APIs in minigbm.
 *
 * The ultimate goal would be cover more APIs and the input combinations.
 * Set fd to 0 for now, it doesn't have any particular meaning
 */

TEST(gbm_unit_test, create_device)
{
	MockDrm mock_drm; // Create a mock object

	EXPECT_CALL(mock_drm, drmGetVersion(testing::_))
	    .WillRepeatedly(testing::Invoke(&mock_drm, &MockDrm::drmGetVersion));

	struct gbm_device *gbm_device = gbm_create_device(0);

	ASSERT_TRUE(gbm_device);

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, valid_fd)
{
	MockDrm mock_drm; // Create a mock object

	EXPECT_CALL(mock_drm, drmGetVersion(testing::_))
	    .WillRepeatedly(testing::Invoke(&mock_drm, &MockDrm::drmGetVersion));
	struct gbm_device *gbm_device = gbm_create_device(99);
	int fd = gbm_device_get_fd(gbm_device);

	ASSERT_EQ(fd, 99);

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, valid_backend_name)
{
	MockDrm mock_drm; // Create a mock object

	EXPECT_CALL(mock_drm, drmGetVersion(testing::_))
	    .WillRepeatedly(testing::Invoke(&mock_drm, &MockDrm::drmGetVersion));
	struct gbm_device *gbm_device = gbm_create_device(0);
	const char *backend_name = gbm_device_get_backend_name(gbm_device);

	ASSERT_STREQ(backend_name, "Mock Backend");

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, align_64bit_with_uint32_alignment)
{
	const uint64_t near_4gib = 0xfffff001ull;
	const uint64_t above_4gib = 0x100000001ull;
	const uint32_t align = 4096u;

	EXPECT_EQ(ALIGN(near_4gib, align), 0x100000000ull);
	EXPECT_EQ(ALIGN(above_4gib, align), 0x100001000ull);
	EXPECT_EQ(ALIGN(100u, 64u), 128u);
}

TEST(gbm_unit_test, create_bo)
{
	struct gbm_device *gbm_device = gbm_create_device(0);
	ASSERT_TRUE(gbm_device);

	struct gbm_bo *bo =
	    gbm_bo_create(gbm_device, 256, 256, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING);
	ASSERT_TRUE(bo);
	EXPECT_EQ(gbm_bo_get_width(bo), 256u);
	EXPECT_EQ(gbm_bo_get_height(bo), 256u);
	EXPECT_EQ(gbm_bo_get_stride(bo), 1024u);
	EXPECT_EQ(gbm_bo_get_plane_size(bo, 0), 1024u * 256u);
	gbm_bo_destroy(bo);

	bo = gbm_bo_create(gbm_device, 64, 64, GBM_FORMAT_NV12, GBM_BO_USE_TEXTURING);
	ASSERT_TRUE(bo);
	EXPECT_EQ(gbm_bo_get_plane_count(bo), 2);
	EXPECT_EQ(gbm_bo_get_stride_for_plane(bo, 0), 64u);
	EXPECT_EQ(gbm_bo_get_offset(bo, 0), 0u);
	EXPECT_EQ(gbm_bo_get_plane_size(bo, 0), 64u * 64u);
	EXPECT_EQ(gbm_bo_get_stride_for_plane(bo, 1), 64u);
	EXPECT_EQ(gbm_bo_get_offset(bo, 1), 64u * 64u);
	EXPECT_EQ(gbm_bo_get_plane_size(bo, 1), 64u * 32u);
	gbm_bo_destroy(bo);

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, create_bo_rejects_zero_dimensions)
{
	struct gbm_device *gbm_device = gbm_create_device(0);
	ASSERT_TRUE(gbm_device);

	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, 0, 64, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, 64, 0, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	const uint64_t linear_mod = DRM_FORMAT_MOD_LINEAR;
	errno = 0;
	EXPECT_EQ(
	    gbm_bo_create_with_modifiers(gbm_device, 0, 64, GBM_FORMAT_ARGB8888, &linear_mod, 1),
	    nullptr);
	EXPECT_EQ(errno, EINVAL);

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, create_bo_rejects_overflowing_dimensions)
{
	struct gbm_device *gbm_device = gbm_create_device(0);
	ASSERT_TRUE(gbm_device);

	/* Stride exceeds 32 bits: 0x40000001 pixels * 4 bytes per pixel. */
	errno = 0;
	EXPECT_EQ(
	    gbm_bo_create(gbm_device, 0x40000001u, 1, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING),
	    nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* Single-plane size exceeds 32 bits: 0x8001 * 4 * 0x8000. */
	errno = 0;
	EXPECT_EQ(
	    gbm_bo_create(gbm_device, 0x8001u, 0x8000u, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING),
	    nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* Both NV12 planes fit in 32 bits individually, but their sum does not. */
	errno = 0;
	EXPECT_EQ(
	    gbm_bo_create(gbm_device, 0x10000u, 0xc000u, GBM_FORMAT_NV12, GBM_BO_USE_TEXTURING),
	    nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* Subsampled chroma stride exceeds 32 bits when width is UINT32_MAX. */
	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, 0xffffffffu, 1, GBM_FORMAT_NV12, GBM_BO_USE_TEXTURING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* Same check applies to gbm_bo_create_with_modifiers(). */
	const uint64_t linear_mod = DRM_FORMAT_MOD_LINEAR;
	errno = 0;
	EXPECT_EQ(gbm_bo_create_with_modifiers(gbm_device, 0x8001u, 0x8000u, GBM_FORMAT_ARGB8888,
					       &linear_mod, 1),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, create_bo_enforces_texture_2d_and_blob_limits)
{
	struct gbm_device *gbm_device = gbm_create_device(0);
	ASSERT_TRUE(gbm_device);

	/* 2D buffer at the default 16384 limit succeeds. */
	struct gbm_bo *bo =
	    gbm_bo_create(gbm_device, 16384, 16384, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING);
	ASSERT_TRUE(bo);
	gbm_bo_destroy(bo);

	/* 2D dimensions exceeding the default 16384 limit are rejected. */
	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, 16385, 1, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, 1, 16385, GBM_FORMAT_ARGB8888, GBM_BO_USE_RENDERING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* 1D DRM_FORMAT_R8 blob (height == 1) may exceed the 2D texture limit. */
	bo = gbm_bo_create(gbm_device, 65536, 1, GBM_FORMAT_R8, GBM_BO_USE_TEXTURING);
	ASSERT_TRUE(bo);
	EXPECT_EQ(gbm_bo_get_width(bo), 65536u);
	EXPECT_EQ(gbm_bo_get_height(bo), 1u);
	gbm_bo_destroy(bo);

	/* 2D DRM_FORMAT_R8 buffer (height > 1) is still subject to the 2D texture limit. */
	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, 16385, 2, GBM_FORMAT_R8, GBM_BO_USE_TEXTURING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* 1D blob exceeding the max blob size is rejected. */
	errno = 0;
	EXPECT_EQ(gbm_bo_create(gbm_device, UINT32_MAX, 1, GBM_FORMAT_R8, GBM_BO_USE_TEXTURING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	gbm_device_destroy(gbm_device);
}

TEST(gbm_unit_test, import_bo_rejects_invalid_dimensions)
{
	struct gbm_device *gbm_device = gbm_create_device(0);
	ASSERT_TRUE(gbm_device);

	struct gbm_import_fd_data import_data = {};
	import_data.fd = -1;
	import_data.format = GBM_FORMAT_ARGB8888;
	import_data.stride = 256;

	/* Zero dimensions are rejected before touching backend bo_import. */
	import_data.width = 0;
	import_data.height = 64;
	errno = 0;
	EXPECT_EQ(gbm_bo_import(gbm_device, GBM_BO_IMPORT_FD, &import_data, GBM_BO_USE_RENDERING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	/* Dimensions exceeding the 2D texture limit are rejected on import as well. */
	import_data.width = 16385;
	import_data.height = 64;
	errno = 0;
	EXPECT_EQ(gbm_bo_import(gbm_device, GBM_BO_IMPORT_FD, &import_data, GBM_BO_USE_RENDERING),
		  nullptr);
	EXPECT_EQ(errno, EINVAL);

	gbm_device_destroy(gbm_device);
}
