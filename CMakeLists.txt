cmake_minimum_required(VERSION 3.20)
project(DjiOsmoPlayer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Multimedia MultimediaWidgets Network)

# Optional FFmpeg support for MP4 metadata track parsing
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(FFMPEG QUIET libavformat libavcodec libavutil)
endif()

set(SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/DeviceWatcher.cpp
    src/playback/VideoPlayer.cpp
    src/playback/SyncController.cpp
    src/playback/MediaFileScanner.cpp
    src/metadata/DjiMetadataParser.cpp
    src/metadata/SrtParser.cpp
    src/metadata/Mp4MetaTrackParser.cpp
    src/widgets/VideoWidget.cpp
    src/widgets/GpsMapWidget.cpp
    src/widgets/ImuOverlayWidget.cpp
    src/widgets/TimelineWidget.cpp
    src/widgets/CameraControlBar.cpp
    src/widgets/WriteToCardDialog.cpp
    src/widgets/AppearanceDialog.cpp
    src/utils/TimestampSync.cpp
)

set(HEADERS
    src/MainWindow.h
    src/DeviceWatcher.h
    src/playback/VideoPlayer.h
    src/playback/SyncController.h
    src/playback/MediaFileScanner.h
    src/metadata/DjiMetadataParser.h
    src/metadata/SrtParser.h
    src/metadata/Mp4MetaTrackParser.h
    src/metadata/MetadataTypes.h
    src/widgets/VideoWidget.h
    src/widgets/GpsMapWidget.h
    src/widgets/ImuOverlayWidget.h
    src/widgets/TimelineWidget.h
    src/widgets/CameraControlBar.h
    src/widgets/WriteToCardDialog.h
    src/widgets/AppearanceDialog.h
    src/utils/TimestampSync.h
)

add_executable(DjiOsmoPlayer WIN32
    ${SOURCES}
    ${HEADERS}
    resources/app.qrc
    $<$<PLATFORM_ID:Windows>:resources/app.rc>
)

target_link_libraries(DjiOsmoPlayer PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::Network
)

if(WIN32)
    target_link_libraries(DjiOsmoPlayer PRIVATE user32)
endif()

if(FFMPEG_FOUND)
    target_compile_definitions(DjiOsmoPlayer PRIVATE HAVE_FFMPEG)
    target_include_directories(DjiOsmoPlayer PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(DjiOsmoPlayer PRIVATE ${FFMPEG_LIBRARIES})
    message(STATUS "FFmpeg found — MP4 metadata track parsing enabled")
else()
    message(STATUS "FFmpeg not found — SRT-only metadata parsing")
endif()

target_include_directories(DjiOsmoPlayer PRIVATE src)

# Windows: copy EXE + run windeployqt into build/deploy/
if(WIN32)
    add_custom_command(TARGET DjiOsmoPlayer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/deploy"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:DjiOsmoPlayer>"
                "${CMAKE_BINARY_DIR}/deploy/"
        COMMAND "${Qt6_DIR}/../../../bin/windeployqt.exe"
                --multimedia
                --dir "${CMAKE_BINARY_DIR}/deploy"
                "$<TARGET_FILE:DjiOsmoPlayer>"
        # Bundle ffmpeg for LRF transcoding
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "C:/Users/ASUS/AppData/Local/oopz/ffmpeg.exe"
                "${CMAKE_BINARY_DIR}/deploy/ffmpeg.exe"
        COMMENT "Running windeployqt into deploy/..."
        VERBATIM
    )
endif()

# ── CPack / NSIS installer ────────────────────────────────────────────────────
set(CPACK_GENERATOR "NSIS")
set(CPACK_PACKAGE_NAME "DJI Osmo Action Player")
set(CPACK_PACKAGE_VENDOR "DJI Tools")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "DJI Osmo Player")
set(CPACK_NSIS_DISPLAY_NAME "DJI Osmo Action Player")
set(CPACK_NSIS_MUI_ICON "${CMAKE_SOURCE_DIR}/resources/app.ico")
set(CPACK_NSIS_MUI_UNIICON "${CMAKE_SOURCE_DIR}/resources/app.ico")
set(CPACK_NSIS_INSTALLED_ICON_NAME "DjiOsmoPlayer.exe")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
set(CPACK_NSIS_CREATE_ICONS_EXTRA
    "CreateShortcut '$DESKTOP\\\\DJI Osmo Action Player.lnk' '$INSTDIR\\\\DjiOsmoPlayer.exe' '' '$INSTDIR\\\\DjiOsmoPlayer.exe' 0")
set(CPACK_NSIS_DELETE_ICONS_EXTRA
    "Delete '$DESKTOP\\\\DJI Osmo Action Player.lnk'")

install(DIRECTORY "${CMAKE_BINARY_DIR}/deploy/"
        DESTINATION "."
        COMPONENT Runtime)

include(CPack)
