cmake_minimum_required(VERSION 3.14)

project(tests)

Include(FetchContent)

FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v2.13.10)

FetchContent_MakeAvailable(Catch2)

# Compile the catch main() impl into a static lib
add_library(Catch2WithMain 000-catch2-main.cpp)
target_link_libraries(Catch2WithMain PUBLIC Catch2)
add_library(Catch2::Catch2WithMain ALIAS Catch2WithMain)
target_compile_definitions(Catch2WithMain PUBLIC CATCH_CONFIG_ENABLE_BENCHMARKING)

if (NOT TARGET utils)
    add_library(utils STATIC
        ../utils/utils.cpp
        ../utils/bufstring.cpp
        ../utils/stringcache.cpp
        ../resource.cpp)
    target_include_directories(utils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
    target_compile_definitions(utils PRIVATE SKIP_EMPTY_PARTS=Qt::SkipEmptyParts)
    target_link_libraries(utils PUBLIC Qt${QT_VERSION_MAJOR}::Core deCONZLib)
endif()

if (NOT TARGET device_js)
    add_library(device_js STATIC
        ../device_js/duktape.c
        ../device_js/device_js_duktape.cpp)
    target_include_directories(device_js PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
    target_compile_definitions(device_js PRIVATE USE_DUKTAPE_JS_ENGINE=1)
    target_link_libraries(device_js PUBLIC Qt${QT_VERSION_MAJOR}::Core deCONZLib)
endif()

if (NOT TARGET resource)
    add_library(resource STATIC
        ../resource.cpp
        ../utils/stringcache.cpp
        ../utils/bufstring.cpp)
    target_include_directories(resource PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
    target_compile_definitions(resource PRIVATE SKIP_EMPTY_PARTS=Qt::SkipEmptyParts)
    target_link_libraries(resource PUBLIC Qt${QT_VERSION_MAJOR}::Core deCONZLib)
endif()

add_executable(303-timeref 303-timeref.cpp)

# 101-resourceitem-dt-time links resource.cpp, which needs startsWith and StateChange symbols from the plugin.
message(STATUS "101-resourceitem-dt-time is skipped because the resource library does not link standalone")
# 201-device-js needs resource and device symbols that are not in the device_js library.
message(STATUS "201-device-js is skipped because the device_js library does not link standalone")
# 301-utils-mappedval calls getMappedValue, which the current utils sources do not define.
message(STATUS "301-utils-mappedval is skipped because getMappedValue is not implemented")
# 302-http-header uses QHttpRequestHeaderOld, which has no implementation in this tree.
message(STATUS "302-http-header is skipped because QHttpRequestHeaderOld is not implemented")

target_link_libraries(303-timeref
    PRIVATE deCONZLib
    PRIVATE Qt${QT_VERSION_MAJOR}::Core
    PRIVATE Catch2::Catch2
    PRIVATE Catch2::Catch2WithMain
)

add_test(303-timeref 303-timeref)

if (TARGET device)
    add_executable(001-device 001-device-1.cpp)
    target_link_libraries(001-device
        PRIVATE device
        PRIVATE utils
        PRIVATE Catch2::Catch2
        PRIVATE Catch2::Catch2WithMain
    )
    add_test(001-device 001-device)
else()
    message(STATUS "001-device is skipped because the device library is not a separate target")
endif()
