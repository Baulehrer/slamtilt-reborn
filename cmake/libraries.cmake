# With REBORN_STATIC the libraries of the game are downloaded in fixed versions and built into the program.
if(NOT REBORN_STATIC)
  return()
endif()
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_Declare(nlohmann_json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa)
FetchContent_MakeAvailable(nlohmann_json)

# libxmp plays the music, with the changes for the modules of Slam Tilt. The script checks the sources it changes.
FetchContent_Declare(libxmp URL https://github.com/libxmp/libxmp/archive/372272995bc67323a6e59a907ebdd093970c7875.tar.gz SOURCE_SUBDIR none)
FetchContent_MakeAvailable(libxmp)
set(_xmp "${CMAKE_BINARY_DIR}/_deps/libxmp-stim")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/prepare_stim_libxmp.py" --source "${libxmp_SOURCE_DIR}" --output "${_xmp}"
  COMMAND_ERROR_IS_FATAL ANY)
set(BUILD_STATIC ON CACHE BOOL "" FORCE)
set(BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(LIBXMP_PIC ON CACHE BOOL "" FORCE)
add_subdirectory("${_xmp}" "${CMAKE_BINARY_DIR}/_deps/libxmp-stim-build" EXCLUDE_FROM_ALL)
set(XMP_INCLUDE_DIR "${_xmp}/include" CACHE PATH "" FORCE)  # CMakeLists.txt looks for these
set(XMP_LIBRARY xmp_static CACHE STRING "" FORCE)
set(SLAM_STIM_CHANNEL_HISTORY ON CACHE BOOL "" FORCE)

# zlib, liblzma and libarchive read ZIP, 7z, RAR and LHA files with the original disks.
if(NOT SLAM_ARCHIVE_PREFIX)
  set(_archive "${CMAKE_BINARY_DIR}/_deps/archive")
  if(NOT EXISTS "${_archive}/prefix/lib/libarchive.a")
    foreach(_item
        "https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23"
        "https://github.com/tukaani-project/xz/releases/download/v5.6.3/xz-5.6.3.tar.gz=b1d45295d3f71f25a4c9101bd7c8d16cb56348bbef3bbc738da0351e17c73317"
        "https://github.com/libarchive/libarchive/releases/download/v3.8.10/libarchive-3.8.10.tar.gz=a1bffbe5152cfe869751179e7b16648c87c461cb8c46eee75062efbe164cc57c")
      string(REPLACE "=" ";" _item "${_item}")
      list(GET _item 0 _url)
      list(GET _item 1 _hash)
      get_filename_component(_name "${_url}" NAME)
      foreach(_try RANGE 1 5)  # a server may be busy for a moment
        set(_got "")
        if(EXISTS "${_archive}/${_name}")
          file(SHA256 "${_archive}/${_name}" _got)
        endif()
        if(_got STREQUAL _hash)
          break()
        endif()
        if(_try GREATER 1)
          message(STATUS "Downloading ${_name} again: ${_status}")
          execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 5)
        endif()
        file(DOWNLOAD "${_url}" "${_archive}/${_name}" STATUS _status)
      endforeach()
      file(SHA256 "${_archive}/${_name}" _got)
      if(NOT _got STREQUAL _hash)
        message(FATAL_ERROR "${_url} could not be downloaded: ${_status}")
      endif()
    endforeach()
    set(_toolchain "")
    if(CMAKE_TOOLCHAIN_FILE)
      get_filename_component(_toolchain "${CMAKE_TOOLCHAIN_FILE}" ABSOLUTE)
    endif()
    message(STATUS "Building the archive libraries")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "CMAKE_GENERATOR=${CMAKE_GENERATOR}"
        "SLAM_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}" "SLAM_OSX_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}"
        sh "${PROJECT_SOURCE_DIR}/packaging/build-archive-deps.sh" "${_archive}" "${_archive}/work" "${_archive}/prefix" ${_toolchain}
      OUTPUT_FILE "${_archive}/build.log" ERROR_FILE "${_archive}/build.log" RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
      execute_process(COMMAND tail -n 60 "${_archive}/build.log")
      message(FATAL_ERROR "The archive libraries could not be built, see ${_archive}/build.log")
    endif()
  endif()
  set(SLAM_ARCHIVE_PREFIX "${_archive}/prefix" CACHE PATH "" FORCE)
endif()
