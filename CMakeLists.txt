cmake_minimum_required(VERSION 3.20)

set(BLS_VERSION "0.1.0" CACHE STRING "Plugin version, MAJOR.MINOR.PATCH")
if(NOT BLS_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "BLS_VERSION must be MAJOR.MINOR.PATCH, got '${BLS_VERSION}'")
endif()
project(BioshockLuggageSize VERSION ${BLS_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The placement maths builds anywhere, so its test also runs off Windows.
add_library(bls_placement STATIC src/map_scale.cpp src/placement.cpp)
target_include_directories(bls_placement PUBLIC src)

if(WIN32)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
        message(FATAL_ERROR "BioShock Remastered is 32-bit: configure with -A Win32")
    endif()
    enable_language(RC)
    # Static CRT: players need no Visual C++ redistributable.
    set_property(TARGET bls_placement PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

    add_library(BioshockLuggageSize SHARED src/main.cpp src/plugin.rc)
    target_link_libraries(BioshockLuggageSize PRIVATE bls_placement)
    target_compile_definitions(BioshockLuggageSize PRIVATE
        BLS_VERSION="${PROJECT_VERSION}"
        BLS_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        BLS_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        BLS_VERSION_PATCH=${PROJECT_VERSION_PATCH})
    set_target_properties(BioshockLuggageSize PROPERTIES
        PREFIX ""
        SUFFIX ".asi"
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(placement_test tests/placement_test.cpp)
    target_link_libraries(placement_test PRIVATE bls_placement)
    if(WIN32)
        set_property(TARGET placement_test PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    add_test(NAME placement_test COMMAND placement_test)
endif()

# The archive players unpack into the game folder.
if(WIN32)
    install(TARGETS BioshockLuggageSize RUNTIME DESTINATION Build/Final/BioPlugins)
    install(FILES dist/BioshockLuggageSize.ini DESTINATION Build/Final/BioPlugins)
    install(DIRECTORY dist/fomod DESTINATION .)
    install(FILES dist/README.txt DESTINATION . RENAME BioshockLuggageSize-README.txt)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_FILE_NAME "BioshockLuggageSize-${PROJECT_VERSION}")
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
    include(CPack)
endif()
