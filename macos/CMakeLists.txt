# Builds "HDL Batch Installer.app". Normally run through build.sh.
cmake_minimum_required(VERSION 3.19)
# One application for every Mac. Must match build_wx.sh
set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Processors to build for")
set(CMAKE_OSX_DEPLOYMENT_TARGET 10.13 CACHE STRING "Oldest macOS version supported")
project(HDLBatchInstaller C CXX)

if(NOT APPLE)
  message(FATAL_ERROR "This build is for macOS. On Windows use the Code::Blocks project.")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(TOP ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(APP_SRC ${TOP}/HDL-Batch-installer-SRC)
set(VENDOR ${CMAKE_CURRENT_SOURCE_DIR}/vendor)
set(MAC_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src)

file(READ ${APP_SRC}/version.h VERSION_H)
string(REGEX MATCH "FULLVERSION_STRING \\[\\] = \"([0-9.]+)\"" _ "${VERSION_H}")
set(APP_VERSION ${CMAKE_MATCH_1})

add_library(mac_disks STATIC ${MAC_SRC}/mac_disks.c)
target_include_directories(mac_disks PUBLIC ${MAC_SRC})
target_link_libraries(mac_disks PUBLIC "-framework IOKit" "-framework CoreFoundation")

# ---- hdl_dump: patched copy, the sources in vendor/ stay as downloaded ----
set(HDL ${CMAKE_CURRENT_BINARY_DIR}/hdl-dump)
set(HDL_PATCH ${CMAKE_CURRENT_SOURCE_DIR}/patches/hdl-dump-macos.patch)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${HDL_PATCH})
file(REMOVE_RECURSE ${HDL})
file(COPY ${VENDOR}/hdl-dump DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
execute_process(COMMAND patch -s -p1 -i ${HDL_PATCH} WORKING_DIRECTORY ${HDL} RESULT_VARIABLE PATCHED)
if(NOT PATCHED EQUAL 0)
  message(FATAL_ERROR "Could not apply ${HDL_PATCH}")
endif()
set(HDL_SOURCES hdl_dump apa common progress hdl isofs aligned iin_img_base iin_optical iin_iso
  iin_cdrwin iin_nero iin_gi iin_iml iin_probe iin_hio hio_probe hio_win32 hio_dbg hio_trace
  net_common byteseq dict hio_udpnet2 osal_unix thd_iin)
list(TRANSFORM HDL_SOURCES PREPEND ${HDL}/)
list(TRANSFORM HDL_SOURCES APPEND .c)
add_executable(hdl_dump ${HDL_SOURCES})
target_compile_definitions(hdl_dump PRIVATE _GNU_SOURCE _BUILD_UNIX USE_THREADED_IIN
  VER_MAJOR=0 VER_MINOR=9 VER_PATCH=2 VERSION="0.9.2")
target_link_libraries(hdl_dump mac_disks)

# ---- libps2hdd: the PS2 partition (APA) and file system (PFS) drivers ----
set(SUB ${VENDOR}/pfsshell/subprojects)
# Third party code: hide its warnings, except for the mistakes that go unnoticed
# on Intel and break on Apple Silicon
set(PS2_WARNINGS -w -Werror=implicit-function-declaration -Werror=int-conversion
  -Werror=incompatible-function-pointer-types)
add_library(fakeps2sdk STATIC ${SUB}/fakeps2sdk/atad.c ${MAC_SRC}/thsemap_mac.c)
target_include_directories(fakeps2sdk PUBLIC ${SUB}/fakeps2sdk/include)
add_library(iomanX STATIC ${SUB}/iomanX/src/ioman_sbv.c ${SUB}/iomanX/src/iomanX.c)
target_include_directories(iomanX PUBLIC ${SUB}/iomanX ${SUB}/iomanX/include)
target_link_libraries(iomanX PUBLIC fakeps2sdk)

add_library(apa STATIC ${SUB}/apa/_init.c ${SUB}/apa/irx/hdd_fio.c ${SUB}/apa/irx/hdd_blkio.c
  ${SUB}/apa/irx/hdd.c ${SUB}/apa/src/apa.c ${SUB}/apa/src/cache.c ${SUB}/apa/src/free.c
  ${SUB}/apa/src/journal.c ${SUB}/apa/src/misc.c ${SUB}/apa/src/password.c)
target_include_directories(apa PRIVATE ${SUB}/apa ${SUB}/apa/include ${SUB}/apa/irx)
target_compile_definitions(apa PRIVATE APA_POSIX_VER APA_USE_ATAD APA_STAT_RETURN_PART_LBA)
target_link_libraries(apa PUBLIC iomanX)

add_library(pfs STATIC ${SUB}/pfs/_init.c ${SUB}/pfs/irx/pfs.c ${SUB}/pfs/irx/pfs_fio.c
  ${SUB}/pfs/irx/pfs_fioctl.c ${SUB}/pfs/src/bitmap.c ${SUB}/pfs/src/block.c
  ${SUB}/pfs/src/blockWrite.c ${SUB}/pfs/src/cache.c ${SUB}/pfs/src/dir.c ${SUB}/pfs/src/inode.c
  ${SUB}/pfs/src/journal.c ${SUB}/pfs/src/misc.c ${SUB}/pfs/src/super.c ${SUB}/pfs/src/superWrite.c)
target_include_directories(pfs PRIVATE ${SUB}/pfs ${SUB}/pfs/include ${SUB}/pfs/irx)
target_compile_definitions(pfs PRIVATE PFS_POSIX_VER)
target_link_libraries(pfs PUBLIC iomanX)

add_library(hdlfs STATIC ${SUB}/hdlfs/_init.c ${SUB}/hdlfs/main.c)
target_include_directories(hdlfs PRIVATE ${SUB}/hdlfs)
target_link_libraries(hdlfs PUBLIC iomanX)
foreach(lib fakeps2sdk iomanX apa pfs hdlfs hdl_dump)
  target_compile_options(${lib} PRIVATE ${PS2_WARNINGS})
endforeach()

add_library(ps2hdd STATIC ${MAC_SRC}/ps2hdd_mac.c)
target_link_libraries(ps2hdd PUBLIC mac_disks apa pfs hdlfs iomanX fakeps2sdk)

# ---- pfsfuse: optional, only if macFUSE is installed ----
find_path(FUSE_INCLUDE fuse/fuse.h PATHS /usr/local/include NO_DEFAULT_PATH)
find_library(FUSE_LIB fuse PATHS /usr/local/lib NO_DEFAULT_PATH)
if(FUSE_INCLUDE AND FUSE_LIB)
  set(FUSE_PATCH ${CMAKE_CURRENT_SOURCE_DIR}/patches/pfsfuse-macos.patch)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${FUSE_PATCH})
  set(PFSFUSE ${CMAKE_CURRENT_BINARY_DIR}/pfsfuse-src)
  file(REMOVE_RECURSE ${PFSFUSE})
  file(COPY ${VENDOR}/pfsshell/src/iomanx_adapter.c DESTINATION ${PFSFUSE})
  execute_process(COMMAND patch -s -p1 -i ${FUSE_PATCH} WORKING_DIRECTORY ${PFSFUSE} RESULT_VARIABLE PATCHED)
  if(NOT PATCHED EQUAL 0)
    message(FATAL_ERROR "Could not apply ${FUSE_PATCH}")
  endif()
  add_executable(pfsfuse ${PFSFUSE}/iomanx_adapter.c)
  target_include_directories(pfsfuse PRIVATE ${VENDOR}/pfsshell/src ${FUSE_INCLUDE}/fuse)
  target_compile_definitions(pfsfuse PRIVATE _FILE_OFFSET_BITS=64)
  target_compile_options(pfsfuse PRIVATE ${PS2_WARNINGS})
  target_link_libraries(pfsfuse apa pfs iomanX fakeps2sdk ${FUSE_LIB})
