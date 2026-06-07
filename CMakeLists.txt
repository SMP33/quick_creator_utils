cmake_minimum_required(VERSION 3.16)

# Remove when sharing with others.
SET(CREATOR_TOOL_PATH "D:/Qt.6/Tools/QtCreator")

list(APPEND CMAKE_PREFIX_PATH ${CREATOR_TOOL_PATH})

project(quick_creator_utils)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(QtCreator REQUIRED COMPONENTS Core)
find_package(Qt6 COMPONENTS Widgets REQUIRED)

add_qtc_plugin(quick_creator_utils
  PLUGIN_DEPENDS
    QtCreator::Core
  DEPENDS
    Qt::Widgets
    QtCreator::ExtensionSystem
    QtCreator::Utils
  SOURCES
    README.md
    quick_creator_utils.cpp
    quick_creator_utilsconstants.h
    quick_creator_utilstr.h
)
