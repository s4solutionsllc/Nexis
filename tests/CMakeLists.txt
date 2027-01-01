# Test sources are listed explicitly. When adding a test file, update this list.
#
# Each test file gets its own executable because QTEST_MAIN() generates main().
# Use the add_nexis_test() macro to register new tests.

macro(add_nexis_test)
  cmake_parse_arguments(ARG "" "NAME" "SOURCES;LIBS;INCLUDES" ${ARGN})
  add_executable(test-${ARG_NAME} ${ARG_SOURCES})
  target_link_libraries(test-${ARG_NAME} nexis-core Qt6::Test ${ARG_LIBS})
  target_compile_definitions(test-${ARG_NAME} PRIVATE
    PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
  )
  if(ARG_INCLUDES)
    target_include_directories(test-${ARG_NAME} PRIVATE ${ARG_INCLUDES})
  endif()
  add_test(NAME ${ARG_NAME} COMMAND test-${ARG_NAME})
endmacro()

set(GUI_SHARED_DIR "${CMAKE_SOURCE_DIR}/shared/nexis")

# ── Utility tests ──────────────────────────────────────────────────────────────
add_nexis_test(NAME FormatUtilTests   SOURCES utils/test_format_util.cpp)
add_nexis_test(NAME MenuBarFormatUtilTests SOURCES utils/test_menu_bar_format_util.cpp)
add_nexis_test(NAME ProcessCpuUtilTests SOURCES utils/test_process_cpu_util.cpp)
add_nexis_test(NAME ProcessTreeUtilTests SOURCES utils/test_process_tree_util.cpp)
add_nexis_test(NAME HealthScoreInputsTests SOURCES utils/test_health_score_inputs.cpp)
add_nexis_test(NAME MiniMonitorFormatUtilTests SOURCES utils/test_mini_monitor_format_util.cpp)
add_nexis_test(NAME SustainedThresholdTrackerTests SOURCES utils/test_sustained_threshold_tracker.cpp)
add_nexis_test(NAME PersistenceWatchTests SOURCES utils/test_persistence_watch.cpp)
add_nexis_test(NAME FileUtilTests     SOURCES utils/test_file_util.cpp)
# Documentation screenshot manifest (nexis --capture-docs): parser,
# validation, frame painter, and that the bundled manifest covers every
# screenshot the README, website guide and AppStream metainfo reference.
add_nexis_test(NAME DocCaptureManifestTests
  SOURCES
    utils/test_doc_capture_manifest.cpp
    "${GUI_SHARED_DIR}/Common/doc_capture_manifest.cpp"
    "${GUI_SHARED_DIR}/Common/doc_capture_frame.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    Qt6::Gui
)
add_nexis_test(NAME CommandUtilTests       SOURCES utils/test_command_util.cpp)
add_nexis_test(NAME CommandUtilAsyncTests  SOURCES utils/test_command_util_async.cpp LIBS Qt6::Concurrent)
add_nexis_test(NAME HeadlessUtilTests SOURCES utils/test_headless_util.cpp)
add_nexis_test(NAME DisplayServerUtilTests SOURCES utils/test_display_server_util.cpp)
add_nexis_test(NAME MacOsVersionUtilTests SOURCES utils/test_mac_os_version_util.cpp)
add_nexis_test(NAME SandboxedPathResolverTests SOURCES utils/test_sandboxed_path_resolver.cpp)
add_nexis_test(NAME BrowserProfileLocatorTests SOURCES utils/test_browser_profile_locator.cpp)

# ── Core library tests ─────────────────────────────────────────────────────────
add_nexis_test(NAME DiskHealthTests   SOURCES core/test_disk_health_info.cpp)
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME DiskHealthSmartctlTests
    SOURCES core/test_disk_health_smartctl.cpp
    INCLUDES "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info")
  add_nexis_test(NAME SmartUnlockElevationTests
    SOURCES core/test_smart_unlock_elevation.cpp
    LIBS nexis-gui)
  add_nexis_test(NAME UDisks2ReaderTests
    SOURCES core/test_udisks2_reader.cpp
    INCLUDES "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info")
endif()
add_nexis_test(NAME MemoryInfoTests   SOURCES core/test_memory_info.cpp)
add_nexis_test(NAME CpuInfoTests      SOURCES core/test_cpu_info.cpp)
add_nexis_test(NAME GpuInfoTests      SOURCES core/test_gpu_info.cpp)
add_nexis_test(NAME UpdateInfoTests
  SOURCES
    core/test_update_info.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info/update_info.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info"
)
add_nexis_test(NAME AptSourceTests    SOURCES core/test_apt_source_tool.cpp)
# SSO-3470 (WI-05.b): exercises the real sudoExecWithStatus write paths in
# AptSourceToolLinux::changeSource (tee/rm) against a temp file, under the
# NEXIS_SUDO_BYPASS=1 seam. Includes apt_source_tool_linux.h directly, so
# gate to Linux like BatteryChargeThresholdTests below.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME AptSourceToolExecSeamTests SOURCES core/test_apt_source_tool_exec_seam.cpp)
endif()
add_nexis_test(NAME RepoKnowledgeBaseTests SOURCES core/test_repo_knowledge_base.cpp)
# SSO-27099: local AI model store finder (Ollama, Hugging Face, LM Studio,
# llama.cpp) over fixture stores: shared-blob sizing, removal route, audit log.
add_nexis_test(NAME AiModelStoreToolTests SOURCES core/test_ai_model_store_tool.cpp)
add_nexis_test(NAME CleanerMLParserTests SOURCES core/test_cleanerml_parser.cpp)
add_nexis_test(NAME CleanerMLPlatformTests SOURCES core/test_cleanerml_platform.cpp)
add_nexis_test(NAME RepoHealthCheckerTests SOURCES core/test_repo_health_checker.cpp LIBS Qt6::Network)
add_nexis_test(NAME RepoRepairEngineTests SOURCES core/test_repo_repair_engine.cpp LIBS Qt6::Network)
add_nexis_test(NAME FanInfoTests      SOURCES core/test_fan_info.cpp)
add_nexis_test(NAME ThermalInfoTests  SOURCES core/test_thermal_info.cpp)
add_nexis_test(NAME SensorPolicyTests  SOURCES core/test_sensor_policy.cpp)
add_nexis_test(NAME BatteryInfoTests  SOURCES core/test_battery_info.cpp)
add_nexis_test(NAME DiskInfoTests     SOURCES core/test_disk_info.cpp)
# SSO-26717 (B1): shared guard used by Resources' disk-I/O and network rate
# charts so a backwards-stepping counter can't wrap to ~16 EiB.
add_nexis_test(NAME RateCounterUtilTests SOURCES core/test_rate_counter_util.cpp)

# SSO-10930 / GH#220: persistent resource-history SQLite store. Lives in
# nexis-core (not nexis-gui) so it's unit-testable without the GUI.
add_nexis_test(NAME ResourceHistoryStoreTests SOURCES core/test_resource_history_store.cpp LIBS Qt6::Sql)

# SSO-23857: Tweaks pane backend. Pure argv-build/parse/catalog logic —
# no macOS APIs touched, so these build and run on every platform, unlike
# the widget itself which only ever gets instantiated on macOS.
add_nexis_test(NAME MacDefaultsToolTests   SOURCES core/test_mac_defaults_tool.cpp)
add_nexis_test(NAME MacTweaksCatalogTests  SOURCES core/test_mac_tweaks_catalog.cpp)

