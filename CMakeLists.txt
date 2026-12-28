cmake_minimum_required(VERSION 3.15)

# Read version from centralized VERSION file
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" FTIRDEX_VERSION)
string(STRIP "${FTIRDEX_VERSION}" FTIRDEX_VERSION)

project(FTIRdex VERSION ${FTIRDEX_VERSION} LANGUAGES C)

# Set C standard
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Add the libnativegui and libzipvfs subdirectories
add_subdirectory(libnativegui)
add_subdirectory(libzipvfs)

# Python through its official C API. With the stable ABI the executable needs
# python3.dll and not a given python3XX.dll, so it works with any Python >= 3.9.
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter Development.Embed)
if(NOT WIN32)
    find_package(Threads REQUIRED)
endif()

function(ftirdex_link_python target)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/FTIRdex/python_runner.c")
    if(WIN32)
        target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/FTIRdex/python_select.c")
    endif()
    if(MSVC)
        # Python.h asks the linker for python3.lib. The DLL is loaded on first use,
        # after choosing which of the installed versions to use.
        target_include_directories(${target} PRIVATE ${Python3_INCLUDE_DIRS})
        target_link_directories(${target} PRIVATE ${Python3_LIBRARY_DIRS})
        target_link_options(${target} PRIVATE /DELAYLOAD:python3.dll)
        target_link_libraries(${target} PRIVATE delayimp advapi32)
    else()
        target_link_libraries(${target} PRIVATE Python3::Python)
        if(NOT WIN32)
            target_link_libraries(${target} PRIVATE Threads::Threads)
        endif()
    endif()
endfunction()

# Add FTIRdex executable
add_executable(FTIRdex
    FTIRdex/main.c
    FTIRdex/app_state.c
    FTIRdex/gui_render.c
    FTIRdex/theme.c
)

# Include directories
target_include_directories(FTIRdex PRIVATE libnativegui FTIRdex libzipvfs/src)
target_compile_definitions(FTIRdex PRIVATE FTIRDEX_VERSION="${FTIRDEX_VERSION}")

# Windows resource files and subsystem configuration
if(WIN32)
    target_sources(FTIRdex PRIVATE FTIRdex/resource.rc)
    string(REPLACE "." "," FTIRDEX_VERSION_COMMAS "${FTIRDEX_VERSION}")
    set_source_files_properties(FTIRdex/resource.rc PROPERTIES COMPILE_DEFINITIONS "FTIRDEX_VERSION_COMMAS=${FTIRDEX_VERSION_COMMAS}")
    set_target_properties(FTIRdex PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# Headless test of the themes: ctest --test-dir build -C Release
include(CTest)
if(BUILD_TESTING)
    add_executable(test_theme FTIRdex/tests/test_theme.c FTIRdex/theme.c)
    target_include_directories(test_theme PRIVATE libnativegui FTIRdex)
    target_link_libraries(test_theme PRIVATE nativegui)
    add_test(NAME theme COMMAND test_theme)
endif()

# Link with nativegui and zipvfs static libraries
target_link_libraries(FTIRdex PRIVATE nativegui zipvfs)
ftirdex_link_python(FTIRdex)

# Copy the Python scripts and resource folder to the output directory on build
# This ensures all dependencies are local to the executable
add_custom_command(TARGET FTIRdex POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/FTIRdex/process_ftir.py" "$<TARGET_FILE_DIR:FTIRdex>/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/FTIRdex/make_ico.py" "$<TARGET_FILE_DIR:FTIRdex>/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.ico" "$<TARGET_FILE_DIR:FTIRdex>/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/JetBrainsMono-Regular.ttf" "$<TARGET_FILE_DIR:FTIRdex>/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/FTIRlib" "$<TARGET_FILE_DIR:FTIRdex>/FTIRlib"
    COMMENT "Copying Python assets, fonts and library folders to build folder"
)

# Headless tests: ctest --test-dir build -C Release
include(CTest)
if(BUILD_TESTING)
    add_executable(test_python_runner FTIRdex/tests/test_python_runner.c)
    target_include_directories(test_python_runner PRIVATE FTIRdex)
    ftirdex_link_python(test_python_runner)
    add_test(NAME python_runner COMMAND test_python_runner basics)
    add_test(NAME python_runner_quit COMMAND test_python_runner quit)
    set_tests_properties(python_runner python_runner_quit PROPERTIES TIMEOUT 60)
    add_test(NAME process_ftir COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/FTIRdex/tests/test_process_ftir.py")
    set_tests_properties(process_ftir PROPERTIES TIMEOUT 180)
    if(WIN32)
        add_executable(test_python_select FTIRdex/tests/test_python_select.c FTIRdex/python_select.c)
        target_include_directories(test_python_select PRIVATE FTIRdex)
        add_test(NAME python_select COMMAND test_python_select)
    endif()
endif()
