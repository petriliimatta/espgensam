#pragma once

/// @file text_sensor.h
/// @brief Read-only Home Assistant view of explicit speaker store progress.
///
/// Subscribes to a protocol-core callback. Preset identity is shown by the Group Preset select
/// instead (see hub.h section 7).

#include "esphome/components/text_sensor/text_sensor.h"
#include "hub.h"

namespace esphome {
namespace gensam {

/// @brief Displays store progress, blocked operations and partial failures.
class GenSAMStoreStatusSensor : public text_sensor::TextSensor {
 public:
  /// @brief Subscribe to the hub's store result updates.
  /// @param hub Parent protocol hub.
  void set_hub(GenSAMHub *hub) {
    hub->add_store_status_callback([this](const std::string &value) { this->publish_state(value); });
    this->publish_state(hub->get_store_status());
  }
};

}  // namespace gensam
}  // namespace esphome
