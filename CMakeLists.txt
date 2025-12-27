cmake_minimum_required(VERSION 3.16)

project(qt_ai_arm VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets LinguistTools)

option(USE_OPENCV_CONFIG "Use find_package(OpenCV)" OFF)

# Keep defaults aligned with cpp-opencv-dnn-pose to avoid OpenCV CUDA EXACT issues.
set(OPENCV_ROOT "C:/env/qt_gpu_msvc_opencv4.8/install" CACHE PATH "OpenCV install prefix")
set(OPENCV_ARCH "x64/vc16" CACHE STRING "OpenCV arch/toolset subdir under OPENCV_ROOT")
set(OPENCV_VERSION_SUFFIX "480" CACHE STRING "OpenCV library suffix, e.g. 480 for OpenCV 4.8.0")

if (USE_OPENCV_CONFIG)
    find_package(OpenCV REQUIRED COMPONENTS core imgproc videoio dnn imgcodecs)
endif()

# SerialPort is optional (placeholder UI still works without it)
find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS SerialPort)

set(TS_FILES qt_ai_arm_zh_CN.ts)

set(PROJECT_SOURCES
        main.cpp
        widget.cpp
        widget.h
    camera_worker.cpp
    camera_worker.h
        ${TS_FILES}
        resource.qrc
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(qt_ai_arm
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET qt_ai_arm APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    if(ANDROID)
        add_library(qt_ai_arm SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(qt_ai_arm
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()

target_link_libraries(qt_ai_arm PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

# Make source encoding consistent on Windows/MSVC (needed for non-ASCII UI strings)
target_compile_options(qt_ai_arm PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

if (Qt${QT_VERSION_MAJOR}SerialPort_FOUND)
    target_link_libraries(qt_ai_arm PRIVATE Qt${QT_VERSION_MAJOR}::SerialPort)
    target_compile_definitions(qt_ai_arm PRIVATE HAVE_QT_SERIALPORT=1)
else()
    target_compile_definitions(qt_ai_arm PRIVATE HAVE_QT_SERIALPORT=0)
endif()

if (USE_OPENCV_CONFIG)
    target_link_libraries(qt_ai_arm PRIVATE ${OpenCV_LIBS})
else()
    set(OPENCV_INCLUDE_DIR "${OPENCV_ROOT}/include")
    set(OPENCV_LIB_DIR "${OPENCV_ROOT}/${OPENCV_ARCH}/lib")

    if (NOT EXISTS "${OPENCV_INCLUDE_DIR}/opencv2/core.hpp")
        message(FATAL_ERROR "OpenCV headers not found: ${OPENCV_INCLUDE_DIR} (set OPENCV_ROOT)")
    endif()
    if (NOT EXISTS "${OPENCV_LIB_DIR}")
        message(FATAL_ERROR "OpenCV lib dir not found: ${OPENCV_LIB_DIR} (set OPENCV_ROOT/OPENCV_ARCH)")
    endif()

    target_include_directories(qt_ai_arm PRIVATE "${OPENCV_INCLUDE_DIR}")
    target_link_directories(qt_ai_arm PRIVATE "${OPENCV_LIB_DIR}")

    set(_cv_sfx "${OPENCV_VERSION_SUFFIX}")
    set(_cv_dbg "$<$<CONFIG:Debug>:d>")

    target_link_libraries(qt_ai_arm PRIVATE
        opencv_core${_cv_sfx}${_cv_dbg}
        opencv_imgproc${_cv_sfx}${_cv_dbg}
        opencv_videoio${_cv_sfx}${_cv_dbg}
        opencv_dnn${_cv_sfx}${_cv_dbg}
        opencv_imgcodecs${_cv_sfx}${_cv_dbg}
    )
endif()

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.qt_ai_arm)
endif()
set_target_properties(qt_ai_arm PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS qt_ai_arm
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(qt_ai_arm)
endif()
