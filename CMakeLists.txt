cmake_minimum_required(VERSION 3.20)

project(OBVR VERSION 0.3.0 LANGUAGES CXX C)

# OBVR loads as a plugin into Oblivion.exe. That is 32 bit, so the DLL has to
# be 32 bit as well - there is no way around it.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
	message(FATAL_ERROR
		"OBVR must be built for x86 (32 bit), found: ${CMAKE_SIZEOF_VOID_P}*8 bit.\n"
		"MSVC:  cmake -A Win32 ...\n"
		"Linux: cmake --toolchain cmake/toolchain-linux-clang-cl.cmake ...")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(OBVR_NO_WINSDK)
	# This has to live here rather than in the toolchain file: CMake's
	# platform module sets the list again afterwards and would append user32,
	# gdi32, ole32 and others that do not exist without the SDK.
	set(CMAKE_CXX_STANDARD_LIBRARIES "" CACHE STRING "" FORCE)
endif()

add_library(OBVR SHARED
	src/Plugin.cpp
	src/test/HandScriptRuntime.cpp
	src/test/PoseRecorder.cpp
	src/test/WaterVRTestRuntime.cpp
	src/camera/CameraHook.cpp
	src/render/StageHost.cpp
	src/render/GameDomeJob.cpp
	src/stage/DomeBuild.cpp
	src/game/GuideTrack.cpp
	src/camera/EngineAnimView.cpp
	src/camera/EyeHeight.cpp
	src/camera/MarkEyes.cpp
	src/camera/BodyYawTurn.cpp
	src/camera/ChargenMenuView.cpp
	src/camera/RidingView.cpp
	src/camera/MenuFacingStep.cpp
	src/camera/HeldNameRowStep.cpp
	src/camera/TargetRowLog.cpp
	src/camera/ViewAnchorStep.cpp
	src/camera/RoomFollowFrame.cpp
	src/camera/StandingEyeFrame.cpp
	src/camera/ViewHandoverTrace.cpp
	src/camera/hands/Alchemy.cpp
	src/camera/hands/Archery.cpp
	src/camera/hands/ControllerLog.cpp
	src/camera/hands/ControlsOut.cpp
	src/camera/hands/TabletLines.cpp
	src/camera/hands/TabletTraceLog.cpp
	src/camera/hands/Dismember.cpp
	src/camera/hands/Gestures.cpp
	src/camera/hands/DragLog.cpp
	src/camera/HudFadeTrace.cpp
	src/camera/ViewFade.cpp
	src/camera/FrameFilms.cpp
	src/camera/LoadEdgeProbe.cpp
	src/camera/hands/DrawSpeed.cpp
	src/camera/hands/Grab.cpp
	src/camera/hands/GrabKeep.cpp
	src/camera/hands/Handover.cpp
	src/camera/hands/HandsInMenus.cpp
	src/camera/hands/Held.cpp
	src/camera/hands/HeldBookRead.cpp
	src/camera/hands/Doors.cpp
	src/camera/hands/MirrorCameraOut.cpp
	src/camera/hands/ThrowHits.cpp
	src/camera/hands/ThrowNoiseRun.cpp
	src/camera/hands/TorchBlow.cpp
	src/camera/hands/Kick.cpp
	src/camera/hands/LivingBones.cpp
	src/camera/hands/Hints.cpp
	src/camera/hands/Holster.cpp
	src/camera/hands/HolsterNear.cpp
	src/camera/hands/KeptOnBodyStep.cpp
	src/camera/hands/SheathGrab.cpp
	src/game/OptionsMenuVr.cpp
	src/camera/hands/HandReachRead.cpp
	src/camera/hands/HeldFingers.cpp
	src/camera/hands/LaserTargets.cpp
	src/camera/hands/FingerReads.cpp
	src/camera/hands/HandBrace.cpp
	src/camera/hands/Lockpick.cpp
	src/camera/hands/Locomotion.cpp
	src/camera/hands/Reins.cpp
	src/camera/hands/Swim.cpp
	src/camera/hands/SwimLog.cpp
	src/camera/hands/ReachRing.cpp
	src/camera/hands/Rings.cpp
	src/camera/hands/SlapTap.cpp
	src/camera/hands/ScriptPicture.cpp
	src/camera/hands/Swings.cpp
	src/camera/hands/ShieldBashApproach.cpp
	src/game/DrawSound.cpp
	src/camera/hands/ShieldBashTrace.cpp
	src/camera/hands/Teleport.cpp
	src/camera/hands/TwoHands.cpp
	src/camera/hands/HandoverHold.cpp
	src/camera/hands/ControllerGripFit.cpp
	src/camera/hands/HandFitProbe.cpp
	src/camera/hands/HandLagTrace.cpp
	src/game/PhysicsPlan.cpp
	src/camera/hands/TakeByHand.cpp
	src/camera/hands/ViewAfterLoad.cpp
	src/camera/hands/WalkersShake.cpp
	src/camera/hands/WalkersDisguise.cpp
	src/camera/hands/WeaponFrame.cpp
	src/camera/hands/WeaponRelease.cpp
	src/camera/hands/WorldHands.cpp
	src/camera/hands/WorldPush.cpp
	src/camera/hands/HandDropout.cpp
	src/camera/CameraTrampoline.cpp
	src/camera/CastTrampoline.cpp
	src/camera/FrameLogic.cpp
	src/ui/MenuFont.cpp
	src/ui/MenuCanvas.cpp
	src/ui/MenuModel.cpp
	src/ui/MenuPainter.cpp
	src/ui/SettingsList.cpp
	src/ui/SettingsLookup.cpp
	src/ui/SettingsMenuLayer.cpp
	src/ui/CanvasOverlay.cpp
	src/ui/EnemyHealthPainter.cpp
	src/ui/QuickMenuPainter.cpp
	src/ui/StowSpotPainter.cpp
	src/ui/HoldRingPainter.cpp
	src/ui/AlchemyCard.cpp
	src/ui/AlchemyCardPainter.cpp
	src/ui/AlchemyCardSource.cpp
	src/ui/HolsterSignPainter.cpp
	src/ui/GuidePanel.cpp
	src/ui/SettingsMenu.cpp
	src/ui/NativeSettings.cpp
	src/ui/Onboarding.cpp
	src/camera/LookControl.cpp
	src/core/CodeWriter.cpp
	src/core/Config.cpp
	src/core/ConfigRead.cpp
	src/core/ConfigSpell.cpp
	src/core/ConfigTablet.cpp
	src/core/ConfigHandHud.cpp
	src/core/ConfigDebug.cpp
	src/core/AroundCall.cpp
	src/core/EntryDetour.cpp
	src/core/Log.cpp
	src/core/Memory.cpp
	src/game/RefMemory.cpp
	src/core/Watchdog.cpp
	src/core/CrashHandler.cpp
	src/core/ExitReport.cpp
	src/perf/ProfileLogic.cpp
	src/perf/Profiler.cpp
	src/perf/GpuQueries.cpp
	src/core/Rotation.cpp
	src/core/Smoothing.cpp
	src/platform/Freestanding.cpp
	src/platform/GameWindow.cpp
	src/platform/ImportHook.cpp
	src/platform/PluginPath.cpp
	src/platform/UpdateFetch.cpp
	src/platform/MicLevel.cpp
	src/render/CursorPickHook.cpp
	src/render/CursorProbe.cpp
	src/render/DdsImage.cpp
	src/render/EyeGeometry.cpp
	src/render/EyeMirror.cpp
	src/render/EyeMirrorDarken.cpp
	src/render/EyeRecorder.cpp
	src/render/UiScreenSize.cpp
	src/game/AimAtSource.cpp
	src/game/DialogOverMenus.cpp
	src/game/DialogZoom.cpp
	src/game/FrameClock.cpp
	src/game/ScriptClock.cpp
	src/render/StreamCopy.cpp
	src/render/StreamReuse.cpp
	src/game/GameCamera.cpp
	src/game/BodyGive.cpp
	src/game/LimbPhysicsProbe.cpp
	src/game/LivingBodies.cpp
	src/camera/hands/LivingHold.cpp
	src/camera/hands/GrappleRagdoll.cpp
	src/render/EmptyWorldWatch.cpp
	src/game/WalkerGrip.cpp
	src/game/HeadCull.cpp
	src/game/MirrorHead.cpp
	src/game/MirrorSky.cpp
	src/game/MirrorMouth.cpp
	src/game/ThrowNoise.cpp
	src/game/CampKill.cpp
	src/game/MenuMode.cpp
	src/game/VRMenuBridge.cpp
	src/game/VRMenuIntentStub.cpp
	src/game/NativeMenuPrototype.cpp
	src/game/NativeMenuHost.cpp
	src/game/NativeMenuNotices.cpp
	src/game/NewsNotice.cpp
	src/game/NativeMenuTrace.cpp
	src/game/FirstStartSettings.cpp
	src/camera/KeyboardShutLog.cpp
	src/game/MenuPause.cpp
	src/game/TabletMenu.cpp
	src/game/BookMenuRead.cpp
	src/game/TabletTexts.cpp
	src/game/MenuFigure.cpp
	src/game/HandControls.cpp
	src/game/EngineInput.cpp
	src/game/MenuBackground.cpp
	src/game/CrosshairTarget.cpp
	src/game/WorldPickHook.cpp
	src/game/HeldNameHook.cpp
	src/game/WorldPickTrampoline.cpp
	src/game/FirstPersonArms.cpp
	src/game/FirstPersonHide.cpp
	src/game/EngineMovie.cpp
	src/game/ScreenFaders.cpp
	src/game/SkillCredit.cpp
	src/game/StrikeRules.cpp
	src/game/FlameProbe.cpp
	src/game/HorseTurn.cpp
	src/game/HorseTurnProbe.cpp
	src/game/DismountTrace.cpp
	src/game/DismountDelta.cpp
	src/game/ReinsDrawn.cpp
	src/game/PlayerAnimProbe.cpp
	src/game/FirstPersonDepth.cpp
	src/game/PlayerStagger.cpp
	src/game/StaggerSides.cpp
	src/camera/hands/PotionBelt.cpp
	src/camera/hands/AlchemyBenchHands.cpp
	src/game/HitShader.cpp
	src/game/ArrowShield.cpp
	src/game/BlockCone.cpp
	src/game/HandGrip.cpp
	src/game/DeathBody.cpp
	src/game/ShapeGrip.cpp
	src/game/HeldObject.cpp
	src/game/PlayerLookAt.cpp
	src/game/PlayerTeleport.cpp
	src/game/VanityCamera.cpp
	src/game/ControlBindings.cpp
	src/game/GrabPhysics.cpp
	src/game/HeldBookMenu.cpp
	src/game/WorldPush.cpp
	src/game/BladeContact.cpp
	src/game/BladeBodies.cpp
	src/game/FittedCapsules.cpp
	src/game/WeaponShape.cpp
	src/game/SkinRead.cpp
	src/game/WearCheck.cpp
	src/game/ShieldShape.cpp
	src/game/Parry.cpp
	src/game/CombatReach.cpp
	src/game/SlowApproach.cpp
	src/game/ActorExceptions.cpp
	src/game/CombatRing.cpp
	src/game/HintReads.cpp
	src/game/SheathTrace.cpp
	src/game/BodySheaths.cpp
	src/game/ArmRests.cpp
	src/game/BodyDiagnostics.cpp
	src/game/ContactCost.cpp
	src/game/AttackTempo.cpp
	src/game/ActorRoster.cpp
	src/game/EnemyHealth.cpp
	src/game/EnemyHealthModel.cpp
	src/game/HandBodies.cpp
	src/game/GameSound.cpp
	src/game/PlayerCapsule.cpp
	src/game/RagdollHold.cpp
	src/game/Shove.cpp
	src/game/KnockWatch.cpp
	src/game/KnockdownRoll.cpp
	src/game/GrabNearBody.cpp
	src/game/NearbyItems.cpp
	src/game/AnchoredRef.cpp
	src/game/GuideReturn.cpp
	src/game/ForearmLines.cpp
	src/game/StaffLine.cpp
	src/game/StuckArrow.cpp
	src/game/ReachTargets.cpp
	src/game/QuickKeys.cpp
	src/game/InventoryGrab.cpp
	src/game/WalkersLink.cpp
	src/game/CorpseTouch.cpp
	src/game/HandBlood.cpp
	src/game/Dismember.cpp
	src/game/CutJoints.cpp
	src/game/CutSkinSpan.cpp
	src/game/Necks.cpp
	src/game/NeckReach.cpp
	src/game/DismemberCaps.cpp
	src/game/CutCost.cpp
	src/game/HandReadCost.cpp
	src/game/BladeEntry.cpp
	src/game/BladeStick.cpp
	src/game/HoldClaims.cpp
	src/game/NeckBleed.cpp
	src/game/CutMarks.cpp
	src/game/ItemIcons.cpp
	src/game/QuickKeyPages.cpp
	src/game/HolsterSlots.cpp
	src/game/SpellBook.cpp
	src/game/ArmStump.cpp
	src/game/BodyIk.cpp
	src/game/BodyStep.cpp
	src/game/BodyRoom.cpp
	src/game/BodyUpright.cpp
	src/game/BoneMirrorRead.cpp
	src/game/TakeItem.cpp
	src/game/WeaponDrawSpeed.cpp
	src/game/WeaponBodyRelease.cpp
	src/game/WeaponHang.cpp
	src/game/FlameTrace.cpp
	src/game/BowDrawSound.cpp
	src/game/GearWear.cpp
	src/game/CompassHeading.cpp
	src/game/EquipWhileActing.cpp
	src/game/TargetMarker.cpp
	src/game/SceneFrame.cpp
	src/game/BowRelease.cpp
	src/game/BowVisual.cpp
	src/game/KeptOnBody.cpp
	src/game/OwnedNode.cpp
	src/game/QuitRelease.cpp
	src/game/ConsoleLine.cpp
	src/game/FastTravel.cpp
	src/game/SelfCheck.cpp
	src/game/TeleportNoise.cpp
	src/game/ArmDrawTrace.cpp
	src/game/ShieldHold.cpp
	src/game/HandBones.cpp
	src/game/HandAdjust.cpp
	src/game/BoundItem.cpp
	src/game/MeleeHits.cpp
	src/game/MeleeSweep.cpp
	src/game/TorchFire.cpp
	src/game/AlchemyBench.cpp
	src/game/GameLoadCount.cpp
	src/game/AlchemyBenchScene.cpp
	src/game/AlchemyBenchWorld.cpp
	src/game/AlchemyPredict.cpp
	src/game/AlchemyPredictCheck.cpp
	src/game/AlchemyPredictRead.cpp
	src/game/AlchemyPredictSettings.cpp
	src/game/AlchemyProbe.cpp
	src/game/AlchemyUnseenMenu.cpp
	src/game/TorchKeep.cpp
	src/game/FatigueCost.cpp
	src/game/BillboardTime.cpp
	src/game/ParticlesAfterPins.cpp
	src/game/GrassCone.cpp
	src/game/GrassSettings.cpp
	src/game/LockpickTrace.cpp
	src/game/ThirdPersonAimVisual.cpp
	src/game/PlayerBody.cpp
	src/game/PlayerHeadTrack.cpp
	src/game/FlyCam.cpp
	src/game/RoomFollow.cpp
	src/game/SwimStep.cpp
	src/game/AnalogWalk.cpp
	src/game/SpellOrb.cpp
	src/game/SpellOrbRevert.cpp
	src/game/SpellRelease.cpp
	src/game/SpellStrength.cpp
	src/camera/hands/SpellCharge.cpp
	src/game/Blood.cpp
	src/game/BodyView.cpp
	src/game/MenuType.cpp
	src/game/MenuCursor.cpp
	src/game/IniSettings.cpp
	src/game/OsCursor.cpp
	src/game/ControlWords.cpp
	src/game/MessageBoxTrace.cpp
	src/game/TutorialCards.cpp
	src/game/HudTiles.cpp
	src/game/Lead.cpp
	src/render/HandHudLayer.cpp
	src/render/HandHudMarks.cpp
	src/game/PlayerAim.cpp
	src/render/GameDevice.cpp
	src/render/GameProjection.cpp
	src/render/GameFrame.cpp
	src/render/EyeTextures.cpp
	src/render/HeadsetRenderer.cpp
	src/render/HandBodyShapes.cpp
	src/render/HeadsetFramePoses.cpp
	src/render/RingAutoSave.cpp
	src/render/PresentHook.cpp
	src/render/HudLayer.cpp
	src/render/CrosshairCache.cpp
	src/render/CrosshairLayer.cpp
	src/render/VignetteLayer.cpp
	src/render/LaserLayer.cpp
	src/render/ControllerModels.cpp
	src/render/TabletQuad.cpp
	src/render/MirrorGlassPass.cpp
	src/render/MirrorPhoto.cpp
	src/render/MirrorCameraPass.cpp
	src/render/ReachMarker.cpp
	src/render/TeleportArcLayer.cpp
	src/render/CullingHook.cpp
	src/render/LeafFacingHook.cpp
	src/render/DistantTreeShader.cpp
	src/render/WaterReflectionHook.cpp
	src/render/WaterReflectionStandIn.cpp
	src/render/ShadowShareHook.cpp
	src/render/WaterReflectionBlend.cpp
	src/render/WaterReprojection.cpp
	src/render/FirstPersonPass.cpp
	src/render/ShapeTurnHook.cpp
	src/render/BloomFilter.cpp
	src/render/InterfaceRenderHook.cpp
	src/render/LayoutProbe.cpp
	src/render/ResolutionHook.cpp
	src/render/CreateDeviceGuard.cpp
	src/render/CreateDeviceSlot.cpp
	src/render/ObngStereo.cpp
	src/render/DynamicResolution.cpp
	src/render/SceneRenderHook.cpp
	src/render/RelightClock.cpp
	src/render/ShapeRenderClock.cpp
	src/render/DrawnShapes.cpp
	src/render/RenderSampler.cpp
	src/render/SceneGraphProbe.cpp
	src/render/InteropBracket.cpp
	src/render/SubmitPolicy.cpp
	src/render/TestPattern.cpp
	src/vr/HeadOffset.cpp
	src/vr/HeadTracker.cpp
	src/vr/OpenVRBackend.cpp
	src/vr/OpenVRFramePoses.cpp
	src/vr/OpenVRHandPoses.cpp
	src/vr/OpenVRControllerKind.cpp
	src/vr/OpenVRGripComponent.cpp
	src/vr/OpenVRLibrary.cpp
	src/core/SelfCheckNotes.cpp
	src/vr/HandMode.cpp
	src/vr/HandSides.cpp
	src/vr/HandLags.cpp
	src/vr/Quaternion.cpp
)