# FW-15 (SSO-3743): battery charge-threshold control is Linux-only — the
# header/source live under linux/nexis-core and are compiled into nexis-core
# only on Linux (see CMakeLists.txt CORE_PLAT_SRCS). The test links nexis-core
# and includes Info/battery_charge_threshold.h, so registering it on macOS
# breaks the build (header not found). Gate it to Linux like NetworkInfoTests.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME BatteryChargeThresholdTests
    SOURCES core/test_battery_charge_threshold.cpp)
endif()

# SSO-15374: NvmlProcessSampler/NvmlBackend live under linux/nexis-core and
# are compiled into nexis-core only on Linux (see CMakeLists.txt
# CORE_PLAT_SRCS). Gate to Linux like BatteryChargeThresholdTests above.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME NvmlProcessSamplerTests
    SOURCES core/test_nvml_process_sampler.cpp)
endif()
# SSO-15378: RAPL/powercap package power reader is Linux-only (see
# CMakeLists.txt CORE_PLAT_SRCS) — gate like BatteryChargeThresholdTests.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME RaplPowerInfoTests
    SOURCES core/test_rapl_power_info.cpp)
endif()
# SSO-26717 (B3): systemd-oomd / cgroup v2 provider (OomdInfoLinux) is
# Linux-only (see CMakeLists.txt CORE_PLAT_SRCS) — gate like
# BatteryChargeThresholdTests above. Locks down that update() runs its
# systemctl/journalctl query off the calling thread.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME OomdInfoLinuxTests
    SOURCES core/test_oomd_info_linux.cpp
    LIBS Qt6::Concurrent)
endif()
# SSO-15378: CpuCoreListModel is the virtualized backing store for the
# per-core detail view (cross-platform, pure QAbstractListModel logic — no
# AppManager/SignalMapper dependency, unlike the widgets that render it).
add_nexis_test(NAME CpuCoreListModelTests
  SOURCES
    core/test_cpu_core_list_model.cpp
    "${GUI_SHARED_DIR}/Pages/Helpers/cpu_core_list_model.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Helpers"
)
add_nexis_test(NAME PowerProfileTests SOURCES core/test_power_profile_info.cpp)
# SSO-15386 / SSO-15373: centralized deny-list shared by the uninstaller and
# the orphan-leftover scanner. Lives in shared/nexis-core so it builds and
# runs on both platforms; platform-specific deny-list cases are #ifdef-gated
# inside the test file itself.
add_nexis_test(NAME LifecycleDenyListTests SOURCES core/test_lifecycle_deny_list.cpp)
# SSO-27098: stale developer-project artifact scanner (age from real project
# activity, in-use / git-operation skips, $HOME refusal, Trash-only deletes).
add_nexis_test(NAME DevArtifactScannerTests SOURCES core/test_dev_artifact_scanner.cpp)
# SSO-15566 / SSO-15373 CISO §4: pure decision logic for the running-process
# warn/quit gate ahead of trashApps() — platform-neutral, runs everywhere.
add_nexis_test(NAME RunningAppGateTests SOURCES core/test_running_app_gate.cpp)
# SSO-15386 / SSO-15373: append-only audit trail for lifecycle-manager
# deletions (uninstaller + orphan-leftover scanner). Lives in
# shared/nexis-core so it builds and runs on both platforms.
add_nexis_test(NAME LifecycleAuditLogTests SOURCES core/test_lifecycle_audit_log.cpp)
# SSO-27100: git worktree scan/remove against real fixture repos (needs git on
# PATH; skips otherwise). Unix-only: uses utime().
if(UNIX)
  add_nexis_test(NAME GitWorktreeToolTests SOURCES core/test_git_worktree_tool.cpp)
endif()
add_nexis_test(NAME PackageToolTests  SOURCES core/test_package_tool.cpp)
# SSO-3470 (WI-05.b): exercises the real (non-overridden) PackageTool
# runCommand/runSudoCommand seam against the migrated execWithStatus contract.
# Includes package_tool_linux.h directly, so gate to Linux like
# BatteryChargeThresholdTests above.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME PackageToolExecSeamTests SOURCES core/test_package_tool_exec_seam.cpp)
endif()
add_nexis_test(NAME DockerToolTests   SOURCES core/test_docker_tool.cpp)
# SSO-3383 / WI-21 / audit M2: off-thread updateProcesses() + publish pair.
add_nexis_test(NAME ProcessInfoTests  SOURCES core/test_process_info.cpp LIBS Qt6::Concurrent)

# SSO-3366: PackageToolMacOS::trashApps injection guard. PackageToolMacOS is
# only built into nexis-core on Darwin, so the test is registered only there.
if(APPLE)
  add_nexis_test(NAME PackageToolMacOSTests
    SOURCES core/test_package_tool_macos.cpp)

  # SSO-25782: ServiceToolMacOS launchctl parsing, plist discovery and
  # domain-aware command construction (no launchctl is executed).
  add_nexis_test(NAME ServiceToolMacOSTests
    SOURCES core/test_service_tool_macos.cpp
    INCLUDES "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools")

  # SSO-15390: pure Sparkle appcast XML parser — compiled cross-platform
  # because the parser has no macOS-only dependencies.
  add_nexis_test(NAME SparkleAppcastTests
    SOURCES
      core/test_sparkle_appcast.cpp
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_appcast_parser.cpp"
    INCLUDES
      "${CMAKE_SOURCE_DIR}/macos/nexis-core"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info"
  )

  # SSO-15431: known-answer tests (RFC 8032 §7.1) for SparkleSignatureVerifier
  # — compiled with the vendored verify-only ed25519 subset. macOS-only
  # because the verifier itself is only built into nexis-core on Darwin.
  add_nexis_test(NAME SparkleSignatureVerifierTests
    SOURCES
      core/test_sparkle_signature_verifier.cpp
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_signature_verifier.cpp"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/verify.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/sha512.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/ge.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/sc.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/fe.c"
    INCLUDES
      "${CMAKE_SOURCE_DIR}/macos/nexis-core"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519"
  )

  # SSO-17776 AC4 hard gate: SparkleUpdateInstaller::verifyAndInstall() is
  # the real call site wiring SparkleSignatureVerifier into an install
  # decision — this proves fail-closed AT THAT LAYER (spy launcher/revealer
  # invoked zero times for every non-Valid Result), not just inside the
  # verifier itself. Also covers the §8 format-scope gate (AC7), the
  # floor-version store (AC5), and https-only rejection (AC2). macOS-only
  # because the installer and its dependents are only built into nexis-core
  # on Darwin (see CORE_PLAT_SRCS above).
  add_nexis_test(NAME SparkleUpdateInstallerTests
    SOURCES
      core/test_sparkle_update_installer.cpp
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_signature_verifier.cpp"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_update_installer.cpp"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_embedded_version.cpp"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_update_floor_store.cpp"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/sparkle_update_downloader.cpp"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/verify.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/sha512.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/ge.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/sc.c"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519/fe.c"
    INCLUDES
      "${CMAKE_SOURCE_DIR}/macos/nexis-core"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/vendor/ed25519"
    LIBS
      Qt6::Network
  )

  # SSO-15384 / CISO §2: deny-list unit tests — run on macOS and also on any
  # platform where the shared deny-list is compiled in (it is platform-agnostic
  # code even though it lives in a macOS-gated CMake block here).
  add_nexis_test(NAME AppUninstallDenyListTests
    SOURCES
      core/test_app_uninstall_deny_list.cpp
    INCLUDES
      "${CMAKE_SOURCE_DIR}/shared/nexis-core"
      "${CMAKE_SOURCE_DIR}/shared/nexis-core/Tools"
  )

  # SSO-15387 / FW-18 (SSO-3746): leftover artifact scanner — bundle-id
  # matching + expanded fixture suite (product-name boundary, vendor dirs,
  # LaunchDaemons privilege boundary, true-negative set, precision/recall
  # harness).  QSKIP'd off-macOS.
  add_nexis_test(NAME AppLeftoversMacOSTests
    SOURCES
      core/test_app_leftovers_macos.cpp
    INCLUDES
      "${CMAKE_SOURCE_DIR}/macos/nexis-core"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Utils"
  )

  # GH#532 / SSO-26631: same QDir::System omission as the Linux scanner
  # (system_info.cpp is duplicated per-platform) — see BrokenSymlinksLinuxTests.
  add_nexis_test(NAME BrokenSymlinksMacOSTests
    SOURCES core/test_broken_symlinks_macos.cpp)

  # SSO-15386 T3 (SSO-15373 §5): multi-signal orphan-leftover scanner.
  # QSKIP'd off-macOS. Gate for SSO-15386 T3 merge acceptance.
  add_nexis_test(NAME OrphanLeftoverScannerMacOSTests
    SOURCES
      core/test_orphan_leftover_scanner_macos.cpp
    INCLUDES
      "${CMAKE_SOURCE_DIR}/macos/nexis-core"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Utils"
  )

  # SSO-15567: incremental (async) crumbs scan — proves scanCrumbsUnderHome()
  # streams each match via itemFoundCb in discovery order, that cancellation
  # actually stops the walk early, and that the final result (set, sizes,
  # sort-by-size-desc order) is unaffected by streaming. QSKIP'd off-macOS.
  add_nexis_test(NAME CrumbsScannerMacOSTests
    SOURCES
      core/test_crumbs_scanner_macos.cpp
    INCLUDES
      "${CMAKE_SOURCE_DIR}/macos/nexis-core"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools"
      "${CMAKE_SOURCE_DIR}/macos/nexis-core/Utils"
  )

  # SSO-3385 (WI-23): proves the AppleSMC connection is opened exactly once
  # across the process even under concurrent callers. The test seam free
  # functions are defined in macos/nexis-core/Info/thermal_info.cpp and
  # only exist on macOS.
  add_nexis_test(NAME ThermalInfoMacOSTests
    SOURCES core/test_thermal_info_macos.cpp)
