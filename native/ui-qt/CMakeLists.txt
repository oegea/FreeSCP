# Qt 6 GUI. Dual-pane Commander; local panel backed by the ported engine via enginebridge.

find_package(Qt6 COMPONENTS Widgets Network QUIET)

if(NOT Qt6_FOUND)
  message(WARNING "Qt6 not found; skipping ui-qt target. brew install qt, then re-run cmake "
                  "with -DCMAKE_PREFIX_PATH=$(brew --prefix qt).")
  return()
endif()

set(CMAKE_AUTOMOC ON)
if(APPLE)
  enable_language(OBJCXX)
else()
  find_package(Qt6 REQUIRED COMPONENTS DBus)   # part of qt6-base
endif()

# enginebridge: the ONLY UI code compiled with engine flags (-fshort-wchar -fms-extensions via
# winscpcore_flags). Exposes a clean std-only header to the Qt code. It now pulls the SSH-side
# engine headers (Terminal/SecureShell -> PuTTY), so it needs the putty include set + WINSCP
# and the genprops shadow headers (like the winscpcore_ssh group).
# The transfer settings presets are WinSCP's own classes (TCopyParamRule, TCopyParamList): the first part of
# source/windows/GUIConfiguration.cpp, up to TGUIConfiguration itself, which needs the Windows interface.
set(WIN_DIR ${CMAKE_SOURCE_DIR}/../source/windows)
set(GEN_WIN_DIR ${CMAKE_BINARY_DIR}/geninclude/windows)
set(GENPROPS ${CMAKE_SOURCE_DIR}/tools/genprops.py)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(OUTPUT ${GEN_WIN_DIR}/GUIConfiguration.h
  COMMAND ${Python3_EXECUTABLE} ${GENPROPS} ${WIN_DIR}/GUIConfiguration.h ${GEN_WIN_DIR}/GUIConfiguration.h
  DEPENDS ${WIN_DIR}/GUIConfiguration.h ${GENPROPS} COMMENT "genprops GUIConfiguration.h" VERBATIM)
add_custom_command(OUTPUT ${GEN_WIN_DIR}/CopyParamPresets.cpp
  COMMAND ${Python3_EXECUTABLE} ${GENPROPS} ${WIN_DIR}/GUIConfiguration.cpp ${GEN_WIN_DIR}/CopyParamPresets.cpp
          "__fastcall TGUIConfiguration::TGUIConfiguration"
  DEPENDS ${WIN_DIR}/GUIConfiguration.cpp ${GENPROPS} COMMENT "genprops GUIConfiguration.cpp (presets)" VERBATIM)

# Scripting (scriptrunner.cpp): the class that runs a script is WinSCP's own, TConsoleRunner in source/windows/ConsoleRunner.cpp, without the Windows
# consoles before it; "keepuptodate" is its SynchronizeController.
add_custom_command(OUTPUT ${GEN_WIN_DIR}/ConsoleRunnerPart.cpp
  COMMAND ${Python3_EXECUTABLE} ${GENPROPS} ${WIN_DIR}/ConsoleRunner.cpp ${GEN_WIN_DIR}/ConsoleRunnerPart.cpp
          "static UnicodeString __fastcall GetExeBaseName" "static UnicodeString TimestampVarName"
  DEPENDS ${WIN_DIR}/ConsoleRunner.cpp ${GENPROPS} COMMENT "genprops ConsoleRunner.cpp (TConsoleRunner)" VERBATIM)
add_custom_command(OUTPUT ${GEN_WIN_DIR}/KeyGenPart.cpp          # /keygen, /fingerprintscan
  COMMAND ${Python3_EXECUTABLE} ${GENPROPS} ${WIN_DIR}/ConsoleRunner.cpp ${GEN_WIN_DIR}/KeyGenPart.cpp
          "int __fastcall DumpCallstack" "bool FindNixCompatibleSwitch"
  DEPENDS ${WIN_DIR}/ConsoleRunner.cpp ${GENPROPS} COMMENT "genprops ConsoleRunner.cpp (KeyGen, FingerprintScan)" VERBATIM)
