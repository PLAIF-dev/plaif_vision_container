#pragma once

#include <plaif_vision_storage/interface/block-accessor.h>
#include <plaif_vision_storage/plaif-vision-storage-export.h>
#include <plaif_vision_storage/storage-config.h>

#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/read_block.hpp>
#include <plaif_vision_msgs/srv/write_block.hpp>
#include <rclcpp/rclcpp.hpp>

namespace plaif::storage::infra {

class PLAIF_VISION_STORAGE_NO_EXPORT BlockAccessor final : public IBlockAccessor {
 public:
  BlockAccessor(rclcpp::Node&                          node,
                StorageConfig                          cfg,
                std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~BlockAccessor() override;

  BlockAccessor(const BlockAccessor&)                    = delete;
  auto operator=(const BlockAccessor&) -> BlockAccessor& = delete;
  BlockAccessor(BlockAccessor&&)                         = delete;
  auto operator=(BlockAccessor&&) -> BlockAccessor&      = delete;

  [[nodiscard]] auto Write(const BlockHandle& handle,
                           ConstByteSpan      src,
                           std::int64_t       timeout_ms) -> BlockStatus override;
  [[nodiscard]] auto Read(const BlockHandle& handle,
                          MutableByteSpan    dst,
                          std::int64_t       timeout_ms) -> BlockStatus override;

 private:
  using WriteBlockSrv = plaif_vision_msgs::srv::WriteBlock;
  using ReadBlockSrv  = plaif_vision_msgs::srv::ReadBlock;

  StorageConfig cfg_;
  bool          valid_cfg_{false};

  rclcpp::CallbackGroup::SharedPtr         cb_group_;
  rclcpp::Client<WriteBlockSrv>::SharedPtr write_client_;
  rclcpp::Client<ReadBlockSrv>::SharedPtr  read_client_;
};

}