endif()

# FR-127: pure parser for /proc/<pid>/*. Compiled directly here so the test
# runs on any platform, even though the parser is only wired into the real
# nexis-core build on Linux.
add_nexis_test(NAME ProcInfoParserTests
  SOURCES
    core/test_proc_info_parser.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info/proc_info_parser.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info"
)

# FW-11 (SSO-3739): pure parsers for systemd-oomd + cgroup v2 inputs.
# Compiled directly so the test runs cross-platform even though the producer
# (OomdInfoLinux) is only wired into the real nexis-core build on Linux.
add_nexis_test(NAME OomdInfoParserTests
  SOURCES
    core/test_oomd_info_parser.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info/oomd_info_parser.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info"
    "${CMAKE_SOURCE_DIR}/shared/nexis-core/Info"
)

# SSO-26721: pure parser for /proc/pressure/{cpu,memory,io} — PsiInfo now
# covers all three, not just cpu. Compiled directly so the test runs
# cross-platform even though PsiInfo is only wired into the real
# nexis-core build on Linux.
add_nexis_test(NAME PsiInfoTests
  SOURCES
    core/test_psi_info.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info/psi_info.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info"
)

# SSO-15379: persistent `nethogs -t` streamer for per-process network I/O.
# Compiled directly so the parser test runs cross-platform even though
# nethogs_streamer.cpp is only wired into the real nexis-core build on
# Linux — mirrors the MacosParserTests / NettopStreamer pattern.
add_nexis_test(NAME NethogsStreamerTests
  SOURCES
    core/test_nethogs_streamer.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info/nethogs_streamer.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info"
)

# WI-33: macOS live-tool parsers (nettop CSV, diskutil plist, sysctl
# kern.boottime). Compiled directly here so the tests run on any platform
# even though the parsers are only wired into the real nexis-core build
# on macOS.
add_nexis_test(NAME MacosParserTests
  SOURCES
    core/test_macos_parsers.cpp
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/nettop_streamer.cpp"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/macos_plist_parser.cpp"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/boot_analysis_info.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/macos/nexis-core"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info"
)

# SSO-3738 / FW-10: sfltool dumpbtm parser. Compiled directly here per FR-127
# so the tests run on any platform even though `sfltool` itself is macOS-only.
add_nexis_test(NAME BtmParserTests
  SOURCES
    core/test_btm_parser.cpp
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info/btm_parser.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/macos/nexis-core"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Info"
)

