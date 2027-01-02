#pragma once

#include <plaif_vision_storage/interface/block-accessor.h>
#include <plaif_vision_storage/interface/block-storage.h>
#include <plaif_vision_storage/plaif-vision-storage-export.h>
#include <plaif_vision_storage/storage-config.h>

#include <memory>

namespace rclcpp {
class CallbackGroup;
class Node;
}

namespace plaif::storage {

class PLAIF_VISION_STORAGE_EXPORT BlockStorageFactory final {
 public:
  BlockStorageFactory() = delete;

  [[nodiscard]] static auto CreateStorage(rclcpp::Node&                          node,
                                          StorageConfig                          cfg      = {},
                                          std::shared_ptr<rclcpp::CallbackGroup> cb_group = nullptr) -> std::shared_ptr<IBlockStorage>;

  [[nodiscard]] static auto CreateAccessor(rclcpp::Node&                          node,
                                           StorageConfig                          cfg      = {},
                                           std::shared_ptr<rclcpp::CallbackGroup> cb_group = nullptr) -> std::shared_ptr<IBlockAccessor>;
};

}
