cmake_minimum_required(VERSION 3.20)
project(ChiTensorCModel LANGUAGES C)

add_library(chitensor_cmodel STATIC
    src/device/device.c
    src/dispatch/dispatch.c
    src/compute/matrix/ctm.c
    src/memory/scratchpad/scratchpad.c
    src/memory/cache/cache.c
    src/memory/mmu/mmu.c
    src/memory/hbm/map.c
    src/memory/direct/direct.c
    src/compute/lsu/lsu.c
    src/inference/contract.c
    src/dma/dma.c
    src/memory/ordering/ordering.c
)
add_library(ChiTensor::cmodel ALIAS chitensor_cmodel)
target_include_directories(chitensor_cmodel PUBLIC include)
target_compile_features(chitensor_cmodel PUBLIC c_std_11)
set_target_properties(chitensor_cmodel PROPERTIES C_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(chitensor_cmodel PRIVATE /W4)
else()
    target_compile_options(chitensor_cmodel PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    add_executable(hbm_burst examples/hbm_burst.c)
    target_link_libraries(hbm_burst PRIVATE ChiTensor::cmodel)
    include(CTest)
    if(BUILD_TESTING)
        foreach(module IN ITEMS device dispatch scratchpad cache mmu context ctm hbm memory lsu inference dma ordering)
            add_executable(test_${module} tests/test_${module}.c)
            target_link_libraries(test_${module} PRIVATE ChiTensor::cmodel)
            add_test(NAME cmodel.${module} COMMAND test_${module})
        endforeach()
    endif()
endif()
