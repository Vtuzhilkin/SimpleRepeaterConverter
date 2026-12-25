cmake_minimum_required(VERSION 3.16)

project(Simple-Repeater-Converter-Qt VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets SerialPort)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets SerialPort)

include_directories("D:/Visual Studio 2019/Qt/CommonLargeExcimerLasers")

set(PROJECT_SOURCES
        ../../../Qt/CommonLargeExcimerLasers/Additions.h
        ../../../Qt/CommonLargeExcimerLasers/QSettingsEx.cpp
        ../../../Qt/CommonLargeExcimerLasers/QSettingsEx.h
        ../../../Qt/CommonLargeExcimerLasers/History_Thread.cpp
        ../../../Qt/CommonLargeExcimerLasers/History_Thread.h
        ../../../Qt/CommonLargeExcimerLasers/History.cpp
        ../../../Qt/CommonLargeExcimerLasers/History.h
        ../../../Qt/CommonLargeExcimerLasers/NumkeyBoardDialog.cpp
        ../../../Qt/CommonLargeExcimerLasers/NumkeyBoardDialog.h
        ../../../Qt/CommonLargeExcimerLasers/numkeyboarddialog.ui

        main.cpp
        RepeaterConverter.cpp
        RepeaterConverter.h
        RepeaterConverterThread.cpp
        RepeaterConverterThread.h
        RepeaterConverterWindow.cpp
        RepeaterConverterWindow.h
        repeaterconverterwindow.ui
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(Simple-Repeater-Converter-Qt
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET Simple-Repeater-Converter-Qt APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation
else()
    if(ANDROID)
        add_library(Simple-Repeater-Converter-Qt SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(Simple-Repeater-Converter-Qt
            ${PROJECT_SOURCES}
        )
    endif()
endif()

target_link_libraries(Simple-Repeater-Converter-Qt PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::SerialPort
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.Simple-Repeater-Converter-Qt)
endif()
set_target_properties(Simple-Repeater-Converter-Qt PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS Simple-Repeater-Converter-Qt
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(Simple-Repeater-Converter-Qt)
endif()
