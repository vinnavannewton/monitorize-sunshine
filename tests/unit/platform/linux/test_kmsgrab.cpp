/**
 * @file tests/unit/platform/linux/test_kmsgrab.cpp
 * @brief Tests for Linux KMS capture card selection.
 */
#ifdef SUNSHINE_BUILD_DRM
  // test includes
  #include "../../../tests_common.h"

  // standard includes
  #include <array>

  // local includes
  #include <src/platform/linux/kmsgrab.h>

TEST(KmsGrabCardSelectionTest, KeepsRequestedVkmsCardForCudaEncoder) {
  EXPECT_TRUE(platf::kms::should_include_card_for_capture(platf::kms::card_filter_e::nvidia_only, false, true, false));
}

TEST(KmsGrabCardSelectionTest, FiltersUnselectedNonNvidiaCardForCudaEncoderAutoSelection) {
  EXPECT_FALSE(platf::kms::should_include_card_for_capture(platf::kms::card_filter_e::nvidia_only, false, false, false));
}

TEST(KmsGrabCardSelectionTest, KeepsNonNvidiaCardWhenNvencIsForced) {
  EXPECT_TRUE(platf::kms::should_include_card_for_capture(platf::kms::card_filter_e::nvidia_only, false, false, true));
}

TEST(KmsGrabCardSelectionTest, KeepsRequestedNvidiaCardForVaapiEncoder) {
  EXPECT_TRUE(platf::kms::should_include_card_for_capture(platf::kms::card_filter_e::non_nvidia_only, true, true, false));
}

TEST(KmsGrabCardSelectionTest, FiltersUnselectedNvidiaCardForVaapiEncoder) {
  EXPECT_FALSE(platf::kms::should_include_card_for_capture(platf::kms::card_filter_e::non_nvidia_only, true, false, false));
}

TEST(KmsGrabCardSelectionTest, KeepsOrdinarySystemMemoryCard) {
  EXPECT_TRUE(platf::kms::should_include_card_for_capture(platf::kms::card_filter_e::any, false, false, false));
}

TEST(KmsGrabInputGeometryTest, IgnoresDisabledPanelAndDetectsOriginChange) {
  struct Output {
    std::string_view name;
    struct {
      int offset_x, offset_y, logical_width, logical_height;
    } viewport;
  };
  const std::array extended {
    Output {"eDP-1", {0, 0, 1463, 914}},
    Output {"Virtual-1", {1463, 0, 1560, 720}},
  };
  const std::array isolated {
    Output {"eDP-1", {0, 0, 0, 0}},
    Output {"Virtual-1", {0, 0, 1560, 720}},
  };
  using platf::kms::input_geometry;
  using platf::kms::input_geometry_t;
  EXPECT_EQ(input_geometry(std::array {&extended[0], &extended[1]}, "Virtual-1"), (input_geometry_t {1463, 0, 1560, 720, 0, 0, 3023, 914}));
  EXPECT_EQ(input_geometry(std::array {&isolated[0], &isolated[1]}, "Virtual-1"), (input_geometry_t {0, 0, 1560, 720, 0, 0, 1560, 720}));
  EXPECT_EQ(input_geometry(std::array {&isolated[0], &isolated[1]}, "Virtual-2"), input_geometry_t {});
  EXPECT_EQ(input_geometry(std::array {&isolated[0], &isolated[1]}, "eDP-1"), input_geometry_t {});
  const std::array negative {
    Output {"Virtual-1", {-1560, -720, 1560, 720}},
    Output {"eDP-1", {0, 0, 1463, 914}},
  };
  EXPECT_EQ(input_geometry(std::array {&negative[0], &negative[1]}, "Virtual-1"), (input_geometry_t {-1560, -720, 1560, 720, -1560, -720, 3023, 1634}));
}
#endif
