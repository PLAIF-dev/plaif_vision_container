from launch import LaunchDescription
from launch_ros.actions import ComposableNodeContainer
from launch_ros.descriptions import ComposableNode


def generate_launch_description():
    container = ComposableNodeContainer(
        name="vision_container",
        namespace="",
        package="rclcpp_components",
        executable="component_container_mt",
        composable_node_descriptions=[
            ComposableNode(
                package="plaif_vision_coordinator",
                plugin="vision::ros2::CoordinatorNode",
                name="coordinator_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
            ComposableNode(
                package="plaif_vision_camera",
                plugin="vision::ros2::CameraNode",
                name="camera_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
            ComposableNode(
                package="plaif_vision_segmentation",
                plugin="vision::ros2::SegmentationNode",
                name="segmentation_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
            ComposableNode(
                package="plaif_vision_polishing",
                plugin="vision::ros2::PolishingNode",
                name="polishing_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
        ],
        output="screen",
    )
    return LaunchDescription([container])