target_include_directories(OBVR PRIVATE src)

# miniz: zlib's packing and unpacking in one C file (MIT, third_party/miniz) -
# the game's archive unpacked and the sky dome's atlas packed (src/stage).
# Without its archive, file and time parts; its own target so the DLL's
# warning level stays the DLL's.
add_library(obvr_miniz STATIC third_party/miniz/miniz.c)
target_include_directories(obvr_miniz PUBLIC third_party/miniz)
target_compile_definitions(obvr_miniz PUBLIC MINIZ_NO_ARCHIVE_APIS MINIZ_NO_STDIO MINIZ_NO_TIME)
if(MSVC)
	set_property(TARGET obvr_miniz PROPERTY
		MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
target_link_libraries(OBVR PRIVATE obvr_miniz)

# Arms the layout checks in GameTypes.h. They only hold for 32 bit, where the
# pointer size matches; natively built tests leave them out.
target_compile_definitions(OBVR PRIVATE OBVR_TARGET_32BIT)

# The version the log opens with, so a report's first line says which build
# it came from. Bump it here and nowhere else; the release archive takes it
# from the same place (tools/package-release.ps1).
target_compile_definitions(OBVR PRIVATE OBVR_VERSION_STRING="${PROJECT_VERSION}")

set_target_properties(OBVR PROPERTIES
	OUTPUT_NAME "OBVR"
	PREFIX ""
	SUFFIX ".dll"
)

if(MSVC)
	target_compile_options(OBVR PRIVATE /W4 /permissive-)
	# A linker map beside the DLL, so an address the hang watchdog names as
	# OBVR.dll+offset can be read back to a function. Costs nothing in the
	# DLL itself.
	target_link_options(OBVR PRIVATE "/MAP:$<TARGET_FILE_DIR:OBVR>/OBVR.map")
	# Without a static runtime the matching redistributable would have to sit
	# next to Oblivion; that is not something to ask of a mod user.
	set_property(TARGET OBVR PROPERTY
		MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	# winmm for OBVR's own wave files (PlaySoundA; the slap).
	target_link_libraries(OBVR PRIVATE winmm)
else()
	target_compile_options(OBVR PRIVATE -Wall -Wextra)
endif()

if(OBVR_NO_WINSDK)
	# Verification build on Linux without the Windows SDK. See
	# cmake/toolchain-linux-nosdk.cmake.
	target_compile_definitions(OBVR PRIVATE OBVR_NO_WINSDK)
	# Otherwise CMake would append --dependent-lib=msvcrt; that library does
	# not exist here, and linking happens with -nodefaultlib anyway.
	set_property(TARGET OBVR PROPERTY MSVC_RUNTIME_LIBRARY "")
	add_subdirectory(cmake/imports)
	target_link_libraries(OBVR PRIVATE obvr_win32_imports)
endif()

# openvr_mock.dll: a stand-in OpenVR runtime for the harness, with no SteamVR
# and no headset behind it (tools/mock-openvr, docs/hand-script-harness.md,
# "Without SteamVR"). OBVR loads it only when [Debug] OpenVRLibrary names it.
# Built beside OBVR.dll with the same compiler and headers, so its function
# tables are the ones OBVR calls; never part of a release. Left out of the
# build without the Windows SDK, which has no C runtime to link.
if(NOT OBVR_NO_WINSDK)
	add_library(openvr_mock SHARED tools/mock-openvr/MockOpenVR.cpp)
	target_include_directories(openvr_mock PRIVATE src tools/mock-openvr)
	set_target_properties(openvr_mock PROPERTIES
		OUTPUT_NAME "openvr_mock"
		PREFIX ""
		SUFFIX ".dll"
	)
	if(MSVC)
		target_compile_options(openvr_mock PRIVATE /W4 /permissive-)
		set_property(TARGET openvr_mock PROPERTY
			MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	else()
		target_compile_options(openvr_mock PRIVATE -Wall -Wextra)
	endif()
endif()
