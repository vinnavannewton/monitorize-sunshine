/**
 * @file src/platform/linux/kmsgrab.h
 * @brief Declarations shared by the Linux KMS capture implementation and tests.
 */
#pragma once

#include <algorithm>
#include <string_view>

namespace platf::kms {

  /**
   * @brief Logical placement of the captured output within the Wayland desktop.
   */
  struct input_geometry_t {
    int x {}, y {}, width {}, height {};
    int desktop_x {}, desktop_y {}, desktop_width {}, desktop_height {};

    bool operator==(const input_geometry_t &) const = default;
  };

  /**
   * @brief Match an active Wayland output and calculate the logical desktop bounds.
   * @param outputs Monitors reported by the compositor.
   * @param connector Exact name of the DRM capture connector.
   * @return Input geometry, or empty geometry if the target cannot be matched.
   */
  template<class Outputs>
  input_geometry_t input_geometry(const Outputs &outputs, std::string_view connector) {
    input_geometry_t geometry;
    bool first = true;
    int right = 0, bottom = 0;
    for (const auto &output : outputs) {
      const auto &port = output->viewport;
      if (port.logical_width <= 0 || port.logical_height <= 0) {
        continue;
      }
      if (output->name == connector) {
        geometry.x = port.offset_x;
        geometry.y = port.offset_y;
        geometry.width = port.logical_width;
        geometry.height = port.logical_height;
      }
      geometry.desktop_x = first ? port.offset_x : std::min(geometry.desktop_x, port.offset_x);
      geometry.desktop_y = first ? port.offset_y : std::min(geometry.desktop_y, port.offset_y);
      const int output_right = port.offset_x + port.logical_width;
      const int output_bottom = port.offset_y + port.logical_height;
      right = first ? output_right : std::max(right, output_right);
      bottom = first ? output_bottom : std::max(bottom, output_bottom);
      first = false;
    }
    if (!geometry.width) {
      return {};
    }
    geometry.desktop_width = right - geometry.desktop_x;
    geometry.desktop_height = bottom - geometry.desktop_y;
    return geometry;
  }

  /**
   * @brief Encoder-driven DRM card filter applied during KMS enumeration.
   */
  enum class card_filter_e {
    any,  ///< Accept cards from any DRM driver.
    nvidia_only,  ///< Accept NVIDIA cards unless the selected connector requires another card.
    non_nvidia_only,  ///< Reject NVIDIA cards unless the selected connector requires one.
  };

  /**
   * @brief Decide whether a DRM card should remain available to KMS capture.
   * @details A card containing the explicitly requested display is retained even
   *          when the encoder memory type would normally filter that card out.
   *
   * @param filter Encoder-driven DRM card filter.
   * @param card_is_nvidia Whether the DRM card is driven by NVIDIA.
   * @param contains_requested_display Whether the card owns the requested connector.
   * @param nvenc_forced Whether NVENC was explicitly selected in the configuration.
   * @return True when the DRM card should be enumerated for capture.
   */
  inline bool should_include_card_for_capture(
    card_filter_e filter,
    bool card_is_nvidia,
    bool contains_requested_display,
    bool nvenc_forced
  ) {
    if (contains_requested_display) {
      return true;
    }

    if (filter == card_filter_e::nvidia_only && !card_is_nvidia) {
      return nvenc_forced;
    }

    if (filter == card_filter_e::non_nvidia_only && card_is_nvidia) {
      return false;
    }

    return true;
  }

}  // namespace platf::kms
