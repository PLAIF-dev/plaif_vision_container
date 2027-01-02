#include <plaif_vision_storage/block-storage-factory.h>

#include <memory>
#include <utility>

#include "infra/storage/block-accessor.h"
#include "infra/storage/block-storage.h"

namespace plaif::storage {

auto BlockStorageFactory::CreateStorage(rclcpp::Node&                          node,
                                        StorageConfig                          cfg,
                                        std::shared_ptr<rclcpp::CallbackGroup> cb_group) -> std::shared_ptr<IBlockStorage> {
  return std::make_shared<infra::BlockStorage>(node, std::move(cfg), std::move(cb_group));
}

auto BlockStorageFactory::CreateAccessor(rclcpp::Node&                          node,
                                         StorageConfig                          cfg,
                                         std::shared_ptr<rclcpp::CallbackGroup> cb_group) -> std::shared_ptr<IBlockAccessor> {
  return std::make_shared<infra::BlockAccessor>(node, std::move(cfg), std::move(cb_group));
}

}
