cmake_minimum_required(VERSION 3.16)

project(SARGate
    VERSION 1.0.0
    DESCRIPTION "Cospas-Sarsat 406 MHz beacon decoder and APRS gateway"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)

# Qt 6.4 is the floor on purpose: it is what Ubuntu 24.04 and Raspberry Pi OS
# Bookworm ship (6.4.2). Newer features are used behind version checks.
find_package(Qt6 6.4 REQUIRED COMPONENTS Gui Qml Quick QuickControls2 Multimedia Network LinguistTools)

qt_standard_project_setup()

option(SARGATE_BUILD_TESTS "Build the decoder and APRS test programs" OFF)

# ---- Decoder core (plain C++, no Qt) ----
add_library(sargate_core STATIC
    src/core/Aprs.cpp
    src/core/Aprs.h
    src/core/Bch406.cpp
    src/core/Bch406.h
    src/core/Bits.h
    src/core/Demod406.cpp
    src/core/Demod406.h
    src/core/Geo.cpp
    src/core/Geo.h
    src/core/Message406.cpp
    src/core/Message406.h
    src/core/MidTable.cpp
    src/core/MidTable.h
)
target_compile_features(sargate_core PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(sargate_core PRIVATE /W4 /utf-8)
    target_compile_definitions(sargate_core PRIVATE _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)
else()
    target_compile_options(sargate_core PRIVATE -Wall -Wextra)
endif()

# ---- QML user interface module ----
add_subdirectory(qml/SARGateUi)

# ---- Application ----
qt_add_executable(sargate
    src/main.cpp
    src/app/AppLog.cpp
    src/app/AppLog.h
    src/app/AprsGateway.cpp
    src/app/AprsGateway.h
    src/app/AudioEngine.cpp
    src/app/AudioEngine.h
    src/app/BeaconListModel.cpp
    src/app/BeaconListModel.h
    src/app/DecoderService.cpp
    src/app/DecoderService.h
    src/app/FieldNames.cpp
    src/app/FieldNames.h
    src/app/TcpLinks.cpp
    src/app/TcpLinks.h
    src/app/Types.h
    src/app/UiSettings.cpp
    src/app/UiSettings.h
)

qt_add_resources(sargate "sargate_icons"
    PREFIX "/icons"
    BASE resources/icons
    FILES
        resources/icons/sargate.png
)

# French translation, compiled and embedded as :/i18n/sargate_fr.qm.
# lupdate gets the QML files too (they belong to the sargate_ui target).
file(GLOB SARGATE_TR_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/app/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/qml/SARGateUi/*.qml
)
qt_add_translations(sargate
    TS_FILES i18n/sargate_fr.ts
    SOURCES ${SARGATE_TR_SOURCES}
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none
)

if(WIN32)
    target_sources(sargate PRIVATE resources/windows/sargate.rc)
endif()

set_target_properties(sargate PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_GUI_IDENTIFIER org.sargate.SARGate
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
)

target_compile_definitions(sargate PRIVATE SARGATE_VERSION="${PROJECT_VERSION}")
if(MSVC)
    target_compile_options(sargate PRIVATE /utf-8)
endif()

target_link_libraries(sargate PRIVATE
    sargate_core
    sargate_uiplugin
    Qt6::Gui
    Qt6::Multimedia
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# ---- Android ----
# Qt Multimedia adds RECORD_AUDIO and Qt Network adds INTERNET to the
# generated manifest; the microphone permission is requested at run time.
if(ANDROID)
    set_target_properties(sargate PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android
        QT_ANDROID_PACKAGE_NAME org.sargate.app
        QT_ANDROID_APP_NAME "SARGate"
        QT_ANDROID_APP_ICON "@drawable/ic_launcher"
        QT_ANDROID_MIN_SDK_VERSION 28
        # 34 rather than 35: Android 15 enforces edge-to-edge drawing for
        # apps targeting 35, which this layout does not handle yet.
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_VERSION_NAME ${PROJECT_VERSION}
        QT_ANDROID_VERSION_CODE 1
    )
    # Explicit as well (Qt 6.7+), in case a Qt build does not list them.
    if(COMMAND qt_add_android_permission)
        qt_add_android_permission(sargate NAME android.permission.RECORD_AUDIO)
        qt_add_android_permission(sargate NAME android.permission.INTERNET)
    endif()
endif()

if(NOT ANDROID)
    install(TARGETS sargate
        BUNDLE DESTINATION .
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID)
    install(FILES packaging/linux/sargate.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES resources/icons/sargate.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    )
    install(FILES resources/icons/sargate.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )
endif()

# ---- Tests ----
# The reference frames and bursts come from the SARGen generator sources
# (tests/reference), so the decoder is checked against an independent encoder.
if(SARGATE_BUILD_TESTS AND NOT ANDROID)
    enable_testing()
    add_library(sargate_reference STATIC
        tests/reference/Cospas406.cpp
        tests/reference/DspCommon.cpp
    )
    if(MSVC)
        target_compile_definitions(sargate_reference PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
    endif()
    add_executable(sargate_test_decoder tests/test_decoder.cpp)
    target_link_libraries(sargate_test_decoder PRIVATE sargate_core sargate_reference)
    add_executable(sargate_test_aprs tests/test_aprs.cpp)
    target_link_libraries(sargate_test_aprs PRIVATE sargate_core sargate_reference)
    if(MSVC)
        target_compile_definitions(sargate_test_decoder PRIVATE _USE_MATH_DEFINES)
    endif()
    # Decodes a WAV recording and prints the frames (SARGate and SARGen readings).
    add_executable(sargate_decode_wav tests/decode_wav.cpp)
    target_link_libraries(sargate_decode_wav PRIVATE sargate_core sargate_reference)
    add_executable(sargate_test_geo tests/test_geo.cpp tests/geo_reference.h)
    target_link_libraries(sargate_test_geo PRIVATE sargate_core)
    add_test(NAME decoder COMMAND sargate_test_decoder 2)
    add_test(NAME geo COMMAND sargate_test_geo)
    add_test(NAME aprs COMMAND sargate_test_aprs)
endif()
