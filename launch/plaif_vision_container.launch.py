from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue

from launch import LaunchDescription


def generate_launch_description():
    args = [
        DeclareLaunchArgument("config_dir", default_value=""),
        DeclareLaunchArgument("use_logging_stubs", default_value="true"),
        DeclareLaunchArgument("frame_width", default_value="2448"),
        DeclareLaunchArgument("frame_height", default_value="2048"),
        DeclareLaunchArgument("settings_yml_path", default_value=""),
        DeclareLaunchArgument("artifact_dir", default_value=""),
        DeclareLaunchArgument("artifact_retention_days", default_value="180"),
        DeclareLaunchArgument("goal_accept_settle_ms", default_value="10"),
        DeclareLaunchArgument("feedback_settle_ms", default_value="10"),
        DeclareLaunchArgument("cancel_deadline_ms", default_value="5000"),
        DeclareLaunchArgument("max_route_bytes", default_value="4194304"),
        DeclareLaunchArgument("preliminary_coverage_threshold", default_value="0.005"),
        DeclareLaunchArgument("scanline_step_px", default_value="16.0"),
        DeclareLaunchArgument("shutdown_on_gpu_fault", default_value="true"),
        DeclareLaunchArgument("model_runtime_root", default_value=""),
        DeclareLaunchArgument("model_family", default_value=""),
        DeclareLaunchArgument("model_task", default_value=""),
        DeclareLaunchArgument("model_bundle", default_value=""),
    ]

    node = Node(
        package="plaif_vision_container",
        executable="plaif_vision_container_node",
        name="plaif_vision_container",
        output="screen",
        parameters=[{
            "config_dir": ParameterValue(LaunchConfiguration("config_dir"), value_type=str),
            "use_logging_stubs": ParameterValue(LaunchConfiguration("use_logging_stubs"), value_type=bool),
            "frame_width": ParameterValue(LaunchConfiguration("frame_width"), value_type=int),
            "frame_height": ParameterValue(LaunchConfiguration("frame_height"), value_type=int),
            "settings_yml_path": ParameterValue(LaunchConfiguration("settings_yml_path"), value_type=str),
            "artifact_dir": ParameterValue(LaunchConfiguration("artifact_dir"), value_type=str),
            "artifact_retention_days": ParameterValue(LaunchConfiguration("artifact_retention_days"), value_type=int),
            "goal_accept_settle_ms": ParameterValue(LaunchConfiguration("goal_accept_settle_ms"), value_type=int),
            "feedback_settle_ms": ParameterValue(LaunchConfiguration("feedback_settle_ms"), value_type=int),
            "cancel_deadline_ms": ParameterValue(LaunchConfiguration("cancel_deadline_ms"), value_type=int),
            "max_route_bytes": ParameterValue(LaunchConfiguration("max_route_bytes"), value_type=int),
            "preliminary_coverage_threshold": ParameterValue(LaunchConfiguration("preliminary_coverage_threshold"), value_type=float),
            "scanline_step_px": ParameterValue(LaunchConfiguration("scanline_step_px"), value_type=float),
            "shutdown_on_gpu_fault": ParameterValue(LaunchConfiguration("shutdown_on_gpu_fault"), value_type=bool),
            "model_runtime_root": ParameterValue(LaunchConfiguration("model_runtime_root"), value_type=str),
            "model_family": ParameterValue(LaunchConfiguration("model_family"), value_type=str),
            "model_task": ParameterValue(LaunchConfiguration("model_task"), value_type=str),
            "model_bundle": ParameterValue(LaunchConfiguration("model_bundle"), value_type=str),
        }],
    )

    return LaunchDescription(args + [node])
