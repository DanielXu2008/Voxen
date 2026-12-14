cmake_minimum_required(VERSION 3.25)
project(Voxen LANGUAGES CXX CUDA)

# Language standards
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CUDA_STANDARD 20)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)

# Build GPU code for the P620 (compute capability 6.1)
set(CMAKE_CUDA_ARCHITECTURES 61)
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Wno-deprecated-gpu-targets")

# Dependencies
find_package(CUDAToolkit REQUIRED)

include(FetchContent)

# IXWebSocket configuration
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(USE_TLS OFF CACHE BOOL "" FORCE)
set(USE_ZLIB OFF CACHE BOOL "" FORCE)

FetchContent_Declare(ixwebsocket
    GIT_REPOSITORY https://github.com/machinezone/IXWebSocket.git
    GIT_TAG        3d9c87b546f2eb9ac42f4f5d213ea0f191181fe7 # v13.0.0
    SYSTEM
)

FetchContent_MakeAvailable(ixwebsocket)

# DSP Library 
add_library(voxen_dsp STATIC src/fft.cu src/wav.cpp src/hps.cpp)
target_include_directories(voxen_dsp PUBLIC src)
target_link_libraries(voxen_dsp PUBLIC CUDA::cudart)

# Smoke tests
add_executable(hello smoke/hello.cpp)
add_executable(hello_cuda smoke/hello.cu)

# Tools
add_executable(gen_tone tools/gen_tone.cpp)

add_executable(pitch_track tools/pitch_track.cpp)
target_link_libraries(pitch_track PRIVATE voxen_dsp)

# Tests
add_executable(test_fft tests/test_fft.cpp) 
target_link_libraries(test_fft PRIVATE voxen_dsp)

add_executable(test_pitch tests/test_pitch.cpp) 
target_link_libraries(test_pitch PRIVATE voxen_dsp)

add_executable(test_hps tests/test_hps.cpp) 
target_link_libraries(test_hps PRIVATE voxen_dsp)

# Main application
add_executable(voxen src/main.cpp src/server.cpp src/protocol.cpp src/engine.cpp)
target_include_directories(voxen SYSTEM PRIVATE third_party/miniaudio)
target_link_libraries(voxen PRIVATE voxen_dsp ixwebsocket)

if(WIN32)
    # Exclude legacy Winsock 1.1 (avoids winsock2.h clash) and Windows min/max macros
    target_compile_definitions(voxen PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()