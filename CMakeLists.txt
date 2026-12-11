cmake_minimum_required(VERSION 3.16 FATAL_ERROR)

# Set the project name
project(main)

# Enable testing
enable_testing()

# Set the C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_CXX_EXTENSIONS False)

# Sanitizers (cmake -DPEDDLE_SANITIZE=address,undefined). Applies to all targets.
# Use with an optimized build (e.g. RelWithDebInfo).
set(PEDDLE_SANITIZE "" CACHE STRING "Comma-separated list of sanitizers (e.g. address,undefined)")
if(PEDDLE_SANITIZE)
    if(MSVC)
        message(FATAL_ERROR "PEDDLE_SANITIZE is not supported with MSVC")
    endif()
    add_compile_options(-fsanitize=${PEDDLE_SANITIZE} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${PEDDLE_SANITIZE})
    if(PEDDLE_SANITIZE MATCHES "undefined")
        add_compile_options(-fno-sanitize-recover=undefined)
    endif()
endif()

# Add sub directories
add_subdirectory(Peddle)
add_subdirectory(Tests)

# Add the executable
add_executable(main main.cpp)
target_link_libraries(main peddle)

# Add compile options
if(MSVC)
  target_compile_options(main PUBLIC /wd4100 /wd4201 /wd4324 /wd4458)
else()
  target_compile_options(main PUBLIC -Wno-unused-parameter)
  target_compile_options(main PUBLIC -Wno-unused-variable)
endif()

# Add include paths
target_include_directories(main PUBLIC

${CMAKE_SOURCE_DIR}/.
${CMAKE_SOURCE_DIR}/Peddle
)

# Add tests (the example program; the unit tests are in Tests/Unit)
add_test(NAME Example COMMAND main)
set_tests_properties(Example PROPERTIES LABELS example)

