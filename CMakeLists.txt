cmake_minimum_required(VERSION 3.20)
project(kate-retro-scanlines VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Default to a user-local prefix so no root access is needed.
# Override with: cmake -DCMAKE_INSTALL_PREFIX=/usr ..
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "$ENV{HOME}/.local"
        CACHE PATH "Install prefix (default: ~/.local)" FORCE)
endif()

include(GNUInstallDirs)

# ---- Dependencies ----------------------------------------------------------

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6Config REQUIRED)
find_package(KF6WidgetsAddons REQUIRED)   # for KColorButton
find_package(KF6TextEditor REQUIRED)

# ---- Plugin target ---------------------------------------------------------

add_library(katescanlineplugin MODULE
    scanlineplugin.cpp
)

# KPluginFactory requires this compile definition to set the internal
# factory symbol name. Convention: <target>_factory.
target_compile_definitions(katescanlineplugin PRIVATE
    KPLUGINFACTORY_PLUGIN_CLASS_INTERNAL_NAME=katescanlineplugin_factory
)

target_link_libraries(katescanlineplugin PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::WidgetsAddons
    KF6::TextEditor
)

# ---- Install ---------------------------------------------------------------
# Installs to <prefix>/lib/qt6/plugins/kf6/ktexteditor/
#
# For a user-local install (no root needed):
#   cmake -B build -DCMAKE_INSTALL_PREFIX=~/.local
#   cmake --build build
#   cmake --install build
#
# Kate must be able to find the plugin directory.  If using a non-standard
# prefix, add it to QT_PLUGIN_PATH before launching Kate:
#   export QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins:$QT_PLUGIN_PATH"

install(TARGETS katescanlineplugin
    LIBRARY DESTINATION "lib/qt6/plugins/kf6/ktexteditor"
)
