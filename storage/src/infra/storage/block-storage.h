#pragma once

#include <plaif_vision_storage/interface/block-storage.h>
#include <plaif_vision_storage/plaif-vision-storage-export.h>
#include <plaif_vision_storage/storage-config.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <plaif_vision_msgs/srv/read_block.hpp>
#include <plaif_vision_msgs/srv/write_block.hpp>
#include <rclcpp/rclcpp.hpp>

#include "domain/slot-store.h"

namespace plaif::storage::infra {

class PLAIF_VISION_STORAGE_NO_EXPORT BlockStorage final : public IBlockStorage {
 public:
  BlockStorage(rclcpp::Node&                          node,
               StorageConfig                          cfg,
               std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~BlockStorage() override;

  BlockStorage(const BlockStorage&)                    = delete;
  auto operator=(const BlockStorage&) -> BlockStorage& = delete;
  BlockStorage(BlockStorage&&)                         = delete;
  auto operator=(BlockStorage&&) -> BlockStorage&      = delete;

  [[nodiscard]] static auto IsValidConfig(const StorageConfig& cfg) -> bool;

  [[nodiscard]] auto Allocate(std::uint64_t bytes) -> std::optional<BlockId> override;
  [[nodiscard]] auto Initialize() -> bool override;
  auto               Deinitialize() -> void override;
  [[nodiscard]] auto GetHandle(BlockId id) const -> std::optional<BlockHandle> override;

 private:
  using WriteBlockSrv = plaif_vision_msgs::srv::WriteBlock;
  using ReadBlockSrv  = plaif_vision_msgs::srv::ReadBlock;

  StorageConfig cfg_;
  bool          valid_cfg_{false};

  std::shared_ptr<domain::SlotStore>        store_;
  rclcpp::CallbackGroup::SharedPtr          cb_group_;
  rclcpp::Service<WriteBlockSrv>::SharedPtr write_service_;
  rclcpp::Service<ReadBlockSrv>::SharedPtr  read_service_;
};

}