# WI-33: PackageTool uninstall command-construction tests. Subclasses the
# Linux + macOS package tools and overrides the runSudoCommand/runCommand
# seam on the PackageTool base. Compiles both platform sources directly so
# we get coverage on any host — only the live commands themselves are
# platform-specific.
set(PACKAGE_TOOL_UNINSTALL_TEST_SRCS
  core/test_package_tool_uninstall.cpp
  "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/package_tool.cpp"
  "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/leftover_scanner_linux.cpp"
  "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools/package_tool.cpp"
  "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools/uninstall_audit_log.cpp"
  "${CMAKE_SOURCE_DIR}/macos/nexis-core/Utils/plist_util.cpp"
)
if(APPLE)
  # SSO-15566: PackageToolMacOS::quitApp() calls into the Objective-C++
  # NSRunningApplication bridge under Q_OS_MAC — only reachable (and only
  # needs linking) when this test target is actually built on Darwin. On
  # Linux, Q_OS_MAC is undefined so quitApp() never references the symbol.
  list(APPEND PACKAGE_TOOL_UNINSTALL_TEST_SRCS
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools/app_quit_helper.mm")
endif()
add_nexis_test(NAME PackageToolUninstallTests
  SOURCES ${PACKAGE_TOOL_UNINSTALL_TEST_SRCS}
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Tools"
    "${CMAKE_SOURCE_DIR}/macos/nexis-core/Utils"
)

# FW-07 (SSO-3735): apt-3.1 transaction history + why parsers + the
# PackageToolLinux argv-construction seam for history-list / -info / -undo
# / -rollback and why / why-not. Compiles the Linux platform source directly
# so the test is platform-agnostic — only the live commands run on Linux.
add_nexis_test(NAME AptHistoryTests
  SOURCES
    core/test_apt_history.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/package_tool.cpp"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/leftover_scanner_linux.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools"
)

# SSO-15387: Linux leftover-scan heuristics fixture suite — XDG
# config/cache/data + autostart .desktop patterns across dpkg/rpm/Flatpak/Snap
# package types.  True-negative and precision/recall harness.  Platform-neutral
# (all paths synthetic); gate for SSO-15385 merge acceptance.
#
# SSO-15430 added a Linux-only PackageToolLinux::trashLeftovers() deny-list
# case (QSKIP'd off-Linux), hence the linux/nexis-core include dirs below.
add_nexis_test(NAME AppLeftoversLinuxTests
  SOURCES core/test_app_leftovers_linux.cpp
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools"
)

# SSO-15385: exercises the REAL LeftoverScannerLinux::scanLeftovers() (not a
# duplicated contract stub) against the SSO-15387 fixture scenarios, so a
# regression in the matching heuristic is caught even if the contract test
# above still passes. Compiles the platform source directly so it runs on any
# host, mirroring AptHistoryTests / PackageToolUninstallTests above.
add_nexis_test(NAME LeftoverScannerLinuxRealTests
  SOURCES
    core/test_leftover_scanner_linux_real.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/leftover_scanner_linux.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools"
)

# SSO-27151: uninstaller shared-data guard — SharedDataGuard::classify() for
# bundle ids and package names, plus the real Linux leftover scanner against a
# synthetic sibling-app fixture. Platform-neutral.
add_nexis_test(NAME SharedDataGuardTests
  SOURCES
    core/test_shared_data_guard.cpp
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/leftover_scanner_linux.cpp"
  INCLUDES
    "${CMAKE_SOURCE_DIR}/linux/nexis-core"
    "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools"
)

# SSO-15387: orphan-scan heuristics fixture suite — leftovers with no
# corresponding installed package (Linux XDG + macOS Library).  Covers true
# orphans, near-miss shared-vendor dirs, and precision/recall harness.
# Platform-neutral.  Gate for SSO-15386 merge acceptance.
add_nexis_test(NAME OrphanScanFixtureTests
  SOURCES core/test_orphan_scan_fixtures.cpp)

# SSO-15428 (SSO-15373 §5): multi-signal orphan-leftover scanner — Linux.
# Tests PackageToolLinux::findOrphanLeftovers() via a testable subclass that
# injects a synthetic installed-name set and scans a QTemporaryDir.
# QSKIP'd off-Linux. Gate for SSO-15428 merge acceptance.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME OrphanLeftoverScannerLinuxTests
    SOURCES
      core/test_orphan_leftover_scanner_linux.cpp
      "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/package_tool.cpp"
      "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools/leftover_scanner_linux.cpp"
    INCLUDES
      "${CMAKE_SOURCE_DIR}/linux/nexis-core"
      "${CMAKE_SOURCE_DIR}/linux/nexis-core/Tools"
  )
endif()

# GH#532 / SSO-26631: SystemInfoLinux::getBrokenSymlinks() always returned
# empty because QDirIterator needs QDir::System to enumerate dangling
# symlinks. Exercises the real nexis-core implementation (fix + exclusion
# list for Flatpak/icons/Trash/known intentional locks) against a fake
# $HOME. Gated to Linux since SystemInfoLinux is only compiled there.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME BrokenSymlinksLinuxTests
    SOURCES core/test_broken_symlinks_linux.cpp)
endif()

# SSO-351: pure parser for /proc/net/route — compiled directly so the test
# runs on any platform.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME NetworkInfoTests
    SOURCES
      core/test_network_info.cpp
      "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info/network_info.cpp"
    INCLUDES
      "${CMAKE_SOURCE_DIR}/linux/nexis-core/Info"
    LIBS
      Qt6::Network
  )
endif()

# NetworkDiagWidget lives in the GUI target; compile its source + deps directly.
add_nexis_test(NAME NetworkDiagTests
  SOURCES
    core/test_network_diag.cpp
    "${GUI_SHARED_DIR}/Pages/Helpers/network_diag_widget.cpp"
    "${GUI_SHARED_DIR}/Managers/app_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/info_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
    "${GUI_SHARED_DIR}/signal_mapper.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Helpers"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Widgets Qt6::Network
)

# OpenPortsWidget lives in the GUI target; compile its source + deps directly.
add_nexis_test(NAME OpenPortsTests
  SOURCES
    core/test_open_ports.cpp
    "${GUI_SHARED_DIR}/Pages/Helpers/open_ports_widget.cpp"
    "${GUI_SHARED_DIR}/Managers/app_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/info_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
    "${GUI_SHARED_DIR}/signal_mapper.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Helpers"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Widgets Qt6::Network
)

# FirewallWidget lives in the GUI target; compile its source + deps directly.
add_nexis_test(NAME FirewallTests
  SOURCES
    core/test_firewall.cpp
    "${GUI_SHARED_DIR}/Pages/Helpers/firewall_widget.cpp"
    "${GUI_SHARED_DIR}/Managers/app_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/info_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
    "${GUI_SHARED_DIR}/signal_mapper.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Helpers"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Widgets Qt6::Network
)

# GH#490: SwappinessWidget is Linux-only (constructed only under
# Q_OS_LINUX in helpers_page.cpp) -- gate like BatteryChargeThresholdTests.
# Lives in the GUI target; compile its source + deps directly like
# FirewallTests above.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME SwappinessWidgetTests
    SOURCES
      core/test_swappiness_widget.cpp
      "${GUI_SHARED_DIR}/Pages/Helpers/swappiness_widget.cpp"
      "${GUI_SHARED_DIR}/Managers/app_manager.cpp"
      "${GUI_SHARED_DIR}/Managers/info_manager.cpp"
      "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
      "${GUI_SHARED_DIR}/signal_mapper.cpp"
    INCLUDES
      "${GUI_SHARED_DIR}"
      "${GUI_SHARED_DIR}/Pages/Helpers"
      "${GUI_SHARED_DIR}/Managers"
    LIBS
      Qt6::Widgets Qt6::Network
  )
endif()

# SSO-23866: CacheRebuildWidget's command-construction and macOS-version
# gating logic — pure/static, no live rebuild needed. Lives in the GUI
# target; compile its source + deps directly like NetworkDiagTests/
# OpenPortsTests/FirewallTests above.
add_nexis_test(NAME CacheRebuildWidgetTests
  SOURCES
    core/test_cache_rebuild_widget.cpp
    "${GUI_SHARED_DIR}/Pages/Helpers/cache_rebuild_widget.cpp"
    "${GUI_SHARED_DIR}/Managers/app_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/info_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
    "${GUI_SHARED_DIR}/signal_mapper.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Helpers"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Widgets Qt6::Network
)

# SSO-27147: pre-clean snapshot backend detection (Timeshift / snapper / btrfs)
# is pure — compile SnapshotService directly, no live tools needed.
add_nexis_test(NAME SnapshotServiceTests
  SOURCES
    core/test_snapshot_service.cpp
    "${GUI_SHARED_DIR}/Services/snapshot_service.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
)

# SSO-23867: SnapshotManagerWidget's tmutil listlocalsnapshots parsing —
# pure/static, no live filesystem needed. Lives in the GUI target; compile
# its source + deps directly like FirewallTests above.
add_nexis_test(NAME SnapshotManagerWidgetTests
  SOURCES
    core/test_snapshot_manager_widget.cpp
    "${GUI_SHARED_DIR}/Pages/Helpers/snapshot_manager_widget.cpp"
    "${GUI_SHARED_DIR}/Managers/app_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/info_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
    "${GUI_SHARED_DIR}/signal_mapper.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Helpers"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Widgets Qt6::Network
)

# ── Service tests ─────────────────────────────────────────────────────────────
# HostService lives in the GUI target; compile its source directly.
add_nexis_test(NAME HostServiceTests
  SOURCES
    core/test_host_service.cpp
    "${GUI_SHARED_DIR}/Services/host_service.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
  LIBS
    Qt6::Network
)

