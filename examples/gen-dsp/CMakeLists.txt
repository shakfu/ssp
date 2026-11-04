# gen-dsp's gigaverb as one target, gvrb, in the format the option picks. Each format is a
# standalone project: as a subdirectory gvbj would add JUCE a second time, so ExternalProject.
include(ExternalProject)

if (GDSP_GVRB)
    set(_gdsp_dir gvrb)
    set(_gdsp_args -DSSP_BUILDROOT=${CMAKE_SOURCE_DIR}/buildroot/arm-rockchip-linux-gnueabihf_sdk-buildroot
            -DFETCHCONTENT_SOURCE_DIR_SSP_SDK=${CMAKE_SOURCE_DIR}/ssp-sdk)
else ()
    set(_gdsp_dir gvbj)
    set(_gdsp_args -DSSP_DEV_DIR=${CMAKE_SOURCE_DIR})
endif ()

if (CMAKE_CROSSCOMPILING)
    set(_gdsp_host OFF)
else ()
    set(_gdsp_host ON)
endif ()

ExternalProject_Add(gvrb
        SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/${_gdsp_dir}
        BINARY_DIR ${CMAKE_BINARY_DIR}/gen-dsp/${_gdsp_dir}
        CMAKE_ARGS ${_gdsp_args}
            -DSSP_HOST_BUILD=${_gdsp_host}
            -DCMAKE_C_COMPILER_LAUNCHER=${CMAKE_C_COMPILER_LAUNCHER}
            -DCMAKE_CXX_COMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}
        BUILD_ALWAYS ON  # ExternalProject does not track the sources
        INSTALL_COMMAND "")
