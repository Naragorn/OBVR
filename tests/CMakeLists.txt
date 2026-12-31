cmake_minimum_required(VERSION 3.20)

# A standalone project, deliberately not part of the DLL build.
#
# OBVR.dll is compiled for 32-bit Windows, while the tests run natively on the
# development machine. Doing both in one CMake run would mean driving two
# toolchains at once.
#
# Natively, but 32-bit: the tests check the layouts of the mirrored Windows,
# Direct3D and OpenVR structures, and those hold for the pointer size the DLL
# is built for. On Windows that is -A Win32 or a vcvars32 shell; on Linux it
# is clang with -m32. GCC is out, because it does not know the __stdcall and
# __cdecl keyword spelling the mirrored interfaces are declared with. The
# tests that go through Win32 itself (file writing, module paths, virtual
# memory) stay behind WIN32 so that the rest still runs on Linux; see
# docs/linux.md.
#
#   cmake -B build-tests tests                                            (Windows, vcvars32)
#   cmake -B build-tests tests -A Win32                                   (Windows, VS generator)
#   cmake -B build-tests tests -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-m32   (Linux)
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure

# miniz (third_party/miniz, the dome's packing) is C. Its compiler and flags
# follow the C++ ones unless given, so that the command lines above - and a
# build folder configured before C came in - still build it 32-bit with clang.
if(NOT CMAKE_C_COMPILER AND CMAKE_CXX_COMPILER MATCHES "clang\\+\\+$")
	string(REGEX REPLACE "\\+\\+$" "" OBVR_TESTS_C_COMPILER "${CMAKE_CXX_COMPILER}")
	set(CMAKE_C_COMPILER "${OBVR_TESTS_C_COMPILER}" CACHE FILEPATH "the C compiler, clang as the C++ one")
endif()
if(NOT DEFINED CMAKE_C_FLAGS AND DEFINED CMAKE_CXX_FLAGS)
	set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS}" CACHE STRING "the C flags, as the C++ ones")
endif()

project(OBVRTests LANGUAGES CXX C)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
	message(FATAL_ERROR
		"The OBVR tests must be built 32-bit, found: ${CMAKE_SIZEOF_VOID_P}*8 bit.\n"
		"MSVC:  cmake -B build-tests tests -A Win32 (or configure from a vcvars32 shell)\n"
		"Linux: cmake -B build-tests tests -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-m32")
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	message(FATAL_ERROR
		"GCC cannot build the OBVR tests: the mirrored Windows interfaces are declared "
		"with the __stdcall and __cdecl keywords, which GCC only knows as attributes.\n"
		"Use clang: cmake -B build-tests tests -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-m32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_executable(trampoline_test
	TrampolineTest.cpp
	../src/camera/CameraTrampoline.cpp
	../src/camera/CastTrampoline.cpp
	../src/game/WorldPickTrampoline.cpp
	../src/core/CodeWriter.cpp
)