# SSO-29427: Hosts Save = one elevated call (backup + write), counted through
# CommandUtil::setSudoInterceptor on the real HostService.
add_nexis_test(NAME SingleElevationHostsTests
  SOURCES
    core/test_single_elevation_hosts.cpp
    "${GUI_SHARED_DIR}/Services/host_service.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
  LIBS
    Qt6::Network
)

# SSO-29427: CPU Tuning Apply / launch restore = one elevated call. CpuTuning
# is part of the (Linux) nexis-core library.
if(UNIX AND NOT APPLE)
  add_nexis_test(NAME SingleElevationCpuTuningTests
    SOURCES core/test_single_elevation_cpu_tuning.cpp
  )
endif()

# ── Manager tests ──────────────────────────────────────────────────────────────
# ScheduleManager lives in the GUI target; we compile its sources directly
# along with SettingManager (its only dependency beyond nexis-core).
# SSO-3390 / WI-28: platform-neutral RepositoryTool contract — exercises
# AptSourceToolLinux on Linux and HomebrewToolMacOS on macOS via the same
# interface, with backend availability checks for hosts where neither is
# installed.
add_nexis_test(NAME RepositoryToolTests
  SOURCES managers/test_repository_tool.cpp)

# SSO-3731 (FW-04, MX1): MacOsXattrUtil::stripQuarantine() — strips the
# com.apple.quarantine xattr from a plist before `launchctl load` on
# macOS 27. The helper is linked from nexis-core; the test body QSKIPs
# off-macOS because the xattr surface is platform-specific.
add_nexis_test(NAME MacOsXattrUtilTests
  SOURCES managers/test_macos_xattr_util.cpp)

add_nexis_test(NAME ScheduleTests
  SOURCES
    managers/test_schedule_manager.cpp
    "${GUI_SHARED_DIR}/Managers/schedule_manager.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
)

# SettingManager — start-page id migration (SSO-3388). Pure unit test: we
# only need SettingManager itself; QStandardPaths is redirected to a temp
# dir via setTestModeEnabled() in initTestCase.
add_nexis_test(NAME SidebarSectionStateTests
  SOURCES
    managers/test_sidebar_section_state.cpp
  INCLUDES
    "${GUI_SHARED_DIR}/Managers"
)

add_nexis_test(NAME SettingManagerTests
  SOURCES
    managers/test_setting_manager.cpp
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
)

# SSO-15396: Stacer settings importer — parses a real Stacer INI fixture and
# verifies key mapping, no-equivalent reporting, and apply().
add_nexis_test(NAME StacerImporterTests
  SOURCES
    managers/test_stacer_importer.cpp
    "${GUI_SHARED_DIR}/Utils/stacer_importer.cpp"
    "${GUI_SHARED_DIR}/Managers/setting_manager.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
)

# GH#191: pure dashboard layout helper — grid constants, tier mapping, and
# v1->v2 layout migration. Compiled directly so it runs cross-platform without
# pulling in nexis-gui (DashboardPage builds its whole widget tree in init()).
add_nexis_test(NAME DashboardLayoutUtilTests
  SOURCES
    managers/test_dashboard_layout_util.cpp
    "${GUI_SHARED_DIR}/Pages/Dashboard/dashboard_layout_util.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Dashboard"
)

# GH#191 follow-up: pure Drive tile sub-header/health text helper.
add_nexis_test(NAME DriveTileFormatTests
  SOURCES
    managers/test_drive_tile_format.cpp
    "${GUI_SHARED_DIR}/Pages/Dashboard/drive_tile_format.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Dashboard"
)

# GH#214: fit-to-width sizing for the value centered in gauge/hybrid/ring/donut
# tiles. Needs Qt6::Gui for QFontMetrics (QTEST_MAIN spins up QGuiApplication).
add_nexis_test(NAME TileValueFitTests
  SOURCES
    managers/test_tile_value_fit.cpp
    "${GUI_SHARED_DIR}/Pages/Dashboard/tile_value_fit.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Dashboard"
  LIBS Qt6::Gui
)

# SSO-3391 / WI-29: pin GnomeSettingsToolMacOS down as a hard no-op stub so
# it can never write into Apple preference domains. Linux compiles the same
# test source but skips the platform-specific assertions.
add_nexis_test(NAME GnomeSettingsToolTests
  SOURCES managers/test_gnome_settings_tool.cpp)

