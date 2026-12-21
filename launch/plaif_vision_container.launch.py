from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node

from launch import LaunchDescription


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument("config_dir", default_value=""),
        DeclareLaunchArgument("use_logging_stubs", default_value="true"),
        DeclareLaunchArgument("frame_width", default_value="2448"),
        DeclareLaunchArgument("frame_height", default_value="2048"),
        DeclareLaunchArgument("settings_yml_path", default_value=""),
        DeclareLaunchArgument("seg_threshold", default_value="0.5"),
        DeclareLaunchArgument("artifact_dir", default_value=""),
        DeclareLaunchArgument("model_runtime_root", default_value=""),
        DeclareLaunchArgument("model_family", default_value=""),
        DeclareLaunchArgument("model_task", default_value=""),
        DeclareLaunchArgument("model_bundle", default_value=""),
        DeclareLaunchArgument("goal_accept_settle_ms", default_value="10"),
        DeclareLaunchArgument("feedback_settle_ms", default_value="10"),
        DeclareLaunchArgument("cancel_deadline_ms", default_value="1000"),
        DeclareLaunchArgument("shutdown_on_gpu_fault", default_value="true"),
        Node(
            package="plaif_vision_container",
            executable="plaif_vision_container_node",
            name="plaif_vision_container",
            output="screen",
            parameters=[{
                "config_dir": LaunchConfiguration("config_dir"),
                "use_logging_stubs": LaunchConfiguration("use_logging_stubs"),
                "frame_width": LaunchConfiguration("frame_width"),
                "frame_height": LaunchConfiguration("frame_height"),
                "settings_yml_path": LaunchConfiguration("settings_yml_path"),
                "seg_threshold": LaunchConfiguration("seg_threshold"),
                "artifact_dir": LaunchConfiguration("artifact_dir"),
                "model_runtime_root": LaunchConfiguration("model_runtime_root"),
                "model_family": LaunchConfiguration("model_family"),
                "model_task": LaunchConfiguration("model_task"),
                "model_bundle": LaunchConfiguration("model_bundle"),
                "goal_accept_settle_ms": LaunchConfiguration("goal_accept_settle_ms"),
                "feedback_settle_ms": LaunchConfiguration("feedback_settle_ms"),
                "cancel_deadline_ms": LaunchConfiguration("cancel_deadline_ms"),
                "shutdown_on_gpu_fault": LaunchConfiguration("shutdown_on_gpu_fault"),
            }],
        ),
    ])