target_include_directories(trampoline_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(trampoline_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME trampoline COMMAND trampoline_test)

add_executable(entry_detour_test
	EntryDetourTest.cpp
	../src/core/EntryDetour.cpp
	../src/core/CodeWriter.cpp
)

target_include_directories(entry_detour_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(entry_detour_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME entry_detour COMMAND entry_detour_test)

add_executable(culling_sync_test CullingSyncTest.cpp)

target_include_directories(culling_sync_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(culling_sync_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME culling_sync COMMAND culling_sync_test)

add_executable(around_call_test
	AroundCallTest.cpp
	../src/core/AroundCall.cpp
	../src/core/CodeWriter.cpp
)

target_include_directories(around_call_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(around_call_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME around_call COMMAND around_call_test)

add_executable(address_space_test AddressSpaceTest.cpp)

target_include_directories(address_space_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(address_space_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME address_space COMMAND address_space_test)

add_executable(quaternion_test
	QuaternionTest.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)

target_include_directories(quaternion_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(quaternion_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME quaternion COMMAND quaternion_test)

add_executable(rotation_test
	RotationTest.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)

target_include_directories(rotation_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(rotation_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME rotation COMMAND rotation_test)

add_executable(frame_logic_test
	FrameLogicTest.cpp
	../src/camera/FrameLogic.cpp
	../src/core/Rotation.cpp
)

target_include_directories(frame_logic_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(frame_logic_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME frame_logic COMMAND frame_logic_test)

add_executable(head_offset_test
	HeadOffsetTest.cpp
	../src/vr/HeadOffset.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)

target_include_directories(head_offset_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(head_offset_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME head_offset COMMAND head_offset_test)

add_executable(look_control_test
	LookControlTest.cpp
	../src/camera/LookControl.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)

target_include_directories(look_control_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(look_control_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME look_control COMMAND look_control_test)

add_executable(openvr_pose_test
	OpenVRPoseTest.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)

target_include_directories(openvr_pose_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(openvr_pose_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME openvr_pose COMMAND openvr_pose_test)

# The backend test calls LoadLibrary and therefore only builds on Windows,
# unlike the other tests which are plain arithmetic. Keeping it behind WIN32
# preserves the native test run on Linux, where the rest still applies.
if(WIN32)
	add_executable(openvr_backend_test
		OpenVRBackendTest.cpp
		WaterVRReplayStub.cpp
		../src/vr/OpenVRBackend.cpp
		../src/vr/OpenVRFramePoses.cpp
		../src/vr/OpenVRHandPoses.cpp
		../src/vr/OpenVRLibrary.cpp
		../src/vr/OpenVRControllerKind.cpp
		../src/core/SelfCheckNotes.cpp
		../src/perf/Profiler.cpp
		../src/perf/ProfileLogic.cpp
		../src/perf/GpuQueries.cpp
		../src/vr/Quaternion.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(openvr_backend_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(openvr_backend_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME openvr_backend COMMAND openvr_backend_test)

	# Config reads through GetPrivateProfileString, so this one is Windows only
	# as well.
	add_executable(config_test
		ConfigTest.cpp
		../src/core/Config.cpp
		../src/core/ConfigRead.cpp
		../src/core/ConfigSpell.cpp
		../src/core/ConfigTablet.cpp
		../src/core/ConfigHandHud.cpp
		../src/core/ConfigDebug.cpp
		../src/perf/ProfileLogic.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(config_test PRIVATE ../src)

	# The INI audit reads the shipped OBVR.ini from the repository.
	target_compile_definitions(config_test PRIVATE OBVR_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

	if(NOT MSVC)
		target_compile_options(config_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME config COMMAND config_test)

	# HeadTracker owns an OpenVRBackend, which calls LoadLibrary, so this one
	# is Windows only too. The OpenVR source is exercised in its unavailable
	# state, which is the state that matters for users without SteamVR.
	add_executable(head_tracker_test
		HeadTrackerTest.cpp
		WaterVRReplayStub.cpp
		../src/vr/HeadTracker.cpp
		../src/vr/HeadOffset.cpp
		../src/vr/OpenVRBackend.cpp
		../src/vr/OpenVRFramePoses.cpp
		../src/vr/OpenVRHandPoses.cpp
		../src/vr/OpenVRLibrary.cpp
		../src/vr/OpenVRControllerKind.cpp
		../src/core/SelfCheckNotes.cpp
		../src/perf/Profiler.cpp
		../src/perf/ProfileLogic.cpp
		../src/perf/GpuQueries.cpp
		../src/vr/Quaternion.cpp
		../src/core/Rotation.cpp
		../src/core/Smoothing.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(head_tracker_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(head_tracker_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME head_tracker COMMAND head_tracker_test)

	# Both anchors are built on GetModuleFileNameA, so Windows only.
	add_executable(plugin_path_test
		PluginPathTest.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
		../src/core/Log.cpp
	)

	target_include_directories(plugin_path_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(plugin_path_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME plugin_path COMMAND plugin_path_test)

	add_executable(crosshair_cache_test
		CrosshairCacheTest.cpp
		../src/render/CrosshairCache.cpp
	)

	target_include_directories(crosshair_cache_test PRIVATE ../src)

	if(MSVC)
		target_compile_options(crosshair_cache_test PRIVATE /EHsc)
	else()
		target_compile_options(crosshair_cache_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME crosshair_cache COMMAND crosshair_cache_test)
endif()

add_executable(test_pattern_test
	TestPatternTest.cpp
	../src/render/TestPattern.cpp
)

target_include_directories(test_pattern_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(test_pattern_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME test_pattern COMMAND test_pattern_test)

add_executable(submit_policy_test
	SubmitPolicyTest.cpp
	../src/render/SubmitPolicy.cpp
)

target_include_directories(submit_policy_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(submit_policy_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME submit_policy COMMAND submit_policy_test)

add_executable(eye_geometry_test
	EyeGeometryTest.cpp
	../src/render/EyeGeometry.cpp
)

target_include_directories(eye_geometry_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(eye_geometry_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME eye_geometry COMMAND eye_geometry_test)

# Links Log and PluginPath, which write and look up files through Win32, so
# Windows only.
if(WIN32)
	add_executable(game_device_test
		GameDeviceTest.cpp
		../src/render/GameDevice.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
	)

	target_include_directories(game_device_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(game_device_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME game_device COMMAND game_device_test)
endif()

add_executable(dxvk_interop_test
	DxvkInteropTest.cpp
)

target_include_directories(dxvk_interop_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(dxvk_interop_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME dxvk_interop COMMAND dxvk_interop_test)

add_executable(lock_ledger_test
	LockLedgerTest.cpp
)

target_include_directories(lock_ledger_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(lock_ledger_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME lock_ledger COMMAND lock_ledger_test)

add_executable(pointer_set_test
	PointerSetTest.cpp
)

target_include_directories(pointer_set_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(pointer_set_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME pointer_set COMMAND pointer_set_test)


add_executable(draw_hook_fast_path_test
	DrawHookFastPathTest.cpp
)

target_include_directories(draw_hook_fast_path_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(draw_hook_fast_path_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME draw_hook_fast_path COMMAND draw_hook_fast_path_test)


add_executable(stuck_arrow_test
	StuckArrowTest.cpp
)

target_include_directories(stuck_arrow_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stuck_arrow_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stuck_arrow COMMAND stuck_arrow_test)


add_executable(anchored_ref_test
	AnchoredRefTest.cpp
)

target_include_directories(anchored_ref_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(anchored_ref_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME anchored_ref COMMAND anchored_ref_test)


add_executable(bone_rebase_test
	BoneRebaseTest.cpp
)

target_include_directories(bone_rebase_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(bone_rebase_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME bone_rebase COMMAND bone_rebase_test)

# The name table is pure. ActiveMenuId, in the same file, reads Oblivion's
# memory through fixed addresses and stays untested - it links here and is
# never called, which is the same arrangement the other game-side files have.
# Links Log and PluginPath as game_device_test does, so Windows only.
if(WIN32)
	add_executable(menu_type_test
		MenuTypeTest.cpp
		../src/game/MenuType.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
	)

	target_include_directories(menu_type_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(menu_type_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME menu_type COMMAND menu_type_test)
endif()

add_executable(menu_shade_test
	MenuShadeTest.cpp
)

target_include_directories(menu_shade_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_shade_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_shade COMMAND menu_shade_test)

add_executable(d3d9_types_test
	D3D9TypesTest.cpp
)

target_include_directories(d3d9_types_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(d3d9_types_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME d3d9_types COMMAND d3d9_types_test)

add_executable(game_projection_test
	GameProjectionTest.cpp
	../src/render/GameProjection.cpp
)

target_include_directories(game_projection_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(game_projection_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME game_projection COMMAND game_projection_test)

if(WIN32)
	add_executable(present_hook_test
		PresentHookTest.cpp
		../src/render/PresentHook.cpp
		../src/perf/Profiler.cpp
		../src/perf/ProfileLogic.cpp
		../src/perf/GpuQueries.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(present_hook_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(present_hook_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME present_hook COMMAND present_hook_test)
endif()

# LayoutProbe writes its dump through CreateFileA and WriteFile, so Windows
# only.
if(WIN32)
	add_executable(layout_probe_test
		LayoutProbeTest.cpp
		../src/render/LayoutProbe.cpp
	)

	target_include_directories(layout_probe_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(layout_probe_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME layout_probe COMMAND layout_probe_test)
endif()

add_executable(game_camera_test
	GameCameraTest.cpp
	../src/game/GameCamera.cpp
)

target_include_directories(game_camera_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(game_camera_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME game_camera COMMAND game_camera_test)

# Only the pure walk over the setting list; resolving the collection in the
# game's memory needs the process and stays untested, like the probe's
# readback. The walk runs over lists this test builds itself, which is the
# point: every refusal flow can be exercised without an engine. Windows only
# because the walk logs its refusals, and the log writes through the plugin
# path - the same shape as config_test.
if(WIN32)
	add_executable(ini_settings_test
		IniSettingsTest.cpp
		../src/game/IniSettings.cpp
		../src/core/Log.cpp
		../src/core/Memory.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(ini_settings_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(ini_settings_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME ini_settings COMMAND ini_settings_test)

	# The decision half is pure; the file also carries the acting half, which
	# logs, so the same Windows-only linking as ini_settings applies.
	add_executable(ui_screen_size_test
		UiScreenSizeTest.cpp
		../src/render/UiScreenSize.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(ui_screen_size_test PRIVATE ../src)

	if(NOT MSVC)
		target_compile_options(ui_screen_size_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME ui_screen_size COMMAND ui_screen_size_test)
endif()

add_executable(menu_draw_test
	MenuDrawTest.cpp
	../src/ui/MenuFont.cpp
	../src/ui/MenuCanvas.cpp
)

target_include_directories(menu_draw_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_draw_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_draw COMMAND menu_draw_test)

add_executable(menu_model_test
	MenuModelTest.cpp
	../src/ui/MenuModel.cpp
)

target_include_directories(menu_model_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_model_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_model COMMAND menu_model_test)

add_executable(settings_list_test
	SettingsListTest.cpp
	../src/ui/SettingsList.cpp
	../src/ui/SettingsLookup.cpp
	../src/ui/MenuModel.cpp
)

target_include_directories(settings_list_test PRIVATE ../src)
# The pinned row list, tests/settings-rows.txt.
target_compile_definitions(settings_list_test PRIVATE OBVR_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

if(NOT MSVC)
	target_compile_options(settings_list_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME settings_list COMMAND settings_list_test)

add_executable(menu_painter_test
	MenuPainterTest.cpp
	../src/ui/MenuPainter.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
	../src/ui/MenuModel.cpp
)

target_include_directories(menu_painter_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_painter_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_painter COMMAND menu_painter_test)

add_executable(settings_menu_test
	SettingsMenuTest.cpp
	../src/ui/SettingsMenu.cpp
	../src/ui/SettingsList.cpp
	../src/ui/SettingsLookup.cpp
	../src/ui/MenuModel.cpp
)

target_include_directories(settings_menu_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(settings_menu_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME settings_menu COMMAND settings_menu_test)

add_executable(create_device_guard_test
	CreateDeviceGuardTest.cpp
	../src/render/CreateDeviceGuard.cpp
)

target_include_directories(create_device_guard_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(create_device_guard_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME create_device_guard COMMAND create_device_guard_test)

add_executable(hud_placement_test HudPlacementTest.cpp)

target_include_directories(hud_placement_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hud_placement_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hud_placement COMMAND hud_placement_test)

add_executable(create_device_slot_test
	CreateDeviceSlotTest.cpp
	../src/render/CreateDeviceSlot.cpp
	../src/render/CreateDeviceGuard.cpp
)

target_include_directories(create_device_slot_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(create_device_slot_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME create_device_slot COMMAND create_device_slot_test)

add_executable(branch_decode_test BranchDecodeTest.cpp)

target_include_directories(branch_decode_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(branch_decode_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME branch_decode COMMAND branch_decode_test)

add_executable(stall_detector_test StallDetectorTest.cpp)

target_include_directories(stall_detector_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stall_detector_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stall_detector COMMAND stall_detector_test)

add_executable(reload_gate_test ReloadGateTest.cpp)

target_include_directories(reload_gate_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(reload_gate_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME reload_gate COMMAND reload_gate_test)

add_executable(bracket_owner_test BracketOwnerTest.cpp)

target_include_directories(bracket_owner_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(bracket_owner_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME bracket_owner COMMAND bracket_owner_test)

add_executable(menu_pause_policy_test MenuPausePolicyTest.cpp)

target_include_directories(menu_pause_policy_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_pause_policy_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_pause_policy COMMAND menu_pause_policy_test)

add_executable(input_route_test InputRouteTest.cpp)

target_include_directories(input_route_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(input_route_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME input_route COMMAND input_route_test)

add_executable(game_keys_test GameKeysTest.cpp)

target_include_directories(game_keys_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(game_keys_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME game_keys COMMAND game_keys_test)

add_executable(hand_input_test HandInputTest.cpp)

target_include_directories(hand_input_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_input_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_input COMMAND hand_input_test)

add_executable(teleport_test TeleportTest.cpp)

target_include_directories(teleport_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(teleport_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME teleport COMMAND teleport_test)

add_executable(controller_actions_test ControllerActionsTest.cpp)
target_include_directories(controller_actions_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(controller_actions_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME controller_actions COMMAND controller_actions_test)

add_executable(grip_trace_test GripTraceTest.cpp)
target_include_directories(grip_trace_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grip_trace_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grip_trace COMMAND grip_trace_test)

add_executable(stick_turn_logic_test StickTurnLogicTest.cpp)
target_include_directories(stick_turn_logic_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(stick_turn_logic_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME stick_turn_logic COMMAND stick_turn_logic_test)

add_executable(grip_hold_test GripHoldTest.cpp)
target_include_directories(grip_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grip_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grip_hold COMMAND grip_hold_test)

add_executable(grip_toggle_test GripToggleTest.cpp)
target_include_directories(grip_toggle_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grip_toggle_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grip_toggle COMMAND grip_toggle_test)

add_executable(menu_snapshot_rule_test MenuSnapshotRuleTest.cpp)
target_include_directories(menu_snapshot_rule_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(menu_snapshot_rule_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME menu_snapshot_rule COMMAND menu_snapshot_rule_test)

add_executable(harness_token_test HarnessTokenTest.cpp)
target_include_directories(harness_token_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(harness_token_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME harness_token COMMAND harness_token_test)

add_executable(opcode_base_test OpcodeBaseTest.cpp)
target_include_directories(opcode_base_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(opcode_base_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME opcode_base COMMAND opcode_base_test)

add_executable(weapon_release_test WeaponReleaseTest.cpp)
target_include_directories(weapon_release_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_release_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_release COMMAND weapon_release_test)

add_executable(bound_item_test BoundItemTest.cpp)
target_include_directories(bound_item_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bound_item_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bound_item COMMAND bound_item_test)

add_executable(bounce_back_test BounceBackTest.cpp)
target_include_directories(bounce_back_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bounce_back_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bounce_back COMMAND bounce_back_test)

add_executable(torch_release_test TorchReleaseTest.cpp)
target_include_directories(torch_release_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(torch_release_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME torch_release COMMAND torch_release_test)

add_executable(alchemy_probe_test AlchemyProbeTest.cpp)
target_include_directories(alchemy_probe_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(alchemy_probe_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME alchemy_probe COMMAND alchemy_probe_test)

add_executable(alchemy_bench_test AlchemyBenchTest.cpp)
target_include_directories(alchemy_bench_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(alchemy_bench_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME alchemy_bench COMMAND alchemy_bench_test)

add_executable(alchemy_grind_test AlchemyGrindTest.cpp)
target_include_directories(alchemy_grind_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(alchemy_grind_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME alchemy_grind COMMAND alchemy_grind_test)

add_executable(alchemy_predict_test AlchemyPredictTest.cpp)
target_include_directories(alchemy_predict_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(alchemy_predict_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME alchemy_predict COMMAND alchemy_predict_test)

add_executable(alchemy_card_test
	AlchemyCardTest.cpp
	../src/ui/AlchemyCardPainter.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
)
target_include_directories(alchemy_card_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(alchemy_card_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME alchemy_card COMMAND alchemy_card_test)

add_executable(torch_keep_test TorchKeepTest.cpp)
target_include_directories(torch_keep_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(torch_keep_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME torch_keep COMMAND torch_keep_test)

add_executable(torch_ground_test TorchGroundTest.cpp)
target_include_directories(torch_ground_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(torch_ground_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME torch_ground COMMAND torch_ground_test)

add_executable(drop_rotation_test DropRotationTest.cpp)
target_include_directories(drop_rotation_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(drop_rotation_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME drop_rotation COMMAND drop_rotation_test)

add_executable(weapon_timeline_test WeaponTimelineTest.cpp)
target_include_directories(weapon_timeline_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_timeline_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_timeline COMMAND weapon_timeline_test)

add_executable(weapon_grab_test WeaponGrabTest.cpp ../src/vr/Quaternion.cpp)
target_include_directories(weapon_grab_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_grab_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_grab COMMAND weapon_grab_test)

add_executable(torch_grab_test TorchGrabTest.cpp ../src/vr/Quaternion.cpp)
target_include_directories(torch_grab_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(torch_grab_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME torch_grab COMMAND torch_grab_test)

add_executable(bow_hand_test BowHandTest.cpp ../src/vr/Quaternion.cpp)
target_include_directories(bow_hand_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bow_hand_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bow_hand COMMAND bow_hand_test)

add_executable(holster_slot_record_test HolsterSlotRecordTest.cpp ../src/vr/Quaternion.cpp)
target_include_directories(holster_slot_record_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(holster_slot_record_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME holster_slot_record COMMAND holster_slot_record_test)

add_executable(holster_sign_painter_test
	HolsterSignPainterTest.cpp
	../src/ui/HolsterSignPainter.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
)
target_include_directories(holster_sign_painter_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(holster_sign_painter_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME holster_sign_painter COMMAND holster_sign_painter_test)

add_executable(holster_sign_test
	HolsterSignTest.cpp
	../src/vr/Quaternion.cpp
)
target_include_directories(holster_sign_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(holster_sign_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME holster_sign COMMAND holster_sign_test)

add_executable(bone_pin_test
	BonePinTest.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(bone_pin_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bone_pin_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bone_pin COMMAND bone_pin_test)

add_executable(laser_geometry_test
	LaserGeometryTest.cpp
	../src/core/Rotation.cpp
)
target_include_directories(laser_geometry_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(laser_geometry_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME laser_geometry COMMAND laser_geometry_test)

add_executable(snap_turn_test
	SnapTurnTest.cpp
	../src/core/Rotation.cpp
)
target_include_directories(snap_turn_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(snap_turn_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME snap_turn COMMAND snap_turn_test)

add_executable(body_placement_test
	BodyPlacementTest.cpp
	../src/core/Rotation.cpp
)
target_include_directories(body_placement_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(body_placement_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME body_placement COMMAND body_placement_test)

add_executable(body_view_test BodyViewTest.cpp)
target_include_directories(body_view_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(body_view_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME body_view COMMAND body_view_test)

add_executable(capsule_fit_test CapsuleFitTest.cpp)
target_include_directories(capsule_fit_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(capsule_fit_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME capsule_fit COMMAND capsule_fit_test)

# The fit measured on real outfits dumped in the game (tests/data/fit-*.txt).
add_executable(capsule_accuracy_test CapsuleAccuracyTest.cpp)
target_include_directories(capsule_accuracy_test PRIVATE ../src)
target_compile_definitions(capsule_accuracy_test PRIVATE OBVR_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
if(NOT MSVC)
	target_compile_options(capsule_accuracy_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME capsule_accuracy COMMAND capsule_accuracy_test)

add_executable(radial_field_test RadialFieldTest.cpp)
target_include_directories(radial_field_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(radial_field_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME radial_field COMMAND radial_field_test)

add_executable(mesh_gap_test MeshGapTest.cpp)
target_include_directories(mesh_gap_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mesh_gap_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mesh_gap COMMAND mesh_gap_test)

add_executable(weapon_shape_test WeaponShapeTest.cpp)
target_include_directories(weapon_shape_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_shape_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_shape COMMAND weapon_shape_test)

add_executable(game_vtable_test GameVtableTest.cpp)
target_include_directories(game_vtable_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(game_vtable_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME game_vtable COMMAND game_vtable_test)

add_executable(melee_hit_test
	MeleeHitTest.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(melee_hit_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(melee_hit_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME melee_hit COMMAND melee_hit_test)

add_executable(backface_pass_test BackfacePassTest.cpp)
target_include_directories(backface_pass_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(backface_pass_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME backface_pass COMMAND backface_pass_test)

add_executable(world_push_test WorldPushTest.cpp)
target_include_directories(world_push_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(world_push_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME world_push COMMAND world_push_test)

add_executable(node_name_list_test NodeNameListTest.cpp)
target_include_directories(node_name_list_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(node_name_list_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME node_name_list COMMAND node_name_list_test)

add_executable(hand_mode_test
	HandModeTest.cpp
	../src/vr/HandMode.cpp
	../src/vr/HandSides.cpp
	../src/vr/HandLags.cpp
	../src/vr/HeadOffset.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)

target_include_directories(hand_mode_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_mode_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_mode COMMAND hand_mode_test)

add_executable(onboarding_test
	OnboardingTest.cpp
	../src/ui/Onboarding.cpp
	../src/ui/SettingsList.cpp
	../src/ui/SettingsLookup.cpp
	../src/ui/MenuModel.cpp
)

target_include_directories(onboarding_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(onboarding_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME onboarding COMMAND onboarding_test)

add_executable(native_settings_test
	NativeSettingsTest.cpp
	../src/ui/NativeSettings.cpp
	../src/ui/SettingsList.cpp
	../src/ui/SettingsLookup.cpp
	../src/ui/MenuModel.cpp
)
target_include_directories(native_settings_test PRIVATE ../src)
add_test(NAME native_settings COMMAND native_settings_test)

add_executable(native_onboarding_test NativeOnboardingTest.cpp)
target_include_directories(native_onboarding_test PRIVATE ../src)
add_test(NAME native_onboarding COMMAND native_onboarding_test)

add_executable(crosshair_target_test CrosshairTargetTest.cpp)
target_include_directories(crosshair_target_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(crosshair_target_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME crosshair_target COMMAND crosshair_target_test)

add_executable(stack_scan_test StackScanTest.cpp)

target_include_directories(stack_scan_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stack_scan_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stack_scan COMMAND stack_scan_test)

add_executable(leaf_batch_test LeafBatchTest.cpp ../src/core/AroundCall.cpp ../src/core/CodeWriter.cpp)
target_include_directories(leaf_batch_test PRIVATE ../src)
add_test(NAME leaf_batch COMMAND leaf_batch_test)

add_executable(water_reflection_test WaterReflectionTest.cpp)
target_include_directories(water_reflection_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(water_reflection_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME water_reflection COMMAND water_reflection_test)

add_executable(water_reflection_msaa_test WaterReflectionMsaaTest.cpp)
target_include_directories(water_reflection_msaa_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(water_reflection_msaa_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME water_reflection_msaa COMMAND water_reflection_msaa_test)

# The stand-in on a real Direct3D 9 device (d3d9.h, VirtualProtect): Windows
# only. Exit code 77 says the machine has no device to run it on.
if(WIN32)
	add_executable(water_reflection_standin_test
		WaterReflectionStandInTest.cpp
		../src/render/WaterReflectionStandIn.cpp
		../src/core/Memory.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
	)
	target_include_directories(water_reflection_standin_test PRIVATE ../src)
	target_link_libraries(water_reflection_standin_test PRIVATE d3d9)
	if(NOT MSVC)
		target_compile_options(water_reflection_standin_test PRIVATE -Wall -Wextra)
	endif()
	add_test(NAME water_reflection_standin COMMAND water_reflection_standin_test)
	set_tests_properties(water_reflection_standin PROPERTIES SKIP_RETURN_CODE 77)
endif()

add_executable(water_reprojection_test
	WaterReprojectionTest.cpp
	../src/core/Rotation.cpp
)
target_include_directories(water_reprojection_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(water_reprojection_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME water_reprojection COMMAND water_reprojection_test)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
	add_test(NAME native_menu_assets
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/NativeMenuAssetsTest.py)
	add_test(NAME water_shader_read
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/WaterShaderReadTest.py)
	add_test(NAME water_position_control
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/WaterPositionControlTest.py)
	add_test(NAME water_camera_decode
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/WaterCameraDecodeTest.py)
	add_test(NAME water_camera_read
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/WaterCameraReadTest.py)
	add_test(NAME water_visual_harness
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/WaterVisualHarnessTest.py)
	add_test(NAME recenter_load_harness
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/RecenterLoadHarnessTest.py)
	add_test(NAME hand_script_runner
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/HandScriptRunnerTest.py)
	add_test(NAME grass_flicker_map
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/GrassFlickerMapTest.py)
	add_test(NAME hand_fit_reader
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/HandFitReaderTest.py)
endif()

add_executable(water_vr_test_plan_test WaterVRTestPlanTest.cpp)
target_include_directories(water_vr_test_plan_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(water_vr_test_plan_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME water_vr_test_plan COMMAND water_vr_test_plan_test)

add_executable(profile_logic_test
	ProfileLogicTest.cpp
	../src/perf/ProfileLogic.cpp
)
target_include_directories(profile_logic_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(profile_logic_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME profile_logic COMMAND profile_logic_test)

add_executable(gpu_queries_test
	GpuQueriesTest.cpp
	../src/perf/GpuQueries.cpp
	../src/perf/ProfileLogic.cpp
)
target_include_directories(gpu_queries_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(gpu_queries_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME gpu_queries COMMAND gpu_queries_test)

add_executable(submit_pacing_test SubmitPacingTest.cpp)
target_include_directories(submit_pacing_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(submit_pacing_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME submit_pacing COMMAND submit_pacing_test)

if(Python3_Interpreter_FOUND)
	add_test(NAME analyze_performance
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/AnalyzePerformanceTest.py)
	add_test(NAME controller_action_assets
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ControllerActionAssetsTest.py)
	add_test(NAME perf_phases
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/PerfPhasesTest.py)
	add_test(NAME controls_matrix
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ControlsMatrixTest.py)
	add_test(NAME perf_samples
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/PerfSamplesTest.py)
	add_test(NAME obvr_doctor
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ObvrDoctorTest.py)
	add_test(NAME package_release
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/package-release-test.py)
	# The rein model (tools/make-rein-nif.py) and the NIF reader and writer it is made with.
	add_test(NAME rein_nif
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/make-rein-nif-test.py)
	add_test(NAME chargen_face
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ChargenFaceTest.py)
	add_test(NAME third_person_moments
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ThirdPersonMomentsTest.py)
	add_test(NAME self_check_assets
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/SelfCheckAssetsTest.py)
endif()

add_executable(scroll_menu_test ScrollMenuTest.cpp)
target_include_directories(scroll_menu_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(scroll_menu_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME scroll_menu COMMAND scroll_menu_test)

add_executable(scroll_session_test ScrollSessionTest.cpp)
target_include_directories(scroll_session_test PRIVATE ../src)
add_test(NAME scroll_session COMMAND scroll_session_test)

add_executable(vr_menu_input_test VRMenuInputTest.cpp)
target_include_directories(vr_menu_input_test PRIVATE ../src)
add_test(NAME vr_menu_input COMMAND vr_menu_input_test)

# Compiles VRMenuBridge (GetAsyncKeyState, _ReturnAddress) and Memory
# (VirtualProtect), so Windows only.
if(WIN32)
	add_executable(vr_menu_bridge_test VRMenuBridgeTest.cpp)
		target_sources(vr_menu_bridge_test PRIVATE
			../src/game/VRMenuBridge.cpp
			../src/game/VRMenuIntentStub.cpp
			../src/core/EntryDetour.cpp
			../src/core/AroundCall.cpp
			../src/core/CodeWriter.cpp
			../src/core/Memory.cpp
			../src/core/Log.cpp
			../src/platform/PluginPath.cpp
		)
	target_include_directories(vr_menu_bridge_test PRIVATE ../src)
	if(NOT MSVC)
		target_compile_options(vr_menu_bridge_test PRIVATE -Wall -Wextra)
	endif()
	add_test(NAME vr_menu_bridge COMMAND vr_menu_bridge_test)
endif()

add_executable(update_notice_test
	UpdateNoticeTest.cpp
)
target_include_directories(update_notice_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(update_notice_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME update_notice COMMAND update_notice_test)

add_executable(news_notice_test
	NewsNoticeTest.cpp
)
target_include_directories(news_notice_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(news_notice_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME news_notice COMMAND news_notice_test)

add_executable(self_check_test
	SelfCheckTest.cpp
)
target_include_directories(self_check_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(self_check_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME self_check COMMAND self_check_test)

add_executable(controller_projection_test
	ControllerProjectionTest.cpp
)
target_include_directories(controller_projection_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(controller_projection_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME controller_projection COMMAND controller_projection_test)

add_executable(control_bindings_test ControlBindingsTest.cpp)

target_include_directories(control_bindings_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(control_bindings_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME control_bindings COMMAND control_bindings_test)

add_executable(button_bindings_test ButtonBindingsTest.cpp)
target_include_directories(button_bindings_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(button_bindings_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME button_bindings COMMAND button_bindings_test)

add_executable(chord_hold_test ChordHoldTest.cpp)
target_include_directories(chord_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(chord_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME chord_hold COMMAND chord_hold_test)

add_executable(hand_script_test
	HandScriptTest.cpp
	../src/vr/Quaternion.cpp
)

target_include_directories(hand_script_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_script_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_script COMMAND hand_script_test)

add_executable(hand_pose_source_test
	HandPoseSourceTest.cpp
)

target_include_directories(hand_pose_source_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_pose_source_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_pose_source COMMAND hand_pose_source_test)

add_executable(physics_plan_test
	PhysicsPlanTest.cpp
)

target_include_directories(physics_plan_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(physics_plan_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME physics_plan COMMAND physics_plan_test)

add_executable(pose_recording_test
	PoseRecordingTest.cpp
	../src/vr/Quaternion.cpp
)
target_include_directories(pose_recording_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(pose_recording_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME pose_recording COMMAND pose_recording_test)

add_executable(quick_menu_test QuickMenuTest.cpp)

target_include_directories(quick_menu_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(quick_menu_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME quick_menu COMMAND quick_menu_test)

add_executable(spell_ring_test SpellRingTest.cpp)

target_include_directories(spell_ring_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(spell_ring_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME spell_ring COMMAND spell_ring_test)

add_executable(quick_menu_painter_test
	QuickMenuPainterTest.cpp
	../src/ui/QuickMenuPainter.cpp
	../src/ui/StowSpotPainter.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
)

target_include_directories(quick_menu_painter_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(quick_menu_painter_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME quick_menu_painter COMMAND quick_menu_painter_test)

add_executable(spell_orb_revert_test SpellOrbRevertTest.cpp)
target_include_directories(spell_orb_revert_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(spell_orb_revert_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME spell_orb_revert COMMAND spell_orb_revert_test)

add_executable(billboard_time_test BillboardTimeTest.cpp)
target_include_directories(billboard_time_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(billboard_time_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME billboard_time COMMAND billboard_time_test)

add_executable(particles_after_pins_test ParticlesAfterPinsTest.cpp)
target_include_directories(particles_after_pins_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(particles_after_pins_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME particles_after_pins COMMAND particles_after_pins_test)

add_executable(sneak_eye_hold_test SneakEyeHoldTest.cpp)
target_include_directories(sneak_eye_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(sneak_eye_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME sneak_eye_hold COMMAND sneak_eye_hold_test)

add_executable(grass_cone_test GrassConeTest.cpp)
target_include_directories(grass_cone_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grass_cone_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grass_cone COMMAND grass_cone_test)

add_executable(grass_settings_test GrassSettingsTest.cpp)
target_include_directories(grass_settings_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grass_settings_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grass_settings COMMAND grass_settings_test)

add_executable(lockpick_trace_test LockpickTraceTest.cpp)
target_include_directories(lockpick_trace_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(lockpick_trace_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME lockpick_trace COMMAND lockpick_trace_test)

add_executable(lockpick_logic_test LockpickLogicTest.cpp)
target_include_directories(lockpick_logic_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(lockpick_logic_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME lockpick_logic COMMAND lockpick_logic_test)

add_executable(holster_test
	HolsterTest.cpp
	../src/vr/Quaternion.cpp
)

target_include_directories(holster_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(holster_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME holster COMMAND holster_test)

add_executable(fist_test FistTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(fist_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(fist_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME fist COMMAND fist_test)

add_executable(holster_fit_test HolsterFitTest.cpp)

target_include_directories(holster_fit_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(holster_fit_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME holster_fit COMMAND holster_fit_test)

add_executable(holster_place_test HolsterPlaceTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(holster_place_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(holster_place_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME holster_place COMMAND holster_place_test)

add_executable(body_frame_test BodyFrameTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(body_frame_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_frame_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_frame COMMAND body_frame_test)

add_executable(stow_test StowTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(stow_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stow_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stow COMMAND stow_test)

add_executable(flame_probe_logic_test FlameProbeLogicTest.cpp)

target_include_directories(flame_probe_logic_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(flame_probe_logic_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME flame_probe_logic COMMAND flame_probe_logic_test)

add_executable(actor_link_test ActorLinkTest.cpp)
target_include_directories(actor_link_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(actor_link_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME actor_link COMMAND actor_link_test)

add_executable(actor_roster_test ActorRosterTest.cpp)
target_include_directories(actor_roster_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(actor_roster_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME actor_roster COMMAND actor_roster_test)

add_executable(first_person_arms_logic_test FirstPersonArmsLogicTest.cpp ../src/core/Rotation.cpp)
target_include_directories(first_person_arms_logic_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(first_person_arms_logic_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME first_person_arms_logic COMMAND first_person_arms_logic_test)

add_executable(icon_test
	IconTest.cpp
	../src/render/DdsImage.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
)

target_include_directories(icon_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(icon_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME icon COMMAND icon_test)

# Every platform since 2026-10-24: obse/PluginInterface.h stands on
# core/Types.h, not on <windows.h>.
add_executable(quick_key_pages_test QuickKeyPagesTest.cpp)
target_include_directories(quick_key_pages_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(quick_key_pages_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME quick_key_pages COMMAND quick_key_pages_test)

add_executable(arm_stump_test ArmStumpTest.cpp)

target_include_directories(arm_stump_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(arm_stump_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME arm_stump COMMAND arm_stump_test)

add_executable(finger_test FingerTest.cpp)

target_include_directories(finger_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(finger_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME finger COMMAND finger_test)

add_executable(shape_grip_test ShapeGripTest.cpp ../src/core/Rotation.cpp)

target_include_directories(shape_grip_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(shape_grip_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME shape_grip COMMAND shape_grip_test)

add_executable(finger_touch_test FingerTouchTest.cpp ../src/core/Rotation.cpp)

target_include_directories(finger_touch_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(finger_touch_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME finger_touch COMMAND finger_touch_test)

add_executable(weapon_draw_speed_test WeaponDrawSpeedTest.cpp)

target_include_directories(weapon_draw_speed_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(weapon_draw_speed_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME weapon_draw_speed COMMAND weapon_draw_speed_test)

add_executable(thumb_pose_test ThumbPoseTest.cpp)

target_include_directories(thumb_pose_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(thumb_pose_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME thumb_pose COMMAND thumb_pose_test)

add_executable(walk_direction_test WalkDirectionTest.cpp)

target_include_directories(walk_direction_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(walk_direction_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME walk_direction COMMAND walk_direction_test)

add_executable(riding_base_test RidingBaseTest.cpp)

target_include_directories(riding_base_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(riding_base_test PRIVATE -Wall -Wextra)
endif()

add_executable(menu_model_fit_test MenuModelFitTest.cpp)

target_include_directories(menu_model_fit_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_model_fit_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME riding_base COMMAND riding_base_test)
add_test(NAME menu_model_fit COMMAND menu_model_fit_test)

add_executable(chargen_view_test ChargenViewTest.cpp ../src/core/Rotation.cpp ../src/core/Smoothing.cpp)

target_include_directories(chargen_view_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(chargen_view_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME chargen_view COMMAND chargen_view_test)

add_executable(teleport_noise_test TeleportNoiseTest.cpp)

target_include_directories(teleport_noise_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(teleport_noise_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME teleport_noise COMMAND teleport_noise_test)

add_executable(teleport_sound_test TeleportSoundTest.cpp)

target_include_directories(teleport_sound_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(teleport_sound_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME teleport_sound COMMAND teleport_sound_test)

add_executable(hand_body_test HandBodyTest.cpp)

target_include_directories(hand_body_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_body_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_body COMMAND hand_body_test)

add_executable(finger_body_test FingerBodyTest.cpp)

target_include_directories(finger_body_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(finger_body_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME finger_body COMMAND finger_body_test)

add_executable(hand_brace_test HandBraceTest.cpp)

target_include_directories(hand_brace_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_brace_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_brace COMMAND hand_brace_test)

add_executable(address_probe_test AddressProbeTest.cpp)

target_include_directories(address_probe_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(address_probe_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME address_probe COMMAND address_probe_test)

add_executable(player_capsule_test PlayerCapsuleTest.cpp)

target_include_directories(player_capsule_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(player_capsule_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME player_capsule COMMAND player_capsule_test)

add_executable(shove_test ShoveTest.cpp)

target_include_directories(shove_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(shove_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME shove COMMAND shove_test)

add_executable(pull_turn_test PullTurnTest.cpp ../src/core/Rotation.cpp)

target_include_directories(pull_turn_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(pull_turn_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME pull_turn COMMAND pull_turn_test)

add_executable(torch_blow_test TorchBlowTest.cpp)

target_include_directories(torch_blow_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(torch_blow_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME torch_blow COMMAND torch_blow_test)

add_executable(torch_touch_test TorchTouchTest.cpp)

target_include_directories(torch_touch_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(torch_touch_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME torch_touch COMMAND torch_touch_test)

add_executable(actor_exceptions_test ActorExceptionsTest.cpp)

target_include_directories(actor_exceptions_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(actor_exceptions_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME actor_exceptions COMMAND actor_exceptions_test)

add_executable(flame_state_test FlameStateTest.cpp)

target_include_directories(flame_state_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(flame_state_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME flame_state COMMAND flame_state_test)

add_executable(hand_hud_test HandHudTest.cpp)

target_include_directories(hand_hud_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_hud_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_hud COMMAND hand_hud_test)

add_executable(held_name_test HeldNameTest.cpp)

target_include_directories(held_name_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(held_name_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME held_name COMMAND held_name_test)

# The top and bottom rows following the view's pitch (vr/ViewAnchor.h): pure.
add_executable(view_anchor_pitch_test ViewAnchorPitchTest.cpp)

target_include_directories(view_anchor_pitch_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(view_anchor_pitch_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME view_anchor_pitch COMMAND view_anchor_pitch_test)

# The fringes left round the hand HUD's cuts (vr/HudFringe.h): pure.
add_executable(hud_fringe_test HudFringeTest.cpp)

target_include_directories(hud_fringe_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hud_fringe_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hud_fringe COMMAND hud_fringe_test)

# The monitor window's present interval while OBVR drives the headset
# (render/PresentInterval.h): pure, so it builds everywhere.
add_executable(present_interval_test PresentIntervalTest.cpp)

target_include_directories(present_interval_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(present_interval_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME present_interval COMMAND present_interval_test)

add_executable(dialog_panel_test DialogPanelTest.cpp)

target_include_directories(dialog_panel_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(dialog_panel_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME dialog_panel COMMAND dialog_panel_test)

add_executable(lead_test LeadTest.cpp)

target_include_directories(lead_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(lead_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME lead COMMAND lead_test)

add_executable(throw_test ThrowTest.cpp)

target_include_directories(throw_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(throw_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME throw COMMAND throw_test)

add_executable(two_hand_test TwoHandTest.cpp)

target_include_directories(two_hand_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(two_hand_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME two_hand COMMAND two_hand_test)

add_executable(one_hand_two_hander_test OneHandTwoHanderTest.cpp)

target_include_directories(one_hand_two_hander_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(one_hand_two_hander_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME one_hand_two_hander COMMAND one_hand_two_hander_test)

add_executable(archery_test ArcheryTest.cpp)

target_include_directories(archery_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(archery_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME archery COMMAND archery_test)

add_executable(flat_follow_test FlatFollowTest.cpp)

target_include_directories(flat_follow_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(flat_follow_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME flat_follow COMMAND flat_follow_test)

add_executable(menu_facing_test MenuFacingTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(menu_facing_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_facing_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_facing COMMAND menu_facing_test)

add_executable(sound_slice_test SoundSliceTest.cpp)

target_include_directories(sound_slice_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(sound_slice_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME sound_slice COMMAND sound_slice_test)

add_executable(compass_heading_test CompassHeadingTest.cpp)

target_include_directories(compass_heading_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(compass_heading_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME compass_heading COMMAND compass_heading_test)

add_executable(equip_while_acting_test EquipWhileActingTest.cpp)

target_include_directories(equip_while_acting_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(equip_while_acting_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME equip_while_acting COMMAND equip_while_acting_test)

add_executable(hud_depth_test HudDepthTest.cpp)

target_include_directories(hud_depth_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hud_depth_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hud_depth COMMAND hud_depth_test)

add_executable(target_marker_test TargetMarkerTest.cpp)

target_include_directories(target_marker_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(target_marker_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME target_marker COMMAND target_marker_test)

add_executable(scene_frame_test SceneFrameTest.cpp)

target_include_directories(scene_frame_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(scene_frame_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME scene_frame COMMAND scene_frame_test)

add_executable(pick_hold_test PickHoldTest.cpp)

target_include_directories(pick_hold_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(pick_hold_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME pick_hold COMMAND pick_hold_test)

# Engine-facing dialogue tests mock patching; calling conventions require x86 MSVC.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
	add_executable(dialog_camera_hook_test DialogCameraHookTest.cpp)
	target_include_directories(dialog_camera_hook_test PRIVATE ../src)
	add_test(NAME dialog_camera_hook COMMAND dialog_camera_hook_test)
endif()

add_executable(insult_test InsultTest.cpp)

target_include_directories(insult_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(insult_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME insult COMMAND insult_test)

add_executable(yield_test YieldTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(yield_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(yield_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME yield COMMAND yield_test)

add_executable(vr_keyboard_test VrKeyboardTest.cpp)

target_include_directories(vr_keyboard_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(vr_keyboard_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME vr_keyboard COMMAND vr_keyboard_test)

add_executable(vr_events_test VrEventsTest.cpp)

target_include_directories(vr_events_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(vr_events_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME vr_events COMMAND vr_events_test)

add_executable(crash_report_test CrashReportTest.cpp)

target_include_directories(crash_report_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(crash_report_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME crash_report COMMAND crash_report_test)

add_executable(menu_haptics_test MenuHapticsTest.cpp)

target_include_directories(menu_haptics_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_haptics_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_haptics COMMAND menu_haptics_test)

add_executable(weapon_weight_test
	WeaponWeightTest.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
)

target_include_directories(weapon_weight_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(weapon_weight_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME weapon_weight COMMAND weapon_weight_test)

add_executable(held_item_weight_test
	HeldItemWeightTest.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
)

target_include_directories(held_item_weight_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(held_item_weight_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME held_item_weight COMMAND held_item_weight_test)

add_executable(reach_open_test ReachOpenTest.cpp)

target_include_directories(reach_open_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(reach_open_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME reach_open COMMAND reach_open_test)

add_executable(door_grip_test DoorGripTest.cpp)

target_include_directories(door_grip_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(door_grip_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME door_grip COMMAND door_grip_test)

add_executable(blade_contact_test BladeContactTest.cpp)

target_include_directories(blade_contact_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(blade_contact_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME blade_contact COMMAND blade_contact_test)

add_executable(hit_knockback_test HitKnockbackTest.cpp)

target_include_directories(hit_knockback_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hit_knockback_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hit_knockback COMMAND hit_knockback_test)

add_executable(potion_belt_test PotionBeltTest.cpp)

target_include_directories(potion_belt_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(potion_belt_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME potion_belt COMMAND potion_belt_test)

add_executable(stagger_side_logic_test StaggerSideLogicTest.cpp)

target_include_directories(stagger_side_logic_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stagger_side_logic_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stagger_side_logic COMMAND stagger_side_logic_test)

add_executable(hand_contact_test HandContactTest.cpp)

target_include_directories(hand_contact_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_contact_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_contact COMMAND hand_contact_test)

add_executable(parry_test ParryTest.cpp)

target_include_directories(parry_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(parry_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME parry COMMAND parry_test)

add_executable(arrow_shield_test ArrowShieldTest.cpp)

target_include_directories(arrow_shield_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(arrow_shield_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME arrow_shield COMMAND arrow_shield_test)

# The torch's shaft as a guard (game/TorchShaftLogic.h): pure.
add_executable(torch_shaft_test TorchShaftTest.cpp)

target_include_directories(torch_shaft_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(torch_shaft_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME torch_shaft COMMAND torch_shaft_test)

# The block's angle rule (game/BlockAngleLogic.h): pure, so it builds everywhere.
add_executable(block_angle_test BlockAngleTest.cpp)

target_include_directories(block_angle_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(block_angle_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME block_angle COMMAND block_angle_test)

add_executable(combat_reach_test CombatReachTest.cpp)

target_include_directories(combat_reach_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(combat_reach_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME combat_reach COMMAND combat_reach_test)

add_executable(slow_approach_test SlowApproachTest.cpp)

target_include_directories(slow_approach_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(slow_approach_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME slow_approach COMMAND slow_approach_test)

add_executable(grapple_test GrappleTest.cpp)

target_include_directories(grapple_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(grapple_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME grapple COMMAND grapple_test)

add_executable(enemy_health_test
	EnemyHealthTest.cpp
	../src/ui/EnemyHealthPainter.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
)

target_include_directories(enemy_health_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(enemy_health_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME enemy_health COMMAND enemy_health_test)

add_executable(exhaustion_test ExhaustionTest.cpp)

target_include_directories(exhaustion_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(exhaustion_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME exhaustion COMMAND exhaustion_test)

add_executable(ref_fingerprint_test RefFingerprintTest.cpp)

target_include_directories(ref_fingerprint_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(ref_fingerprint_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME ref_fingerprint COMMAND ref_fingerprint_test)

add_executable(hand_read_cost_test HandReadCostTest.cpp)

target_include_directories(hand_read_cost_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hand_read_cost_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hand_read_cost COMMAND hand_read_cost_test)

add_executable(class_name_cache_test ClassNameCacheTest.cpp)

target_include_directories(class_name_cache_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(class_name_cache_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME class_name_cache COMMAND class_name_cache_test)

add_executable(menu_cursor_test MenuCursorTest.cpp)

target_include_directories(menu_cursor_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(menu_cursor_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME menu_cursor COMMAND menu_cursor_test)

add_executable(os_cursor_test OsCursorTest.cpp)

target_include_directories(os_cursor_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(os_cursor_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME os_cursor COMMAND os_cursor_test)

add_executable(combat_ring_test CombatRingTest.cpp)

target_include_directories(combat_ring_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(combat_ring_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME combat_ring COMMAND combat_ring_test)

add_executable(body_ik_test BodyIkTest.cpp)

target_include_directories(body_ik_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_ik_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_ik COMMAND body_ik_test)

add_executable(body_step_test BodyStepTest.cpp)

target_include_directories(body_step_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_step_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_step COMMAND body_step_test)

add_executable(standing_eye_hold_test StandingEyeHoldTest.cpp)

target_include_directories(standing_eye_hold_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(standing_eye_hold_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME standing_eye_hold COMMAND standing_eye_hold_test)

add_executable(menu_view_terms_test MenuViewTermsTest.cpp)
target_include_directories(menu_view_terms_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(menu_view_terms_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME menu_view_terms COMMAND menu_view_terms_test)

add_executable(view_handover_test ViewHandoverTest.cpp)
target_include_directories(view_handover_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(view_handover_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME view_handover COMMAND view_handover_test)

add_executable(bone_mirror_test BoneMirrorTest.cpp ../src/core/Rotation.cpp)
target_include_directories(bone_mirror_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bone_mirror_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bone_mirror COMMAND bone_mirror_test)

add_executable(attack_tempo_test AttackTempoTest.cpp)

target_include_directories(attack_tempo_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(attack_tempo_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME attack_tempo COMMAND attack_tempo_test)

add_executable(frame_clock_test FrameClockTest.cpp)

target_include_directories(frame_clock_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(frame_clock_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME frame_clock COMMAND frame_clock_test)

add_executable(script_clock_test ScriptClockTest.cpp)

target_include_directories(script_clock_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(script_clock_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME script_clock COMMAND script_clock_test)

add_executable(stream_copy_test StreamCopyTest.cpp)

target_include_directories(stream_copy_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stream_copy_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stream_copy COMMAND stream_copy_test)

add_executable(stream_reuse_test StreamReuseTest.cpp)

target_include_directories(stream_reuse_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(stream_reuse_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME stream_reuse COMMAND stream_reuse_test)

add_executable(half_rate_watch_test HalfRateWatchTest.cpp)

target_include_directories(half_rate_watch_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(half_rate_watch_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME half_rate_watch COMMAND half_rate_watch_test)

add_executable(control_phrase_test ControlPhraseTest.cpp)

target_include_directories(control_phrase_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(control_phrase_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME control_phrase COMMAND control_phrase_test)

add_executable(tutorial_cards_test TutorialCardsTest.cpp)

target_include_directories(tutorial_cards_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(tutorial_cards_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME tutorial_cards COMMAND tutorial_cards_test)

add_executable(body_measure_test
	BodyMeasureTest.cpp
	../src/vr/Quaternion.cpp
)

target_include_directories(body_measure_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_measure_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_measure COMMAND body_measure_test)

add_executable(distant_tree_facing_test
	DistantTreeFacingTest.cpp
)
target_include_directories(distant_tree_facing_test PRIVATE ../src)
add_test(NAME distant_tree_facing COMMAND distant_tree_facing_test)

add_executable(shadow_share_test ShadowShareTest.cpp)
target_include_directories(shadow_share_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(shadow_share_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME shadow_share COMMAND shadow_share_test)

add_executable(overlay_warmup_test OverlayWarmupTest.cpp)
target_include_directories(overlay_warmup_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(overlay_warmup_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME overlay_warmup COMMAND overlay_warmup_test)

add_executable(screen_fade_test ScreenFadeTest.cpp)

target_include_directories(screen_fade_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(screen_fade_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME screen_fade COMMAND screen_fade_test)

add_executable(hud_fade_test HudFadeTest.cpp)

target_include_directories(hud_fade_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(hud_fade_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME hud_fade COMMAND hud_fade_test)

add_executable(skill_credit_test SkillCreditTest.cpp)

target_include_directories(skill_credit_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(skill_credit_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME skill_credit COMMAND skill_credit_test)

add_executable(strike_skill_test StrikeSkillTest.cpp)

target_include_directories(strike_skill_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(strike_skill_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME strike_skill COMMAND strike_skill_test)

add_executable(near_shapes_test NearShapesTest.cpp)
target_include_directories(near_shapes_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(near_shapes_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME near_shapes COMMAND near_shapes_test)

add_executable(inventory_grab_test InventoryGrabTest.cpp)
target_include_directories(inventory_grab_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(inventory_grab_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME inventory_grab COMMAND inventory_grab_test)

add_executable(walkers_shake_test WalkersShakeTest.cpp)
target_include_directories(walkers_shake_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(walkers_shake_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME walkers_shake COMMAND walkers_shake_test)

add_executable(hint_test HintTest.cpp)
target_include_directories(hint_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(hint_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME hint COMMAND hint_test)

add_executable(auto_save_test AutoSaveTest.cpp)
target_include_directories(auto_save_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(auto_save_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME auto_save COMMAND auto_save_test)

add_executable(vignette_shape_test VignetteShapeTest.cpp)
target_include_directories(vignette_shape_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(vignette_shape_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME vignette_shape COMMAND vignette_shape_test)

add_executable(arm_swing_test ArmSwingTest.cpp)
target_include_directories(arm_swing_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(arm_swing_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME arm_swing COMMAND arm_swing_test)

add_executable(handover_test HandoverTest.cpp)
target_include_directories(handover_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(handover_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME handover COMMAND handover_test)

add_executable(spell_charge_test SpellChargeTest.cpp)

target_include_directories(spell_charge_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(spell_charge_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME spell_charge COMMAND spell_charge_test)

add_executable(spell_aim_test SpellAimTest.cpp)

target_include_directories(spell_aim_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(spell_aim_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME spell_aim COMMAND spell_aim_test)

add_executable(sneak_indicator_test SneakIndicatorTest.cpp)

target_include_directories(sneak_indicator_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(sneak_indicator_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME sneak_indicator COMMAND sneak_indicator_test)

add_executable(soft_push_test SoftPushTest.cpp)

target_include_directories(soft_push_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(soft_push_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME soft_push COMMAND soft_push_test)

add_executable(body_lean_test BodyLeanTest.cpp)

target_include_directories(body_lean_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_lean_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_lean COMMAND body_lean_test)

add_executable(body_seat_test BodySeatTest.cpp)

target_include_directories(body_seat_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_seat_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_seat COMMAND body_seat_test)

add_executable(dismount_delta_test DismountDeltaTest.cpp)

target_include_directories(dismount_delta_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(dismount_delta_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME dismount_delta COMMAND dismount_delta_test)

add_executable(body_upright_test BodyUprightTest.cpp)

target_include_directories(body_upright_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_upright_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_upright COMMAND body_upright_test)

# miniz: zlib's packing and unpacking in one C file (MIT, third_party/miniz).
# Without its archive, file and time parts - the dome needs none of them.
add_library(obvr_miniz STATIC ../third_party/miniz/miniz.c)
target_include_directories(obvr_miniz PUBLIC ../third_party/miniz)
target_compile_definitions(obvr_miniz PUBLIC MINIZ_NO_ARCHIVE_APIS MINIZ_NO_STDIO MINIZ_NO_TIME)

add_executable(dome_stage_test DomeStageTest.cpp ../src/stage/DomeBuild.cpp)

target_include_directories(dome_stage_test PRIVATE ../src)
target_link_libraries(dome_stage_test PRIVATE obvr_miniz)

if(NOT MSVC)
	target_compile_options(dome_stage_test PRIVATE -Wall -Wextra)
endif()

# The test writes a Data folder of its own: the folders a texture's own file needs.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/dome-stage-data/textures/sky")
add_test(NAME dome_stage COMMAND dome_stage_test "${CMAKE_CURRENT_BINARY_DIR}/dome-stage-data")

# The shipped dome's maker, and the sky dome's outside the game (tools/make-loading-stage.cpp).
add_executable(make_loading_stage ../tools/make-loading-stage.cpp ../src/stage/DomeBuild.cpp)

target_include_directories(make_loading_stage PRIVATE ../src)
target_link_libraries(make_loading_stage PRIVATE obvr_miniz)

if(NOT MSVC)
	target_compile_options(make_loading_stage PRIVATE -Wall -Wextra -O2)
endif()

add_executable(loading_stage_test LoadingStageTest.cpp)

target_include_directories(loading_stage_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(loading_stage_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME loading_stage COMMAND loading_stage_test)

add_executable(player_head_track_test PlayerHeadTrackTest.cpp)

target_include_directories(player_head_track_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(player_head_track_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME player_head_track COMMAND player_head_track_test)

add_executable(log_archive_test LogArchiveTest.cpp)

target_include_directories(log_archive_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(log_archive_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME log_archive COMMAND log_archive_test)

add_executable(kick_test KickTest.cpp)
target_include_directories(kick_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(kick_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME kick COMMAND kick_test)

add_executable(impact_test ImpactTest.cpp)
target_include_directories(impact_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(impact_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME impact COMMAND impact_test)

add_executable(hold_ring_painter_test
	HoldRingPainterTest.cpp
	../src/ui/HoldRingPainter.cpp
	../src/ui/MenuCanvas.cpp
	../src/ui/MenuFont.cpp
)
target_include_directories(hold_ring_painter_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(hold_ring_painter_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME hold_ring_painter COMMAND hold_ring_painter_test)

add_executable(dismember_test DismemberTest.cpp)
target_include_directories(dismember_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(dismember_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME dismember COMMAND dismember_test)

add_executable(cut_skeleton_test CutSkeletonTest.cpp)
target_include_directories(cut_skeleton_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(cut_skeleton_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME cut_skeleton COMMAND cut_skeleton_test)

add_executable(cut_stroke_test CutStrokeTest.cpp)
target_include_directories(cut_stroke_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(cut_stroke_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME cut_stroke COMMAND cut_stroke_test)

add_executable(neck_reach_test NeckReachTest.cpp)
target_include_directories(neck_reach_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(neck_reach_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME neck_reach COMMAND neck_reach_test)

add_executable(fly_cam_test FlyCamTest.cpp)

target_include_directories(fly_cam_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(fly_cam_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME fly_cam COMMAND fly_cam_test)

add_executable(room_follow_test RoomFollowTest.cpp ../src/vr/Quaternion.cpp)

target_include_directories(room_follow_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(room_follow_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME room_follow COMMAND room_follow_test)

add_executable(analog_walk_test AnalogWalkTest.cpp)

target_include_directories(analog_walk_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(analog_walk_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME analog_walk COMMAND analog_walk_test)

add_executable(shield_bash_test ShieldBashTest.cpp)

target_include_directories(shield_bash_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(shield_bash_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME shield_bash COMMAND shield_bash_test)

add_executable(shield_bash_watch_test ShieldBashWatchTest.cpp)

target_include_directories(shield_bash_watch_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(shield_bash_watch_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME shield_bash_watch COMMAND shield_bash_watch_test)

add_executable(bash_approach_test BashApproachTest.cpp)

target_include_directories(bash_approach_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(bash_approach_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME bash_approach COMMAND bash_approach_test)

add_executable(bash_contact_test BashContactTest.cpp)

target_include_directories(bash_contact_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(bash_contact_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME bash_contact COMMAND bash_contact_test)

add_executable(draw_sound_test DrawSoundTest.cpp)

target_include_directories(draw_sound_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(draw_sound_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME draw_sound COMMAND draw_sound_test)

add_executable(pommel_test PommelTest.cpp)

target_include_directories(pommel_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(pommel_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME pommel COMMAND pommel_test)

add_executable(half_sword_test HalfSwordTest.cpp)

target_include_directories(half_sword_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(half_sword_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME half_sword COMMAND half_sword_test)

# The size ratchet (docs/god-functions-plan.md, phase 0): reads src/ and
# tests/function-sizes.txt, so it needs the repository's path.
add_executable(function_sizes_test FunctionSizesTest.cpp)

target_compile_definitions(function_sizes_test PRIVATE OBVR_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

if(NOT MSVC)
	target_compile_options(function_sizes_test PRIVATE -Wall -Wextra)
else()
	target_compile_options(function_sizes_test PRIVATE /EHsc)  # it reads files through iostreams
endif()

add_test(NAME function_sizes COMMAND function_sizes_test)

add_executable(free_aim_test FreeAimTest.cpp)
target_include_directories(free_aim_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(free_aim_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME free_aim COMMAND free_aim_test)

add_executable(obng_stereo_test ObngStereoTest.cpp)

target_include_directories(obng_stereo_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(obng_stereo_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME obng_stereo COMMAND obng_stereo_test)

add_executable(dynamic_resolution_logic_test DynamicResolutionLogicTest.cpp)

target_include_directories(dynamic_resolution_logic_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(dynamic_resolution_logic_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME dynamic_resolution_logic COMMAND dynamic_resolution_logic_test)

add_executable(present_hook_logic_test PresentHookLogicTest.cpp)
target_include_directories(present_hook_logic_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(present_hook_logic_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME present_hook_logic COMMAND present_hook_logic_test)

add_executable(walker_grip_test WalkerGripTest.cpp)
target_include_directories(walker_grip_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(walker_grip_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME walker_grip COMMAND walker_grip_test)

add_executable(body_give_test BodyGiveTest.cpp)
target_include_directories(body_give_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(body_give_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME body_give COMMAND body_give_test)

# The menus as a tablet in the off hand (vr/TabletLogic.h): pure.
add_executable(tablet_test TabletTest.cpp)
target_include_directories(tablet_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet COMMAND tablet_test)

# The tablet on the hand that carries it (vr/HandReach.h, PlaceTablet's reach): pure.
add_executable(tablet_on_hand_test TabletOnHandTest.cpp)
target_include_directories(tablet_on_hand_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_on_hand_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_on_hand COMMAND tablet_on_hand_test)

# The holding hand's four fingers kept behind the tablet's page (vr/HeldFingers.h): pure.
add_executable(held_fingers_test HeldFingersTest.cpp)
target_include_directories(held_fingers_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(held_fingers_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME held_fingers COMMAND held_fingers_test)

# The holding hand's finger skin measured from its drawn vertices (vr/FingerSkin.h): pure.
add_executable(finger_skin_test FingerSkinTest.cpp)
target_include_directories(finger_skin_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(finger_skin_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME finger_skin COMMAND finger_skin_test)

# The laser yielding to the finger at the tablet (vr/TouchHandover.h): pure.
add_executable(touch_handover_test TouchHandoverTest.cpp)
target_include_directories(touch_handover_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(touch_handover_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME touch_handover COMMAND touch_handover_test)

# The boxes on the tablet's page (vr/TabletBoxes.h): pure.
add_executable(tablet_boxes_test TabletBoxesTest.cpp)
target_include_directories(tablet_boxes_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_boxes_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_boxes COMMAND tablet_boxes_test)

# A new box over the tablet's page never seen at the game's place
# (vr::MoveBoxAtPassEntry; docs/flicker-inventory.md TAB-6): pure.
add_executable(tablet_box_pass_test TabletBoxPassTest.cpp)
target_include_directories(tablet_box_pass_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_box_pass_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_box_pass COMMAND tablet_box_pass_test)

# The frames the tablet's menus close on (vr/TabletClose.h): pure.
add_executable(tablet_close_test TabletCloseTest.cpp)
target_include_directories(tablet_close_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_close_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_close COMMAND tablet_close_test)

# What of the tablet's menus may show where (vr/TabletOverlayGate.h): pure.
add_executable(tablet_overlay_gate_test TabletOverlayGateTest.cpp)
target_include_directories(tablet_overlay_gate_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_overlay_gate_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_overlay_gate COMMAND tablet_overlay_gate_test)

# The tablet's per-frame trace and the frames the rule forbids (vr/TabletTrace.h): pure.
add_executable(tablet_trace_test TabletTraceTest.cpp)
target_include_directories(tablet_trace_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_trace_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_trace COMMAND tablet_trace_test)

# The overlay standing in the frame the eyes miss the tablet, through the frame's pipeline (NEW-1): pure.
add_executable(tablet_stand_in_test TabletStandInTest.cpp)
target_include_directories(tablet_stand_in_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_stand_in_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_stand_in COMMAND tablet_stand_in_test)

# The last page held through frames with none read (vr/TabletPageHold.h): pure.
add_executable(tablet_page_hold_test TabletPageHoldTest.cpp)
target_include_directories(tablet_page_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_page_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_page_hold COMMAND tablet_page_hold_test)

# The B's unrolling clock through a short gap (vr::StepUnrollClock): pure.
add_executable(tablet_unroll_clock_test TabletUnrollClockTest.cpp)
target_include_directories(tablet_unroll_clock_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_unroll_clock_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_unroll_clock COMMAND tablet_unroll_clock_test)

# The tablet rolling up instead of vanishing, frame by frame (vr/TabletScroll.h, TAB-10): pure.
add_executable(tablet_roll_up_test TabletRollUpTest.cpp)
target_include_directories(tablet_roll_up_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_roll_up_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_roll_up COMMAND tablet_roll_up_test)

# The texts beside the tablet's page, shown above it (vr/TabletTexts.h): pure.
add_executable(tablet_texts_test TabletTextsTest.cpp)
target_include_directories(tablet_texts_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_texts_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_texts COMMAND tablet_texts_test)

# The watch on the tablet's figure, for the log (vr/TabletFigureWatch.h): pure.
add_executable(tablet_figure_watch_test TabletFigureWatchTest.cpp)
target_include_directories(tablet_figure_watch_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_figure_watch_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_figure_watch COMMAND tablet_figure_watch_test)

# The figure's rectangle held steady for the tablet (vr/TabletFigureSteady.h): pure.
add_executable(tablet_figure_steady_test TabletFigureSteadyTest.cpp)
target_include_directories(tablet_figure_steady_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_figure_steady_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_figure_steady COMMAND tablet_figure_steady_test)

# Whether the page's own pictures lie over the figure's place (vr/TabletFigureCover.h): pure.
add_executable(tablet_figure_cover_test TabletFigureCoverTest.cpp)
target_include_directories(tablet_figure_cover_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_figure_cover_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_figure_cover COMMAND tablet_figure_cover_test)

# The tablet's tab strip and its Mirror tab (vr/TabletTabs.h, vr/TabletTabStrip.h): pure.
add_executable(tablet_tabs_test TabletTabsTest.cpp)
target_include_directories(tablet_tabs_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_tabs_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_tabs COMMAND tablet_tabs_test)

# The mirror page, its tab's picture and the dust texture (vr/MirrorPage.h, vr/MirrorDust.h): pure.
add_executable(mirror_page_test MirrorPageTest.cpp)
target_include_directories(mirror_page_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_page_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_page COMMAND mirror_page_test)

# The mirror's reflection, stage 2 (vr/MirrorGlassLogic.h): the reflected camera, its
# off-axis frustum, the picture's size and every refusal of the pass. Pure.
add_executable(mirror_glass_test MirrorGlassTest.cpp)
target_include_directories(mirror_glass_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_glass_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_glass COMMAND mirror_glass_test)

# The Mirror tab as a tablet's camera (vr/MirrorCameraLogic.h, docs/mirror-spec.md 20): the
# lenses, the tap and the swipe on the glass, the back lens's camera, the shutter, the photo. Pure.
add_executable(mirror_camera_test MirrorCameraTest.cpp)
target_include_directories(mirror_camera_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_camera_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_camera COMMAND mirror_camera_test)

# The camera's buttons on the Mirror tab's glass (vr/MirrorCameraUi.h, vr/MirrorCameraIcons.h,
# docs/mirror-spec.md 20.6): the layout, a press, the self-timer frame by frame, the look, the
# icons' texels. Pure.
add_executable(mirror_camera_ui_test MirrorCameraUiTest.cpp)
target_include_directories(mirror_camera_ui_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_camera_ui_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_camera_ui COMMAND mirror_camera_ui_test)

# The skin build stamp across the mirror's passes (game/MirrorStampLogic.h, docs/mirror-spec.md
# 15): the palette builder's rule, a frame of two passes played over plain values - every skin
# built for its pass's camera - and when the renderer's stamp is counted up. Pure.
add_executable(mirror_stamp_test MirrorStampTest.cpp)
target_include_directories(mirror_stamp_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_stamp_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_stamp COMMAND mirror_stamp_test)

# The sky in the mirror's render (game/MirrorSkyLogic.h, docs/mirror-spec.md 16): the camera
# node's local translation that makes the engine's own copy put the Sky root on the mirror's
# camera, every refusal, and the sky's stereo in the two mirror cameras before and after. Pure.
add_executable(mirror_sky_test MirrorSkyTest.cpp)
target_include_directories(mirror_sky_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_sky_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_sky COMMAND mirror_sky_test)

# The water's reflection in the mirror's render (render/WaterReprojection.h
# EngineReflectionFrustumFor, docs/mirror-spec.md 16): a model of the engine's planar reflection
# (0x0049BEF0's camera, the stock water shader's lookup) played over the owner's measured
# frustums - the lookup against the map's texel before and after the frustum's top and bottom
# are mirrored for the engine's reflection camera - and the rule's refusals. Pure.
add_executable(mirror_water_test MirrorWaterTest.cpp)
target_include_directories(mirror_water_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_water_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_water COMMAND mirror_water_test)

# The player's head in the mirror's render only, stage 3 (game/MirrorHeadLogic.h): what is
# switched for the pass and put back after it, with every refusal. Pure.
add_executable(mirror_head_test MirrorHeadTest.cpp)
target_include_directories(mirror_head_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_head_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_head COMMAND mirror_head_test)

# The mouth in the mirror following the voice (docs/mirror-spec.md 19): the voice's loudness
# made into the mouth's opening (game/MouthEnvelopeLogic.h), the microphone's formats, levels
# and opening times (platform/MicLevelLogic.h), and what the mirror writes into the face, with
# every refusal (game/MirrorMouthLogic.h). Pure.
add_executable(mouth_envelope_test MouthEnvelopeTest.cpp)
target_include_directories(mouth_envelope_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mouth_envelope_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mouth_envelope COMMAND mouth_envelope_test)

add_executable(mic_level_test MicLevelTest.cpp)
target_include_directories(mic_level_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mic_level_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mic_level COMMAND mic_level_test)

add_executable(mirror_mouth_test MirrorMouthTest.cpp)
target_include_directories(mirror_mouth_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_mouth_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_mouth COMMAND mirror_mouth_test)

# The mirror's steady picture (vr/MirrorSteadyLogic.h, vr/MirrorGlassMap.h): the glass's pose
# through a One Euro filter with its margin, and the picture laid onto the glass as it is through
# the camera it was rendered with, projectively, with every refusal. Pure.
add_executable(mirror_steady_test MirrorSteadyTest.cpp)
target_include_directories(mirror_steady_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_steady_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_steady COMMAND mirror_steady_test)

add_executable(mirror_glass_map_test MirrorGlassMapTest.cpp)
target_include_directories(mirror_glass_map_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_glass_map_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_glass_map COMMAND mirror_glass_map_test)

# The mirror steadied in the room, not the world (vr/MirrorRoomLogic.h, docs/mirror-spec.md 17):
# the room from the head, the hands landing on their tracked pose in it, the camera and the
# picture's view carried between room and world, and the run that sent the glass's corners
# past the picture before. Pure but for the pose conversions HandMode uses.
add_executable(mirror_room_test MirrorRoomTest.cpp ../src/vr/HeadOffset.cpp ../src/vr/Quaternion.cpp)
target_include_directories(mirror_room_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_room_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_room COMMAND mirror_room_test)

# The head in the mirror turned with the headset (game/MirrorHeadTurnLogic.h, docs/mirror-spec.md
# 17, 18): the face made the headset's frame on the held head, the local under the parent at
# the pass, every refusal, frame by frame. Pure but for HeadingOf.
add_executable(mirror_head_turn_test MirrorHeadTurnTest.cpp ../src/core/Rotation.cpp)
target_include_directories(mirror_head_turn_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_head_turn_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_head_turn COMMAND mirror_head_turn_test)

# The face's own frame for the head in the mirror (game/MirrorHeadFaceLogic.h,
# docs/mirror-spec.md 18): which skin-to-bone turns are a face, the face kept frame by
# frame for its head, its frame in the world, the gaze against the glass with the
# geometry of the run of 2026-11-28 23:07, the cost line's gaze. Pure.
add_executable(mirror_head_face_test MirrorHeadFaceTest.cpp)
target_include_directories(mirror_head_face_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_head_face_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_head_face COMMAND mirror_head_face_test)

# The mirror's depth, stage 4 (vr/MirrorDepthLogic.h, docs/mirror-spec.md 14): each eye's
# reflected camera, the mode a frame runs in from the setting and the budget with its
# hysteresis, which eyes render, the pictures each eye's glass shows, the cost line. Pure.
add_executable(mirror_depth_test MirrorDepthTest.cpp)
target_include_directories(mirror_depth_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mirror_depth_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mirror_depth COMMAND mirror_depth_test)

# How far ahead the poses are predicted when the wait comes late (vr/PosePrediction.h): pure.
add_executable(pose_prediction_test PosePredictionTest.cpp)
target_include_directories(pose_prediction_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(pose_prediction_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME pose_prediction COMMAND pose_prediction_test)

# The tablet as a scroll (vr/TabletScroll.h): pure.
add_executable(tablet_scroll_test TabletScrollTest.cpp ../src/vr/Quaternion.cpp)
target_include_directories(tablet_scroll_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_scroll_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_scroll COMMAND tablet_scroll_test)

# Which hand holds the tablet once it is open (vr/TabletHolder.h).
add_executable(tablet_holder_test TabletHolderTest.cpp)
target_include_directories(tablet_holder_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_holder_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_holder COMMAND tablet_holder_test)

# A book held in the hand, read with A (vr/HeldBookRead.h): pure.
add_executable(held_book_read_test HeldBookReadTest.cpp)
target_include_directories(held_book_read_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(held_book_read_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME held_book_read COMMAND held_book_read_test)

# Who gets a closing grip where the tablet's gesture and a handover overlap (vr/GripClaim.h).
add_executable(grip_claim_test GripClaimTest.cpp)
target_include_directories(grip_claim_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grip_claim_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grip_claim COMMAND grip_claim_test)

# The tablet's pages by the right stick (vr/TabletPages.h).
add_executable(tablet_pages_test TabletPagesTest.cpp)
target_include_directories(tablet_pages_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_pages_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_pages COMMAND tablet_pages_test)

# The finger on the tablet as a touch screen and the tap's tip from the drawn
# index finger (vr/TabletTouch.h, vr/FingerTip.h).
add_executable(tablet_touch_test TabletTouchTest.cpp ../src/vr/Quaternion.cpp)
target_include_directories(tablet_touch_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_touch_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_touch COMMAND tablet_touch_test)

# Where the game's menu is for the pointing hand (vr/MenuPlace.h), and the
# tablet's flows through the hand mode.
add_executable(menu_place_test
	MenuPlaceTest.cpp
	../src/vr/HandMode.cpp
	../src/vr/HandSides.cpp
	../src/vr/HandLags.cpp
	../src/vr/HeadOffset.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(menu_place_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(menu_place_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME menu_place COMMAND menu_place_test)

# Books and letters in the hand (vr/TabletBook.h), through the hand mode too.
add_executable(tablet_book_test
	TabletBookTest.cpp
	../src/vr/HandMode.cpp
	../src/vr/HandSides.cpp
	../src/vr/HandLags.cpp
	../src/vr/HeadOffset.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(tablet_book_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_book_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_book COMMAND tablet_book_test)

add_executable(head_cull_test HeadCullTest.cpp)
target_include_directories(head_cull_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(head_cull_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME head_cull COMMAND head_cull_test)

add_executable(throw_noise_test ThrowNoiseTest.cpp)
target_include_directories(throw_noise_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(throw_noise_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME throw_noise COMMAND throw_noise_test)

add_executable(camp_kill_test CampKillTest.cpp)
target_include_directories(camp_kill_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(camp_kill_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME camp_kill COMMAND camp_kill_test)

add_executable(game_master_test GameMasterTest.cpp)
target_include_directories(game_master_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(game_master_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME game_master COMMAND game_master_test)

add_executable(real_height_test RealHeightTest.cpp)
target_include_directories(real_height_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(real_height_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME real_height COMMAND real_height_test)

add_executable(blade_material_test BladeMaterialTest.cpp)
target_include_directories(blade_material_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(blade_material_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME blade_material COMMAND blade_material_test)

add_executable(blade_entry_test BladeEntryTest.cpp)
target_include_directories(blade_entry_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(blade_entry_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME blade_entry COMMAND blade_entry_test)

add_executable(hold_claims_test HoldClaimsTest.cpp)
target_include_directories(hold_claims_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(hold_claims_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME hold_claims COMMAND hold_claims_test)

add_executable(neck_bleed_test NeckBleedTest.cpp)
target_include_directories(neck_bleed_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(neck_bleed_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME neck_bleed COMMAND neck_bleed_test)

add_executable(blade_stick_test BladeStickTest.cpp)
target_include_directories(blade_stick_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(blade_stick_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME blade_stick COMMAND blade_stick_test)

add_executable(cut_mark_test CutMarkTest.cpp)
target_include_directories(cut_mark_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(cut_mark_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME cut_mark COMMAND cut_mark_test)

add_executable(blade_blood_test BladeBloodTest.cpp)
target_include_directories(blade_blood_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(blade_blood_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME blade_blood COMMAND blade_blood_test)

add_executable(engine_anim_view_test EngineAnimViewTest.cpp)

target_include_directories(engine_anim_view_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(engine_anim_view_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME engine_anim_view COMMAND engine_anim_view_test)

add_executable(blade_sweep_test BladeSweepTest.cpp)
target_include_directories(blade_sweep_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(blade_sweep_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME blade_sweep COMMAND blade_sweep_test)

add_executable(body_keep_test BodyKeepTest.cpp)
target_include_directories(body_keep_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(body_keep_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME body_keep COMMAND body_keep_test)

add_executable(message_box_logic_test MessageBoxLogicTest.cpp)

target_include_directories(message_box_logic_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(message_box_logic_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME message_box_logic COMMAND message_box_logic_test)

add_executable(walkers_disguise_test WalkersDisguiseTest.cpp)
target_include_directories(walkers_disguise_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(walkers_disguise_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME walkers_disguise COMMAND walkers_disguise_test)

add_executable(guide_stage_test GuideStageTest.cpp)

target_include_directories(guide_stage_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(guide_stage_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME guide_stage COMMAND guide_stage_test)

add_executable(gear_wear_test GearWearTest.cpp)

target_include_directories(gear_wear_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(gear_wear_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME gear_wear COMMAND gear_wear_test)

add_executable(body_yaw_hand_over_test BodyYawHandOverTest.cpp)
target_include_directories(body_yaw_hand_over_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(body_yaw_hand_over_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME body_yaw_hand_over COMMAND body_yaw_hand_over_test)

add_executable(wear_check_test WearCheckTest.cpp)
target_include_directories(wear_check_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(wear_check_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME wear_check COMMAND wear_check_test)

add_executable(mark_dump_test MarkDumpTest.cpp)
target_include_directories(mark_dump_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(mark_dump_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME mark_dump COMMAND mark_dump_test)


add_executable(options_vr_buttons_test OptionsVrButtonsTest.cpp)
target_include_directories(options_vr_buttons_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(options_vr_buttons_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME options_vr_buttons COMMAND options_vr_buttons_test)

add_executable(kept_on_body_test KeptOnBodyTest.cpp)
target_include_directories(kept_on_body_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(kept_on_body_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME kept_on_body COMMAND kept_on_body_test)

# The weapon slot the body's sheath and the hips' copies are decided from, frame by frame
# through a reach's equip (camera/hands/EquippedForBody.h): pure.
add_executable(equipped_for_body_test EquippedForBodyTest.cpp)
target_include_directories(equipped_for_body_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(equipped_for_body_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME equipped_for_body COMMAND equipped_for_body_test)

add_executable(place_near_test PlaceNearTest.cpp)
target_include_directories(place_near_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(place_near_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME place_near COMMAND place_near_test)

add_executable(bone_write_test BoneWriteTest.cpp)
target_include_directories(bone_write_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bone_write_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bone_write COMMAND bone_write_test)

add_executable(contact_cost_test ContactCostTest.cpp)
target_include_directories(contact_cost_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(contact_cost_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME contact_cost COMMAND contact_cost_test)

# Which library the backend reaches OpenVR through (vr/OpenVRLibrary.h): the
# shipped one, or the harness's stand-in named in [Debug] OpenVRLibrary.
add_executable(openvr_library_test OpenVRLibraryTest.cpp)

target_include_directories(openvr_library_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(openvr_library_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME openvr_library COMMAND openvr_library_test)

# What the harness's stand-in OpenVR runtime answers (tools/mock-openvr/
# MockRuntime.h; the DLL itself is built with OBVR.dll).
add_executable(mock_runtime_test MockRuntimeTest.cpp)

target_include_directories(mock_runtime_test PRIVATE ../src ../tools/mock-openvr)

if(NOT MSVC)
	target_compile_options(mock_runtime_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME mock_runtime COMMAND mock_runtime_test)

# The stand-in runtime moving and pacing as SteamVR does (tools/mock-openvr/
# MockMotion.h), and OBVR's late pose prediction against it.
add_executable(mock_motion_test MockMotionTest.cpp)

target_include_directories(mock_motion_test PRIVATE ../src ../tools/mock-openvr)

if(NOT MSVC)
	target_compile_options(mock_motion_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME mock_motion COMMAND mock_motion_test)

# The backend against the stand-in runtime itself: openvr_mock.dll is built
# here as well, beside the test, and loaded through LoadLibrary - so Windows
# only, like the backend's own test.
if(WIN32)
	add_library(openvr_mock SHARED ../tools/mock-openvr/MockOpenVR.cpp)
	target_include_directories(openvr_mock PRIVATE ../src ../tools/mock-openvr)
	set_target_properties(openvr_mock PROPERTIES
		OUTPUT_NAME "openvr_mock"
		PREFIX ""
		SUFFIX ".dll"
	)

	add_executable(openvr_stand_in_test
		OpenVRStandInTest.cpp
		WaterVRReplayStub.cpp
		../src/vr/OpenVRBackend.cpp
		../src/vr/OpenVRFramePoses.cpp
		../src/vr/OpenVRHandPoses.cpp
		../src/vr/OpenVRLibrary.cpp
		../src/vr/OpenVRControllerKind.cpp
		../src/core/SelfCheckNotes.cpp
		../src/perf/Profiler.cpp
		../src/perf/ProfileLogic.cpp
		../src/perf/GpuQueries.cpp
		../src/vr/Quaternion.cpp
		../src/core/Log.cpp
		../src/platform/PluginPath.cpp
		../src/render/GameDevice.cpp
	)

	target_include_directories(openvr_stand_in_test PRIVATE ../src)
	add_dependencies(openvr_stand_in_test openvr_mock)

	if(NOT MSVC)
		target_compile_options(openvr_stand_in_test PRIVATE -Wall -Wextra)
	endif()

	add_test(NAME openvr_stand_in COMMAND openvr_stand_in_test)
endif()

# The harness's parallel runs (tools/harness_mirror.py): the slot's mirror of
# the game folder, whose game is whose, what the slot's prefix takes again.
if(Python3_Interpreter_FOUND)
	add_test(NAME harness_mirror
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/HarnessMirrorTest.py)
endif()

add_executable(recording_test RecordingTest.cpp)
target_include_directories(recording_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(recording_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME recording COMMAND recording_test)

add_executable(load_edge_probe_test LoadEdgeProbeTest.cpp)
target_include_directories(load_edge_probe_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(load_edge_probe_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME load_edge_probe COMMAND load_edge_probe_test)

# OBVR's stand-in bones (game/FakeBone.h): a parent the engine can read.
add_executable(fake_bone_test FakeBoneTest.cpp)
target_include_directories(fake_bone_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(fake_bone_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME fake_bone COMMAND fake_bone_test)

# The drawn weapon kept at its rest through an action and its way back
# (vr/WeaponRestLogic.h, HoldWeaponAtRest).
add_executable(weapon_rest_test WeaponRestTest.cpp)
target_include_directories(weapon_rest_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_rest_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_rest COMMAND weapon_rest_test)

# [Debug] HandFitProbe's arithmetic: a bone and the drawn weapon read in the
# controller's own axes (vr/HandFitProbeLogic.h).
add_executable(hand_fit_probe_test HandFitProbeTest.cpp)
target_include_directories(hand_fit_probe_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(hand_fit_probe_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME hand_fit_probe COMMAND hand_fit_probe_test)

# A hand's fit taken from its controller's grip pose: the component as a
# grip, the fit it asks for, whose fit a hand has (game/GripFitLogic.h).
add_executable(grip_fit_logic_test
	GripFitLogicTest.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(grip_fit_logic_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(grip_fit_logic_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME grip_fit_logic COMMAND grip_fit_logic_test)

# The hold along the weapon a handover left, kept in the co-save and taken
# after a load (vr/HandoverHoldSave.h, game/QuickKeyPages.cpp 'OBWH').
add_executable(handover_hold_save_test HandoverHoldSaveTest.cpp)
target_include_directories(handover_hold_save_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(handover_hold_save_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME handover_hold_save COMMAND handover_hold_save_test)

# The body's sheath nodes kept still through the draw and the sheathe
# (game/SheathHoldLogic.h, game/BodySheaths.cpp).
add_executable(sheath_hold_test SheathHoldTest.cpp)
target_include_directories(sheath_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(sheath_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME sheath_hold COMMAND sheath_hold_test)

add_executable(pull_hold_test PullHoldTest.cpp)
target_include_directories(pull_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(pull_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME pull_hold COMMAND pull_hold_test)

add_executable(arm_draw_trace_test ArmDrawTraceTest.cpp ../src/core/Rotation.cpp)
target_include_directories(arm_draw_trace_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(arm_draw_trace_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME arm_draw_trace COMMAND arm_draw_trace_test)

# The worn shield held rigid to the pinned left hand (game/ShieldHoldLogic.h,
# game/ShieldHold.cpp).
add_executable(shield_hold_test ShieldHoldTest.cpp ../src/core/Rotation.cpp)
target_include_directories(shield_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(shield_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME shield_hold COMMAND shield_hold_test)

add_executable(shield_outline_test ShieldOutlineTest.cpp)

target_include_directories(shield_outline_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(shield_outline_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME shield_outline COMMAND shield_outline_test)

add_executable(shield_plate_test ShieldPlateTest.cpp)

target_include_directories(shield_plate_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(shield_plate_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME shield_plate COMMAND shield_plate_test)

add_executable(main_menu_dome_test MainMenuDomeTest.cpp)

target_include_directories(main_menu_dome_test PRIVATE ../src)

if(NOT MSVC)
	target_compile_options(main_menu_dome_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME main_menu_dome COMMAND main_menu_dome_test)

add_executable(view_back_test ViewBackTest.cpp)
target_include_directories(view_back_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(view_back_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME view_back COMMAND view_back_test)

add_executable(weapon_hand_body_test WeaponHandBodyTest.cpp)
target_include_directories(weapon_hand_body_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_hand_body_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_hand_body COMMAND weapon_hand_body_test)

add_executable(view_after_knockdown_test ViewAfterKnockdownTest.cpp)
target_include_directories(view_after_knockdown_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(view_after_knockdown_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME view_after_knockdown COMMAND view_after_knockdown_test)

add_executable(hand_dropout_test HandDropoutTest.cpp)
target_include_directories(hand_dropout_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(hand_dropout_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME hand_dropout COMMAND hand_dropout_test)

# The tablet's pieces cut at the eye's near plane (render/NearClip.h;
# docs/flicker-inventory.md TAB-5): pure.
add_executable(near_clip_test NearClipTest.cpp)
target_include_directories(near_clip_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(near_clip_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME near_clip COMMAND near_clip_test)

# The start guide's pages handed over in one window (ui/FirstStart.h
# FirstStartTurnTo; docs/flicker-inventory.md OB-1): pure.
add_executable(first_start_turn_test FirstStartTurnTest.cpp)
target_include_directories(first_start_turn_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(first_start_turn_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME first_start_turn COMMAND first_start_turn_test)

# A trigger held from before a menu never clicks in it (vr/MenuPress.h
# StepMenuPresses; docs/flicker-inventory.md MM-1): pure.
add_executable(menu_press_carry_test MenuPressCarryTest.cpp)
target_include_directories(menu_press_carry_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(menu_press_carry_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME menu_press_carry COMMAND menu_press_carry_test)

# Swimming with the arms: a held hand pulled through the water carries the
# swimmer the other way, the glide, the push back, the stick and the arms
# together (vr/SwimStroke.h, docs/swimming-spec.md).
add_executable(swim_stroke_test SwimStrokeTest.cpp)
target_include_directories(swim_stroke_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(swim_stroke_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME swim_stroke COMMAND swim_stroke_test)

# The swimmer's log: a stroke from the catch to the let go, a closed grip
# that holds no water, the summary on leaving the water (vr/SwimLog.h).
add_executable(swim_log_test SwimLogTest.cpp)
target_include_directories(swim_log_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(swim_log_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME swim_log COMMAND swim_log_test)

# What the strokes keep quiet - the swings, the fists, the grab, the arm-swing
# run, the tablet's unroll - through the hand mode (vr/SwimQuiet.h).
add_executable(swim_quiet_test
	SwimQuietTest.cpp
	../src/vr/HandMode.cpp
	../src/vr/HandSides.cpp
	../src/vr/HandLags.cpp
	../src/vr/HeadOffset.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(swim_quiet_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(swim_quiet_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME swim_quiet COMMAND swim_quiet_test)

# The camera base held through a conversation (camera/DialogBase.h): pure.
add_executable(dialog_base_test DialogBaseTest.cpp)
target_include_directories(dialog_base_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(dialog_base_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME dialog_base COMMAND dialog_base_test)

# OBVR's windows handed over without a frame of the game between them
# (ui/NativeHandOver.h; docs/flicker-inventory.md NM-1): pure, frame by frame
# against a model of the game's generic slot.
add_executable(native_hand_over_test NativeHandOverTest.cpp)
target_include_directories(native_hand_over_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(native_hand_over_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME native_hand_over COMMAND native_hand_over_test)

# The native windows' per-frame trace's budget (game/NativeMenuTraceLogic.h): pure.
add_executable(native_menu_trace_test NativeMenuTraceTest.cpp)
target_include_directories(native_menu_trace_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(native_menu_trace_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME native_menu_trace COMMAND native_menu_trace_test)

add_executable(bloom_filter_test BloomFilterTest.cpp)
target_include_directories(bloom_filter_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(bloom_filter_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME bloom_filter COMMAND bloom_filter_test)

# The tablet's two-grip unroll with the bare fists drawn (vr/MenuPlace.h
# ScrollFrameOf's gate), frame by frame through the hand mode.
add_executable(tablet_scroll_fists_test
	TabletScrollFistsTest.cpp
	../src/vr/HandMode.cpp
	../src/vr/HandSides.cpp
	../src/vr/HandLags.cpp
	../src/vr/HeadOffset.cpp
	../src/vr/Quaternion.cpp
	../src/core/Rotation.cpp
	../src/core/Smoothing.cpp
)
target_include_directories(tablet_scroll_fists_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(tablet_scroll_fists_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME tablet_scroll_fists COMMAND tablet_scroll_fists_test)

# The body and its arms through a conversation and a merchant's barter
# (camera/FrameLogic.h BodyAwayForMenus), frame by frame.
add_executable(body_in_conversation_test
	BodyInConversationTest.cpp
	../src/camera/FrameLogic.cpp
	../src/core/Rotation.cpp
)
target_include_directories(body_in_conversation_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(body_in_conversation_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME body_in_conversation COMMAND body_in_conversation_test)

# Riding by the reins: a rein taken in front of the rider, the flick and the
# trigger as a gait up, steering by the hands' way, the pull as a gait down, a
# stand and backing, the coast with the reins let go, the horse's turn by the
# reins' share (vr/Reins.h, docs/riding-reins-spec.md).
add_executable(reins_test ReinsTest.cpp)
target_include_directories(reins_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(reins_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME reins COMMAND reins_test)

# The reins drawn: the straps' curve (slack, taut, exactly the length), the
# neck laid under them, the ends (two hands, one with both, none, the roles
# swapped), the rings mirrored, the length setting, a mount, a dismount, a
# load and the switch off (vr/ReinsDrawn.h, docs/riding-reins-spec.md 7).
add_executable(reins_drawn_test ReinsDrawnTest.cpp)
target_include_directories(reins_drawn_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(reins_drawn_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME reins_drawn COMMAND reins_drawn_test)

add_executable(power_swing_direction_test PowerSwingDirectionTest.cpp)
target_include_directories(power_swing_direction_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(power_swing_direction_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME power_swing_direction COMMAND power_swing_direction_test)

add_executable(crash_sound_map_test CrashSoundMapTest.cpp)
target_include_directories(crash_sound_map_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(crash_sound_map_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME crash_sound_map COMMAND crash_sound_map_test)

add_executable(fore_roll_continue_test ForeRollContinueTest.cpp)
target_include_directories(fore_roll_continue_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(fore_roll_continue_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME fore_roll_continue COMMAND fore_roll_continue_test)

# The living as bodies: the bones a hold and a touch soften, the way back,
# every end of a hold (game/LivingHoldLogic.h).
add_executable(living_hold_test LivingHoldTest.cpp)
target_include_directories(living_hold_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(living_hold_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME living_hold COMMAND living_hold_test)

# The weapon body let go of by the engine: when it leaves the Havok world
# first, so no corpse hangs from it (game/WeaponBodyReleaseLogic.h).
add_executable(weapon_body_release_test WeaponBodyReleaseTest.cpp)
target_include_directories(weapon_body_release_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(weapon_body_release_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME weapon_body_release COMMAND weapon_body_release_test)

# OBVR's models let go when the game quits: the call it goes in at, and that
# what each holder is told means "nothing" (game/QuitReleaseLogic.h).
add_executable(quit_release_test QuitReleaseTest.cpp ../src/core/AroundCall.cpp ../src/core/CodeWriter.cpp)
target_include_directories(quit_release_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(quit_release_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME quit_release COMMAND quit_release_test)

# The empty-world watch's rule: a world that stops drawing with no menu up,
# said once a stretch (render/EmptyWorldLogic.h).
add_executable(empty_world_test EmptyWorldTest.cpp)
target_include_directories(empty_world_test PRIVATE ../src)
if(NOT MSVC)
	target_compile_options(empty_world_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME empty_world COMMAND empty_world_test)
