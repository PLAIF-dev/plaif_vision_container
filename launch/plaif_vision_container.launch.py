from launch import LaunchDescription
from launch_ros.actions import ComposableNodeContainer
from launch_ros.descriptions import ComposableNode


def generate_launch_description():
    container = ComposableNodeContainer(
        name="plaif_vision_container",
        namespace="",
        package="rclcpp_components",
        executable="component_container_mt",
        composable_node_descriptions=[
            ComposableNode(
                package="plaif_vision_container",
                plugin="plaif_vision_container::CameraComponent",
                name="camera_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
            ComposableNode(
                package="plaif_vision_container",
                plugin="plaif_vision_container::SegmentationComponent",
                name="segmentation_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
            ComposableNode(
                package="plaif_vision_container",
                plugin="plaif_vision_container::PolishingComponent",
                name="polishing_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
            ComposableNode(
                package="plaif_vision_container",
                plugin="plaif_vision_container::CoordinatorComponent",
                name="coordinator_node",
                extra_arguments=[{"use_intra_process_comms": True}],
            ),
        ],
        output="screen",
    )
    return LaunchDescription([container])