else()
  message(STATUS "macFUSE not found: building without support for mounting partitions")
endif()

# ---- the application ----
find_program(WX_CONFIG wx-config PATHS ${CMAKE_CURRENT_SOURCE_DIR}/wx/build NO_DEFAULT_PATH REQUIRED)
execute_process(COMMAND ${WX_CONFIG} --cxxflags OUTPUT_VARIABLE WX_CXXFLAGS
  OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${WX_CONFIG} --libs core,base OUTPUT_VARIABLE WX_LIBS
  OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
separate_arguments(WX_CXXFLAGS UNIX_COMMAND "${WX_CXXFLAGS}")

file(GLOB APP_SOURCES ${APP_SRC}/*.cpp)
list(REMOVE_ITEM APP_SOURCES ${APP_SRC}/GetPhysicalDrives.cpp ${APP_SRC}/platform_win.cpp)
set(ICON ${CMAKE_CURRENT_BINARY_DIR}/AppIcon.icns)
add_executable(app MACOSX_BUNDLE ${APP_SOURCES}
  ${APP_SRC}/gamename/parser.cpp ${APP_SRC}/gamename/database.cpp
  ${MAC_SRC}/platform_mac.cpp ${ICON})
set_target_properties(app PROPERTIES
  OUTPUT_NAME "HDL Batch Installer"
  CXX_STANDARD 17
  MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in)
target_include_directories(app PRIVATE ${APP_SRC} ${APP_SRC}/include ${APP_SRC}/xpm ${TOP}/include)
target_compile_definitions(app PRIVATE BITS=64)
target_compile_options(app PRIVATE ${WX_CXXFLAGS})
target_link_libraries(app ps2hdd "${WX_LIBS}")

set_source_files_properties(${ICON} PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION Resources)
add_custom_command(OUTPUT ${ICON} DEPENDS ${APP_SRC}/gfx/main.ico
  COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/make_icon.sh ${APP_SRC}/gfx/main.ico ${ICON})

set(CONTENTS $<TARGET_BUNDLE_CONTENT_DIR:app>)
add_custom_command(TARGET app POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:hdl_dump> ${CONTENTS}/MacOS/
  COMMAND ${CMAKE_COMMAND} -E copy ${TOP}/Release/boot.kelf ${CONTENTS}/Resources/
  COMMAND ${CMAKE_COMMAND} -E copy ${TOP}/Release/Common/config.INI ${CONTENTS}/Resources/
  COMMAND ${CMAKE_COMMAND} -E copy ${APP_SRC}/gfx/BOOT_SPLASH.png ${CONTENTS}/Resources/MAIN_BANNER.png
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${TOP}/Release/Lang ${CONTENTS}/Resources/Lang)
add_dependencies(app hdl_dump)
if(TARGET pfsfuse)
  add_dependencies(app pfsfuse)
  add_custom_command(TARGET app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:pfsfuse> ${CONTENTS}/MacOS/)
endif()

# ---- tests (need no real disk) ----
enable_testing()
add_executable(test_ps2hdd tests/test_ps2hdd.cpp ${APP_SRC}/PFSShell.cpp)
target_include_directories(test_ps2hdd PRIVATE ${APP_SRC} ${APP_SRC}/include)
target_compile_options(test_ps2hdd PRIVATE ${WX_CXXFLAGS})
set_target_properties(test_ps2hdd PROPERTIES CXX_STANDARD 17)
target_link_libraries(test_ps2hdd ps2hdd "${WX_LIBS}")
add_test(NAME tools COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run.sh
  $<TARGET_FILE:hdl_dump> $<TARGET_FILE:test_ps2hdd> ${TOP}/Release/boot.kelf)