foreach(name SynchronizeController.h SynchronizeController.cpp)
  add_custom_command(OUTPUT ${GEN_WIN_DIR}/${name}
    COMMAND ${Python3_EXECUTABLE} ${GENPROPS} ${WIN_DIR}/${name} ${GEN_WIN_DIR}/${name}
    DEPENDS ${WIN_DIR}/${name} ${GENPROPS} COMMENT "genprops ${name}" VERBATIM)
endforeach()
set_source_files_properties(${GEN_WIN_DIR}/SynchronizeController.cpp PROPERTIES COMPILE_OPTIONS "-include;ScriptShim.h")
set_source_files_properties(scriptrunner.cpp PROPERTIES OBJECT_DEPENDS "${GEN_WIN_DIR}/ConsoleRunnerPart.cpp;${GEN_WIN_DIR}/KeyGenPart.cpp;${GEN_WIN_DIR}/SynchronizeController.h")

add_library(enginebridge STATIC enginebridge.cpp scriptrunner.cpp ${GEN_WIN_DIR}/SynchronizeController.cpp ${GEN_WIN_DIR}/SynchronizeController.h ${GEN_WIN_DIR}/ConsoleRunnerPart.cpp ${GEN_WIN_DIR}/KeyGenPart.cpp rclonefs.cpp ../rclone/rclonedaemon.cpp ${GEN_WIN_DIR}/CopyParamPresets.cpp ${GEN_WIN_DIR}/GUIConfiguration.h)
add_dependencies(enginebridge winscpcore_genheaders)
set_source_files_properties(${GEN_WIN_DIR}/ConsoleRunnerPart.cpp ${GEN_WIN_DIR}/KeyGenPart.cpp PROPERTIES HEADER_FILE_ONLY ON)      # (included)
target_include_directories(enginebridge PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/winpch ${GEN_WIN_DIR})
target_link_libraries(enginebridge PRIVATE winscpcore_flags)
target_compile_definitions(enginebridge PRIVATE WINSCP)
target_include_directories(enginebridge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(enginebridge PRIVATE
  ${CMAKE_SOURCE_DIR}/putty/include ${CMAKE_SOURCE_DIR}/../source/putty)

find_package(OpenSSL REQUIRED)

# The Qt app — normal flags (QString/4-byte wchar_t); never sees engine/rtlcompat headers. It
# whole-archive links the engine (global ctors + cross-refs), the headless Interface stubs, and
# the PuTTY libs — same set as the winscp-harness.
set(WINSCP_ICNS ${CMAKE_CURRENT_SOURCE_DIR}/winscp.icns)
set(CMAKE_AUTORCC ON)
# Single source of truth for the app version (shown in About + baked into the bundle).
set(FREESCP_VERSION "0.12.0")
if(APPLE)
  set(DESKTOP_SOURCES dragout_mac.mm desktopstatus_mac.mm sessionurl_mac.mm)
  set_source_files_properties(${DESKTOP_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
  set(DESKTOP_SOURCES dragout.cpp desktopstatus.cpp)
endif()
add_executable(winscp-qt MACOSX_BUNDLE ${DESKTOP_SOURCES} main.cpp scriptmain.cpp preferences.cpp prefpages.cpp prefwindow.cpp tempdirs.cpp toolbars.cpp bardock.cpp colorbutton.cpp theme.cpp navpages.cpp translate.cpp mnemonics.cpp textcheck.cpp i18n/i18n.qrc updatecheck.cpp updateinstall.cpp logindialog.cpp cloudstorage.cpp siteadvanced.cpp keytools.cpp sites.cpp siteimport.cpp syncdialog.cpp transferdialog.cpp opwindow.cpp minimizer.cpp thumbnails.cpp finddialog.cpp diffview.cpp
  icons.cpp propsdialog.cpp keepuptodate.cpp editor.cpp secrets.cpp fileclipboard.cpp remotetransfer.cpp sessionurl.cpp editwith.cpp editmask.cpp overwrite.cpp generateurl.cpp power.cpp locations.cpp localnetwork.cpp systemproxy.cpp customcommands.cpp extensions.cpp console.cpp queuespeed.cpp resources.qrc ${WINSCP_ICNS})
target_compile_definitions(winscp-qt PRIVATE FREESCP_VERSION="${FREESCP_VERSION}")
if(APPLE)
  set_source_files_properties(${WINSCP_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_source_files_properties(i18n/es.lproj/InfoPlist.strings PROPERTIES MACOSX_PACKAGE_LOCATION Resources/es.lproj)
  target_sources(winscp-qt PRIVATE i18n/es.lproj/InfoPlist.strings)
  set_target_properties(winscp-qt PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in   # CMake's, plus the local network text
    MACOSX_BUNDLE_ICON_FILE winscp.icns
    MACOSX_BUNDLE_BUNDLE_NAME "FreeSCP"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.freescp.app"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${FREESCP_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${FREESCP_VERSION}")
endif()
# Whole-archive the engine archives (macOS -force_load / GNU-lld --whole-archive). macOS unchanged.
foreach(lib winscpcore winscp_harness puttycore puttyplatform)
  if(APPLE)
    target_link_options(winscp-qt PRIVATE -Wl,-force_load,$<TARGET_FILE:${lib}>)
  else()
    target_link_options(winscp-qt PRIVATE "SHELL:-Wl,--whole-archive $<TARGET_FILE:${lib}> -Wl,--no-whole-archive")
  endif()
endforeach()
target_link_libraries(winscp-qt PRIVATE
  Qt6::Widgets Qt6::Network enginebridge
  winscpcore winscp_harness puttycore puttyplatform rtlcompat
  neon expat libs3                        # Phase 4: WebDAV + S3 deps, on-demand
  winscpfilezilla                         # Phase 8: FTP backend
  OpenSSL::SSL OpenSSL::Crypto)
# Where saved passwords are kept (keychain.h): the macOS Keychain, or the Secret Service over D-Bus.
if(APPLE)
  target_sources(winscp-qt PRIVATE keychain.cpp)
  target_link_libraries(winscp-qt PRIVATE "-framework Security" "-framework CoreFoundation"   # keychain.cpp
    "-framework Network"   # localnetwork.cpp
    "-framework SystemConfiguration"   # systemproxy.cpp
    "-framework CoreServices"   # fileclipboard.cpp
    "-framework AppKit" "-framework UniformTypeIdentifiers" "-framework UserNotifications")   # *_mac.mm
else()
  find_package(Qt6 REQUIRED COMPONENTS DBus)
  target_sources(winscp-qt PRIVATE keyring.cpp)
  target_link_libraries(winscp-qt PRIVATE Qt6::DBus)
endif()

# Command-line driver for the engine bridge (no Qt but for the translations, FREESCP_LANG): the end-to-end feature tests
# (native/scripts/e2e-features.sh) use it to exercise connection options, authentication prompts,
# transfer settings, find and size calculation through the same API the GUI calls.
add_executable(freescp-bridge-cli tests/bridgecli.cpp tests/keyppk.c translate.cpp i18n/i18n.qrc)
# keyppk.c is PuTTY C code: build it the way puttycore builds its own files.
set_source_files_properties(tests/keyppk.c PROPERTIES
  COMPILE_DEFINITIONS "WINSCP;MPEXT;NDEBUG"
  COMPILE_OPTIONS "-include;platform.h;-std=gnu11;-w")
foreach(lib winscpcore winscp_harness puttycore puttyplatform)
  if(APPLE)
    target_link_options(freescp-bridge-cli PRIVATE -Wl,-force_load,$<TARGET_FILE:${lib}>)
  else()
    target_link_options(freescp-bridge-cli PRIVATE "SHELL:-Wl,--whole-archive $<TARGET_FILE:${lib}> -Wl,--no-whole-archive")
  endif()
endforeach()
target_link_libraries(freescp-bridge-cli PRIVATE
  Qt6::Core enginebridge
  winscpcore winscp_harness puttycore puttyplatform rtlcompat
  neon expat libs3 winscpfilezilla
  OpenSSL::SSL OpenSSL::Crypto)

# A user at the keyboard for the end-to-end tests (e2e-features.sh, section keys): loaded into the application, never part of it.
find_package(Qt6 COMPONENTS Test QUIET)
if(Qt6Test_FOUND)
  add_library(freescp-e2e-keys SHARED ${CMAKE_SOURCE_DIR}/scripts/e2e/keys.cpp)
  target_link_libraries(freescp-e2e-keys PRIVATE Qt6::Widgets Qt6::Test)
  set_target_properties(freescp-e2e-keys PROPERTIES AUTOMOC OFF PREFIX "" SUFFIX ".so")
endif()

# Pure UI logic (no Qt, no engine): text comparison and Compare Directories, with unit tests.
add_library(uilogic STATIC textdiff.cpp)
target_include_directories(uilogic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(uilogic PROPERTIES AUTOMOC OFF)
add_executable(test_uilogic tests/logic_test.cpp)
target_link_libraries(test_uilogic PRIVATE uilogic)
set_target_properties(test_uilogic PROPERTIES AUTOMOC OFF)
add_test(NAME uilogic COMMAND test_uilogic)
add_executable(test_translate tests/translate_test.cpp translate.cpp mnemonics.cpp i18n/i18n.qrc)
target_link_libraries(test_translate PRIVATE Qt6::Widgets rtlcompat)
target_compile_options(test_translate PRIVATE -fno-short-wchar)
add_test(NAME translate COMMAND test_translate)
add_executable(test_nameorder tests/nameorder_test.cpp)
target_link_libraries(test_nameorder PRIVATE Qt6::Core)
target_compile_options(test_nameorder PRIVATE -fno-short-wchar)
set_target_properties(test_nameorder PROPERTIES AUTOMOC OFF)
add_test(NAME nameorder COMMAND test_nameorder)
add_executable(test_barlayout tests/barlayout_test.cpp)
target_link_libraries(test_barlayout PRIVATE Qt6::Core)
target_compile_options(test_barlayout PRIVATE -fno-short-wchar)
set_target_properties(test_barlayout PROPERTIES AUTOMOC OFF)
add_test(NAME barlayout COMMAND test_barlayout)
add_executable(test_console tests/console_test.cpp)
target_link_libraries(test_console PRIVATE Qt6::Core)
target_compile_options(test_console PRIVATE -fno-short-wchar)
set_target_properties(test_console PROPERTIES AUTOMOC OFF)
add_test(NAME console COMMAND test_console)
# every text through T(), Spanish complete, placeholders; the language files as WinSCP's files give them
add_test(NAME texts COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/checktexts.py)
# the end-to-end tests do not fill up with fixed waits again (docs/adr/0015)
add_test(NAME waits COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/checkwaits.py)
add_test(NAME translations COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/gentranslations.py --check)
add_executable(test_updatesign tests/updatesign_test.cpp)
target_link_libraries(test_updatesign PRIVATE uilogic OpenSSL::Crypto)
set_target_properties(test_updatesign PROPERTIES AUTOMOC OFF)
add_test(NAME updatesign COMMAND test_updatesign)
target_link_libraries(winscp-qt PRIVATE uilogic)

# Cloud storage: JSON, times, names; with RCLONE=<program> also the life of the process (native/scripts/e2e-rclone.py has its own checks)
find_package(Threads REQUIRED)
add_executable(test_rclone ../rclone/tests/rclone_test.cpp ../rclone/rclonedaemon.cpp)
target_link_libraries(test_rclone PRIVATE Threads::Threads)
add_test(NAME rclone COMMAND test_rclone)
