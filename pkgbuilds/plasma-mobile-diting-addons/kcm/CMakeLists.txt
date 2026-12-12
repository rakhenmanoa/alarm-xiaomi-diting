# SPDX-License-Identifier: GPL-3.0-or-later
# Module des réglages « Libérer la RAM de Waydroid » (plasma-settings)
cmake_minimum_required(VERSION 3.22)
project(kcm_diting_waydroid_ram LANGUAGES CXX)

find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Qml Quick)
find_package(KF6 6.0 REQUIRED COMPONENTS CoreAddons I18n KCMUtils)

kcmutils_add_qml_kcm(kcm_diting_waydroid_ram SOURCES ditingwaydroidram.cpp)

target_link_libraries(kcm_diting_waydroid_ram PRIVATE
    Qt::Core
    KF6::CoreAddons
    KF6::I18n
    KF6::KCMUtilsQuick
)
