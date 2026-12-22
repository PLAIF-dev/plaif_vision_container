from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(
            package="plaif_vision_container",
            executable="vision_container_node",
            output="screen",
        ),
    ])
