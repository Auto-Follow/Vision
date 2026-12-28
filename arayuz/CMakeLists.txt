cmake_minimum_required(VERSION 3.22)
project(auto-follow-arayuz CXX)

# Auto-Follow general ground interface (roadmap m20): one window for the simulation and for real flight.
# Qt Quick 5.15 + C++17. Uses only the system packages pinned in Autopilot tez/env/VERSIONS.md: Qt 5.15.13 (Quick,
# QuickControls2, DBus, Network, Test), gz-transport13 / gz-msgs10 (Gazebo Harmonic), GStreamer 1.24.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt5 5.15 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)
find_package(gz-transport13 REQUIRED)
find_package(gz-msgs10 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED IMPORTED_TARGET gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0)

set(AF_WARNINGS -Wall -Wextra -Werror)

# Everything but main(): the window program and the unit tests link the same code.
add_library(af_core STATIC
	src/app_settings.cpp
	src/attitude_view_3d.cpp
	src/block_catalog.cpp
	src/block_io.cpp
	src/block_file.cpp
	src/camera_image_provider.cpp
	src/camera_item.cpp
	src/camera_source.cpp
	src/frame_history.cpp
	src/flight_log.cpp
	src/graphics_card.cpp
	src/health.cpp
	src/launcher.cpp
	src/layout_store.cpp
	src/mavlink_decoder.cpp
	src/mavlink_source.cpp
	src/metrics.cpp
	src/model_check.cpp
	src/module_code.cpp
	src/pipeline.cpp
	src/portal_file_chooser.cpp
	src/presets.cpp
	src/process_finder.cpp
	src/px4_bridge.cpp
	src/px4_command.cpp
	src/px4_params.cpp
	src/recorded_scene.cpp
	src/records.cpp
	src/replay_video.cpp
	src/repo_versions.cpp
	src/scenario_driver.cpp
	src/scene_source.cpp
	src/settings_channel.cpp
	src/setup_check.cpp
	src/signal_watch.cpp
	src/sim_blocks.cpp
	src/sim_control.cpp
	src/sim_helpers.cpp
	src/sim_launch.cpp
	src/sim_status.cpp
	src/single_instance.cpp
	src/status_summary.cpp
	src/stop_all.cpp
	src/trial_timeline.cpp
	src/ui_scale.cpp
	src/view_geometry.cpp
	src/vision_status.cpp
	src/vision_status_source.cpp
)
target_include_directories(af_core PUBLIC src)
target_link_libraries(af_core PUBLIC
	Qt5::Core Qt5::Gui Qt5::Network Qt5::Qml Qt5::Quick Qt5::QuickControls2 Qt5::DBus Qt5::Test
	gz-transport13::gz-transport13 gz-msgs10::gz-msgs10 PkgConfig::GST)
target_compile_options(af_core PRIVATE ${AF_WARNINGS})

add_executable(auto-follow-arayuz src/main.cpp resources.qrc)
target_link_libraries(auto-follow-arayuz PRIVATE af_core)
target_compile_options(auto-follow-arayuz PRIVATE ${AF_WARNINGS})
# its name until 23.12.2026: menu entries and links made before go on working; goes after the next tag (tez-sitl-*)
add_custom_command(TARGET auto-follow-arayuz POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E create_symlink auto-follow-arayuz $<TARGET_FILE_DIR:auto-follow-arayuz>/af_arayuz)

# Test camera for measurements without a simulation: publishes frames like the sim's camera (gz-transport).
add_executable(af_fake_camera tools/fake_camera.cpp)
target_link_libraries(af_fake_camera PRIVATE Qt5::Gui gz-transport13::gz-transport13 gz-msgs10::gz-msgs10)
target_compile_options(af_fake_camera PRIVATE ${AF_WARNINGS})

enable_testing()
add_subdirectory(tests)