# CleanerService exclusion logic — links against nexis-gui because
# CleanerService::scan()/clean() reference InfoManager and ToolManager.
# Tests only exercise isExcluded(), load/save/add/removeExclusion().
add_nexis_test(NAME CleanerExclusionTests
  SOURCES
    managers/test_cleaner_exclusions.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# FW-14 (SSO-3742): HealthReportManager — on-demand Markdown export and
# schedule CRUD. Links against nexis-gui for InfoManager, CleanerService,
# ScheduleManager, and SettingManager (same pattern as CleanerExclusionTests).
add_nexis_test(NAME HealthReportTests
  SOURCES
    managers/test_health_report.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-27153: ProcessesPage tree mode — drives the page's processesUpdated
# slot with synthetic snapshots and checks the resulting model/view layout.
add_nexis_test(NAME ProcessesPageTreeTests
  SOURCES
    managers/test_processes_page_tree.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-29038: every health-score surface feeds HealthScoreCalculator through
# apply*(); replay one snapshot in each surface's update order and compare.
add_nexis_test(NAME HealthScoreParityTests
  SOURCES
    managers/test_health_score_parity.cpp
    "${GUI_SHARED_DIR}/Pages/Dashboard/health_score_calculator.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Dashboard"
)

# GH#493 (SSO-25711): HealthScoreTile is the only MetricTileBase subclass
# with setQuickAction() implemented in C++ rather than exercised by a
# screenshot test. Links against nexis-gui for AppManager/SignalMapper
# (same pattern as CleanerExclusionTests/HealthReportTests above).
add_nexis_test(NAME HealthScoreTileTests
  SOURCES
    managers/test_health_score_tile.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Dashboard"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-23896: pure tray-menu grouping helper — derives the tray's MONITOR
# (flat) / MANAGE / SYSTEM (submenus) structure from the same SidebarSection
# model the sidebar itself uses, so the two surfaces cannot drift. Compiled
# directly (like DashboardLayoutUtilTests) so it runs without pulling in
# nexis-gui; needs Qt6::Widgets for QPushButton.
add_nexis_test(NAME TrayMenuModelTests
  SOURCES
    managers/test_tray_menu_model.cpp
    "${GUI_SHARED_DIR}/Managers/tray_menu_model.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Widgets
)

# SSO-3389 / WI-27: InfoManager facade wiring for BootAnalysisInfo +
# StartupInfo. Links against nexis-gui because InfoManager and the providers
# it owns are compiled into the GUI target.
add_nexis_test(NAME InfoManagerWiringTests
  SOURCES
    managers/test_info_manager_wiring.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# WI-08 / audit H9: CleanerService destructive paths (cleanFiles, cleanTrash,
# elevated branch via virtual seam). Pinned to nexis-gui like the exclusion
# tests because the implementation lives in the GUI library.
add_nexis_test(NAME CleanerServiceTests
  SOURCES
    managers/test_cleaner_service.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-3732 / FW-05: CleanerService macOS 27 cross-team container access-denial
# surface — pinned to nexis-gui for the same reason as CleanerServiceTests.
# The implementation lives in the GUI library (not nexis-core) so the test
# links against it; the Q_OS_MACOS gate inside the source file controls
# whether the real assertions run or a single QSKIP placeholder reports the
# platform mismatch on non-macOS hosts.
add_nexis_test(NAME CleanerAccessNeededTests
  SOURCES
    managers/test_cleaner_access_needed.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-27096: safety-regression checks over the bundled cleaning profiles (no
# `safe` profile may touch settings/keys/history/databases/toolchains/offline
# data; none may touch the deny-list; docs/WHAT_NEXIS_TOUCHES.md is current).
# Pure Python over the JSON, so it needs no Qt build and also runs in the
# toolchain-free docs-hygiene workflow.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME CleaningProfileSafety
    COMMAND ${Python3_EXECUTABLE} -m unittest discover -s "${CMAKE_SOURCE_DIR}/tests/policy")
endif()

# FW-12: data-driven cleaning profiles. Loader and glob expansion are
# pure (no InfoManager/ToolManager touch), but the service lives in the
# GUI library alongside CleanerService, so we link nexis-gui here too.
add_nexis_test(NAME CleaningProfilesTests
  SOURCES
    managers/test_cleaning_profiles.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-27150: settings export/import bundle — versioning, validation report,
# round trip. Lives in the GUI library (reads CleaningProfilesService).
add_nexis_test(NAME SettingsBundleTests
  SOURCES
    managers/test_settings_bundle.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-3380 / WI-18: DataRefreshService::isCpuPayloadEmittable() guards
# the cpuUpdated emit against an empty producer payload. Links against
# nexis-gui because the predicate lives in the GUI-side service.
add_nexis_test(NAME DataRefreshServiceTests
  SOURCES
    managers/test_data_refresh_service.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-10930 / GH#220: ResourceHistoryService's avg/max/NULL-tolerance
# aggregation math, exercised as pure static functions (no timer, no real
# DataRefreshService subscription). Links against nexis-gui because the
# service lives in the GUI library; needs Qt6::Sql transitively for
# ResourceHistoryStore (nexis-core already links it, but link explicitly
# here too, matching CleanerActionInterpreterTests/BrowserSqliteCleanerTests).
add_nexis_test(NAME ResourceHistoryServiceTests
  SOURCES
    managers/test_resource_history_service.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Sql
)

# SSO-26718: RollingSeries — the Resources page's shared ring-buffer chart
# feed (capacity/wrap, windowed Y max shrinking after a spike ages out,
# reset()). Links against nexis-gui for Qt6::Charts (QSplineSeries/QXYSeries)
# which nexis-gui already links publicly.
add_nexis_test(NAME RollingSeriesTests
  SOURCES
    managers/test_rolling_series.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Resources"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-26720 (B13): ResourceHistoryPanel::availableRangeSecsForRetention() —
# the range-vs-retention rule (hide a range the configured retention can't
# fill). Links against nexis-gui like RollingSeriesTests above, since
# ResourceHistoryPanel lives in the GUI library.
add_nexis_test(NAME ResourceHistoryPanelRangeTests
  SOURCES
    managers/test_resource_history_panel_range.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Resources"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-26775 stage 2: expanding a Resources card fullscreens it within the
# grid — hides every sibling and re-spans the card across the current
# column count, restoring the original layout exactly on collapse. Drives
# the real expand checkbox and Live/History buttons (not the relayout
# methods directly) through a real show()/expose cycle, same rationale as
# DiskToolsPageTests' modeBar_* cases. Links against nexis-gui like
# RollingSeriesTests above.
add_nexis_test(NAME ResourcesCardExpandTests
  SOURCES
    managers/test_resources_card_expand.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Resources"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-3365: FileSearchService — guard the UI-thread delete/trash path. Links
# against nexis-gui because FileSearchService lives in the GUI library.
add_nexis_test(NAME FileSearchServiceTests
  SOURCES
    managers/test_file_search_service.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-29427: Search batch delete / move-to-trash asks for the admin password
# once. Counts elevated calls through CommandUtil::setSudoInterceptor.
add_nexis_test(NAME SingleElevationSearchTests
  SOURCES
    managers/test_single_elevation_search.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-23861: DiskMapPage's trash confirm/cancel wiring, driven the same
# way TreemapView's context menu does (invoke the private onTrashRequested()
# slot via the meta-object system) against a real QMessageBox and a real
# FileSearchService::moveToTrash() run. No interactive desktop is available
# in CI, so this is the automated stand-in for a manual click-through — see
# the file header for why that's a faithful substitute here.
add_nexis_test(NAME DiskMapDeleteConfirmTests
  SOURCES
    managers/test_disk_map_delete_confirm.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-24963: TreemapView's drill zoom transition arming invariants (hidden
# views never animate, a shown view with a framed directory does and a
# mid-animation resize stops it, an empty-layout drill stays instant).
# Links against nexis-gui like DiskMapDeleteConfirmTests above because
# TreemapView/DiskMapView live in the GUI library.
add_nexis_test(NAME TreemapZoomTests
  SOURCES
    managers/test_treemap_zoom.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-24963: DiskMapView's shared drill cross-fade arming invariants,
# exercised through BubbleMapView (the first mode to opt in) — mirrors
# TreemapZoomTests above for TreemapView's own geometric zoom transition.
add_nexis_test(NAME DiskMapCrossFadeTests
  SOURCES
    managers/test_disk_map_crossfade.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-25047 (GH#475 follow-up): BtmRow's sizeHint-bounding invariant under
# setAvailableWidth(). BtmRow (and the BtmRecord type it takes) only exist
# under Q_OS_MACOS, so this is gated to APPLE like ThermalInfoMacOSTests
# above rather than QSKIPped per-slot. Links nexis-gui (like
# DiskMapDeleteConfirmTests) rather than recompiling btm_row.cpp directly,
# since it's already compiled into that library.
if(APPLE)
  add_nexis_test(NAME BtmRowTests
    SOURCES
      managers/test_btm_row.cpp
    INCLUDES
      "${GUI_SHARED_DIR}"
    LIBS
      nexis-gui Qt6::Widgets
  )
endif()

# Moves BubbleMapView's cold circle-packing off the UI thread: the
# synchronous fast path on a warm cache, the async path on a cold one, and
# the generation-counter/tree-lifetime safety invariants that make a worker
# thread racing the GUI thread (drill/resize/setRoot superseding an
# in-flight pack, or the view being destroyed mid-pack) safe. Links against
# nexis-gui/Qt6::Concurrent like DiskMapCrossFadeTests above (BubbleMapView
# lives in the GUI library and now pulls in QtConcurrent).
add_nexis_test(NAME DiskMapBubbleAsyncTests
  SOURCES
    managers/test_disk_map_bubble_async.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-3736 / FW-08: DuplicateFinderService — duplicate grouping (content-
# verified), top-N large-file ranking, empty-folder detection, exclusion
# engine compliance, and the never-delete-last-copy invariant. Builds on
# the WI-08 trash/elevation seam pattern, so the destructive paths are
# exercised without touching the user's real trash.
# SSO-26638 extends this with similar-image detection (seed-anchored
# clustering over dHash fingerprints; see ImageHashTests for the hash
# primitive itself).
add_nexis_test(NAME DuplicateFinderTests
  SOURCES
    managers/test_duplicate_finder.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-26638: ImageHash::dHash/hashFile — the perceptual-hash primitive
# behind Duplicate Finder's similar-image mode. Covers resize/re-encode
# stability, dissimilar-image separation, and corrupt-file handling in
# isolation from the clustering pipeline.
add_nexis_test(NAME ImageHashTests
  SOURCES
    managers/test_image_hash.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-25782: DiskToolsPage Largest Files / Empty Folders modes — results
# populate unchecked, trash routes through the service (exclusion engine),
# and an empty result returns to the empty state.
add_nexis_test(NAME DiskToolsPageTests
  SOURCES
    managers/test_disk_tools_page.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-15381: FileShredderService — overwrite-then-unlink correctness (proven
# at the filesystem level via a hard link), recursive folder shredding +
# empty-dir cleanup, symlink safety, per-item failure accounting, and the
# contained/duplicate path dedup shared by preview and shred.
add_nexis_test(NAME FileShredderServiceTests
  SOURCES
    managers/test_file_shredder_service.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-15382: WipeFreeSpaceService::headroomForVolume() safety-margin math.
add_nexis_test(NAME WipeFreeSpaceTests
  SOURCES
    managers/test_wipe_free_space.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Services"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Concurrent
)

# SSO-381: AppManager::applyIndicatorPngFallback() — the PNG fallback
# substitution we run when the Qt SVG image plugin is missing (Linux Mint 22
# "Zena" and other minimal Ubuntu-24.04 derivatives). Links against nexis-gui
# both for the AppManager symbol and to pull in the static.qrc resources so we
# can assert the PNG siblings ship inside the binary.
add_nexis_test(NAME IndicatorFallbackTests
  SOURCES
    managers/test_indicator_fallback.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets
)

# SSO-3737 / FW-09: DirSizeScanner — pure directory-size aggregation that
# powers the built-in treemap visualizer. Compiled directly into the test so
# it runs cross-platform without pulling in nexis-gui.
add_nexis_test(NAME DirSizeScannerTests
  SOURCES
    managers/test_dir_size_scanner.cpp
    "${GUI_SHARED_DIR}/Managers/dir_size_scanner.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    Qt6::Concurrent
)

# SSO-24963: TreemapLayout — pure nested treemap geometry consumed by
# TreemapView. Compiled directly into the test (like DirSizeScannerTests
# above) so it runs cross-platform without pulling in nexis-gui.
add_nexis_test(NAME TreemapLayoutTests
  SOURCES
    managers/test_treemap_layout.cpp
    "${GUI_SHARED_DIR}/Pages/DiskMap/treemap_layout.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
)

# SSO-24963: BubbleLayout — pure nested bubble-pack geometry consumed by
# BubbleMapView. Compiled directly into the test (like TreemapLayoutTests
# above) so it runs cross-platform without pulling in nexis-gui.
add_nexis_test(NAME BubbleLayoutTests
  SOURCES
    managers/test_bubble_layout.cpp
    "${GUI_SHARED_DIR}/Pages/DiskMap/bubble_layout.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
)

# SSO-24963: SunburstLayout — pure two-ring sunburst geometry consumed by
# SunburstView. Compiled directly into the test (like TreemapLayoutTests /
# BubbleLayoutTests above) so it runs cross-platform without pulling in
# nexis-gui.
add_nexis_test(NAME SunburstLayoutTests
  SOURCES
    managers/test_sunburst_layout.cpp
    "${GUI_SHARED_DIR}/Pages/DiskMap/sunburst_layout.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
)

# SSO-24963: DiskMapView::higherContrastColour() — the pure WCAG contrast
# pick behind contrast-aware treemap/bubble/sunburst labels. Compiled
# directly into the test (like TreemapLayoutTests above); disk_map_view.cpp
# only touches the DirSizeNode struct, not DirSizeScanner's implementation,
# so no scanner source or nexis-gui link is needed.
# SSO-24963: disk_map_view.cpp now also pulls in Utilities::prefersReducedMotion()
# (the shared drill cross-fade). On macOS that's implemented in
# macos/nexis/macos_window_helper.mm, which only nexis-gui links by default —
# add it directly here (like utilities.cpp) rather than linking all of
# nexis-gui, which would duplicate disk_map_view.cpp's MOC symbols.
set(DISK_MAP_LABEL_CONTRAST_TEST_SRCS
  managers/test_disk_map_label_contrast.cpp
  "${GUI_SHARED_DIR}/Pages/DiskMap/disk_map_view.cpp"
  "${GUI_SHARED_DIR}/utilities.cpp"
)
if(APPLE)
  list(APPEND DISK_MAP_LABEL_CONTRAST_TEST_SRCS
    "${CMAKE_SOURCE_DIR}/macos/nexis/macos_window_helper.mm")
endif()
add_nexis_test(NAME DiskMapLabelContrastTests
  SOURCES ${DISK_MAP_LABEL_CONTRAST_TEST_SRCS}
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
    "${CMAKE_SOURCE_DIR}/macos/nexis"
  LIBS
    Qt6::Widgets
)

# SSO-15380: Trust & Safety shared component — scan/execute orchestration.
# Compiled directly into the test (like DirSizeScannerTests above) so it
# runs cross-platform without pulling in nexis-gui; the dialog half of the
# component is QWidget UI and is exercised via UAT instead.
add_nexis_test(NAME TrustSafetyRunnerTests
  SOURCES
    managers/test_trust_safety_runner.cpp
    "${GUI_SHARED_DIR}/Common/trust_safety_runner.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Common"
  LIBS
    Qt6::Concurrent
)

# SSO-29426: System Checkup elevation batching — drives the real
# MaintenanceWizardCleanProvider / SystemCleanerProvider / CleanerService and
# counts runElevatedBatch() calls (one call == one admin-password prompt).
# Links nexis-gui for the same reason as SystemCleanerProviderTests.
add_nexis_test(NAME MaintenanceWizardCleanProviderTests
  SOURCES
    managers/test_maintenance_wizard_clean_provider.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Common"
    "${GUI_SHARED_DIR}/Pages/SystemCleaner"
  LIBS
    Qt6::Concurrent
    nexis-gui Qt6::Widgets
)

# SSO-15480: SystemCleanerProvider — per-item selection and dry-run parity.
# system_cleaner_provider.cpp and trust_safety_runner.cpp are already compiled
# into nexis-gui (GUI_SHARED_SRCS). Adding them again to SOURCES would cause
# AUTOMOC to generate duplicate MOC symbols (TrustSafetyRunner, etc.) — one
# copy in the test target's mocs_compilation.cpp.o and another in
# libnexis-gui.a(mocs_compilation.cpp.o). Link nexis-gui instead (like
# CleanerServiceTests) so all three binaries — CleanerService, ToolManager,
# TrustSafetyRunner, SystemCleanerProvider — come from a single archive.
add_nexis_test(NAME SystemCleanerProviderTests
  SOURCES
    managers/test_system_cleaner_provider.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Common"
    "${GUI_SHARED_DIR}/Pages/SystemCleaner"
  LIBS
    Qt6::Concurrent
    nexis-gui Qt6::Widgets
)

# SSO-15429: OrphanLeftoversDialog's pure, static, non-widget entry points —
# buildRows() (CISO §5: every match starts unchecked, full signal set
# carried through) and confirmationSentence() (Design Anchor SSO-1768:
# one-sentence, size+count, trash-only copy). orphan_leftovers_dialog.cpp is
# already compiled into nexis-gui (GUI_SHARED_SRCS); link it rather than
# recompiling the source here, same reasoning as SystemCleanerProviderTests.
# SSO-27100: AgentWorktreesDialog's pure display rules (nothing preselected,
# block reasons carried, Changes text, one-sentence confirmation). The dialog is
# already compiled into nexis-gui; link it rather than recompiling.
add_nexis_test(NAME AgentWorktreesDialogTests
  SOURCES
    managers/test_agent_worktrees_dialog.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    Qt6::Concurrent
    nexis-gui Qt6::Widgets
)

# SSO-29041: Manage Sensors dialog <-> InfoManager preferences, against host hwmon.
add_nexis_test(NAME SensorManagerDialogTests
  SOURCES
    managers/test_sensor_manager_dialog.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
  LIBS
    Qt6::Concurrent
    nexis-gui Qt6::Widgets
)

add_nexis_test(NAME OrphanLeftoversDialogTests
  SOURCES
    managers/test_orphan_leftovers_dialog.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Pages/Uninstaller"
  LIBS
    Qt6::Concurrent
    nexis-gui Qt6::Widgets
)

# SSO-3363 / audit H2: LogProvider::cancel() null-deref defence and
# SSO-3384 / WI-22: MacOsLogStreamParser incremental ndjson parsing.
# Compiles log_provider.cpp directly so the test runs cross-platform without
# pulling in nexis-gui or the platform-specific log backends.
add_nexis_test(NAME LogProviderTests
  SOURCES
    managers/test_log_provider.cpp
    "${GUI_SHARED_DIR}/Pages/SystemLogs/log_provider.cpp"
  INCLUDES
    "${GUI_SHARED_DIR}"
)

# SSO-23859: CleanerActionInterpreter — TrustSafetyActionProvider over parsed
# CleanerML actions. cleaner_action_interpreter.cpp is already compiled into
# nexis-gui (GUI_SHARED_SRCS); link it rather than recompiling here, same
# reasoning as SystemCleanerProviderTests.
add_nexis_test(NAME CleanerActionInterpreterTests
  SOURCES
    managers/test_cleaner_action_interpreter.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Common"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Sql
)

# SSO-23860: BrowserSqliteCleaner — surgical Firefox/Chromium history &
# cookie row deletion + VACUUM as a TrustSafetyActionProvider.
# browser_sqlite_cleaner.cpp is already compiled into nexis-gui
# (GUI_SHARED_SRCS); link it rather than recompiling here, same reasoning as
# CleanerActionInterpreterTests.
# SSO-25782: bundled CleanerML definitions end to end (resource -> platform
# filter -> batch provider on a temp home) and the App Cleaners picker.
add_nexis_test(NAME CleanerMLRegistryTests
  SOURCES managers/test_cleanerml_registry.cpp
  INCLUDES "${GUI_SHARED_DIR}" "${GUI_SHARED_DIR}/Common" "${GUI_SHARED_DIR}/Managers" "${GUI_SHARED_DIR}/Pages/SystemCleaner"
  LIBS nexis-gui Qt6::Widgets Qt6::Sql)

# SSO-25782: BrowserDeepCleanDialog — nothing pre-selected, Review gated on
# a selection, keep-list normalisation/validation/dedup.
add_nexis_test(NAME BrowserDeepCleanDialogTests
  SOURCES managers/test_browser_deep_clean_dialog.cpp
  INCLUDES "${GUI_SHARED_DIR}" "${GUI_SHARED_DIR}/Pages/SystemCleaner"
  LIBS nexis-gui Qt6::Widgets)

# "Recently removed" history dialog: Restore only offered for trashed,
# not-yet-restored items.
add_nexis_test(NAME CleaningHistoryDialogTests
  SOURCES managers/test_cleaning_history_dialog.cpp
  INCLUDES "${GUI_SHARED_DIR}" "${GUI_SHARED_DIR}/Pages/SystemCleaner"
  LIBS nexis-gui Qt6::Widgets)

# SSO-27099: local AI models picker — nothing pre-selected, summary counts
# shared data once, every row carries its re-download / stale-list warning.
add_nexis_test(NAME AiModelsDialogTests
  SOURCES managers/test_ai_models_dialog.cpp
  INCLUDES "${GUI_SHARED_DIR}" "${GUI_SHARED_DIR}/Pages/SystemCleaner"
  LIBS nexis-gui Qt6::Widgets)

# SSO-27098: developer-project cleaner dialog — nothing pre-selected, recent
# projects hidden, Trash disabled until a project is ticked.
add_nexis_test(NAME DevArtifactsDialogTests
  SOURCES managers/test_dev_artifacts_dialog.cpp
  INCLUDES "${GUI_SHARED_DIR}" "${GUI_SHARED_DIR}/Pages/DiskTools"
  LIBS nexis-gui Qt6::Widgets)

add_nexis_test(NAME BrowserSqliteCleanerTests
  SOURCES
    managers/test_browser_sqlite_cleaner.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Common"
    "${GUI_SHARED_DIR}/Managers"
  LIBS
    nexis-gui Qt6::Widgets Qt6::Sql
)

# SSO-30422: Quit must exit with any mix of windows showing. Drives the real
# App window and its Quit actions, so it links the full GUI library.
add_nexis_test(NAME QuitBehaviorTests
  SOURCES
    managers/test_quit_behavior.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
    "${GUI_SHARED_DIR}/Pages/MiniMonitor"
  LIBS
    nexis-gui Qt6::Widgets
)
# Not offscreen on macOS: App hands each window's native handle to AppKit, and
# the offscreen platform has no NSView behind it (segfault).
if(NOT APPLE)
  set_tests_properties(QuitBehaviorTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# SSO-30429: the Mini Monitor's title bar asks for Close only.
add_nexis_test(NAME MiniMonitorWindowTests
  SOURCES
    managers/test_mini_monitor_window.cpp
  INCLUDES
    "${GUI_SHARED_DIR}"
    "${GUI_SHARED_DIR}/Managers"
    "${GUI_SHARED_DIR}/Pages/MiniMonitor"
  LIBS
    nexis-gui Qt6::Widgets
)
# Native on macOS, where the test reads the real title-bar buttons.
if(APPLE)
  target_sources(test-MiniMonitorWindowTests PRIVATE managers/mini_monitor_title_bar_macos.mm)
else()
  set_tests_properties(MiniMonitorWindowTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# ── Theme validation tests ─────────────────────────────────────────────────────
add_nexis_test(NAME ThemeTokenTests   SOURCES theme/test_theme_tokens.cpp)
add_nexis_test(NAME FocusVisibleTests SOURCES theme/test_focus_visible.cpp)
add_nexis_test(NAME DialogButtonsTests SOURCES theme/test_dialog_buttons.cpp)

# ── Screenshot regression tests (FR-41) ───────────────────────────────────────
# Links against the full nexis-gui library (not just nexis-core) because it
# instantiates the App window with all pages, managers, and themes.
add_executable(test-ScreenshotTests screenshots/test_screenshots.cpp)
target_link_libraries(test-ScreenshotTests nexis-gui Qt6::Test)
target_compile_definitions(test-ScreenshotTests PRIVATE
  PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
add_test(NAME ScreenshotTests COMMAND test-ScreenshotTests)
set_tests_properties(ScreenshotTests PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=1")
