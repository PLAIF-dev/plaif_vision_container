from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(
            package="plaif_vision_container",
            executable="plaif_vision_container_node",
            name="plaif_vision_container",
            output="screen",
        )
    ])
