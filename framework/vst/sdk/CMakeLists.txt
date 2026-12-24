# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2021 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

muse_create_thirdparty_module(vst3sdk)

get_property(VST3_SDK_PATH GLOBAL PROPERTY vst3sdk_SOURCE_DIR)
if (NOT VST3_SDK_PATH)
    message(FATAL_ERROR "[vst3sdk] not populated; ExtDepsManifest.cmake must run before this module")
endif()

include(GetPlatformInfo)
include(GetCompilerInfo)
include(GetBuildType)

if (BUILD_IS_DEBUG)
    target_compile_definitions(vst3sdk PRIVATE DEVELOPMENT)
else()
    target_compile_definitions(vst3sdk PRIVATE RELEASE)
endif()

if (OS_IS_WIN)
    set(PLATFORM_SRC
        ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/module_win32.cpp
        ${VST3_SDK_PATH}/public.sdk/source/common/threadchecker_win32.cpp
        ${VST3_SDK_PATH}/public.sdk/source/common/systemclipboard_win32.cpp
        ${VST3_SDK_PATH}/public.sdk/source/common/systemclipboard.h
        )
elseif(OS_IS_LIN)
    set(PLATFORM_SRC
        ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/module_linux.cpp
        ${VST3_SDK_PATH}/public.sdk/source/common/threadchecker_linux.cpp
        )
elseif(OS_IS_MAC)
    set(PLATFORM_SRC
        ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/module_mac.mm
        ${VST3_SDK_PATH}/public.sdk/source/common/threadchecker_mac.mm
        )
endif()

set(VST_BASE_SRC
    ${VST3_SDK_PATH}/base/source/baseiids.cpp
    ${VST3_SDK_PATH}/base/source/classfactoryhelpers.h
    ${VST3_SDK_PATH}/base/source/fbuffer.cpp
    ${VST3_SDK_PATH}/base/source/fbuffer.h
    ${VST3_SDK_PATH}/base/source/fcleanup.h
    ${VST3_SDK_PATH}/base/source/fcommandline.h
    ${VST3_SDK_PATH}/base/source/fdebug.cpp
    ${VST3_SDK_PATH}/base/source/fdebug.h
    ${VST3_SDK_PATH}/base/source/fdynlib.cpp
    ${VST3_SDK_PATH}/base/source/fdynlib.h
    ${VST3_SDK_PATH}/base/source/fobject.cpp
    ${VST3_SDK_PATH}/base/source/fobject.h
    ${VST3_SDK_PATH}/base/source/fstreamer.cpp
    ${VST3_SDK_PATH}/base/source/fstreamer.h
    ${VST3_SDK_PATH}/base/source/fstring.cpp
    ${VST3_SDK_PATH}/base/source/fstring.h
    ${VST3_SDK_PATH}/base/source/updatehandler.cpp
    ${VST3_SDK_PATH}/base/source/updatehandler.h
    ${VST3_SDK_PATH}/base/thread/include/fcondition.h
    ${VST3_SDK_PATH}/base/thread/include/flock.h
    ${VST3_SDK_PATH}/base/thread/source/fcondition.cpp
    ${VST3_SDK_PATH}/base/thread/source/flock.cpp
    )

set(VST_PLUGIN_INTERFACES_SRC
    ${VST3_SDK_PATH}/pluginterfaces/base/conststringtable.cpp
    ${VST3_SDK_PATH}/pluginterfaces/base/conststringtable.h
    ${VST3_SDK_PATH}/pluginterfaces/base/coreiids.cpp
    ${VST3_SDK_PATH}/pluginterfaces/base/falignpop.h
    ${VST3_SDK_PATH}/pluginterfaces/base/falignpush.h
    ${VST3_SDK_PATH}/pluginterfaces/base/fplatform.h
    ${VST3_SDK_PATH}/pluginterfaces/base/fstrdefs.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ftypes.h
    ${VST3_SDK_PATH}/pluginterfaces/base/funknown.cpp
    ${VST3_SDK_PATH}/pluginterfaces/base/funknown.h
    ${VST3_SDK_PATH}/pluginterfaces/base/futils.h
    ${VST3_SDK_PATH}/pluginterfaces/base/fvariant.h
    ${VST3_SDK_PATH}/pluginterfaces/base/geoconstants.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ibstream.h
    ${VST3_SDK_PATH}/pluginterfaces/base/icloneable.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ierrorcontext.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ipersistent.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ipluginbase.h
    ${VST3_SDK_PATH}/pluginterfaces/base/istringresult.h
    ${VST3_SDK_PATH}/pluginterfaces/base/iupdatehandler.h
    ${VST3_SDK_PATH}/pluginterfaces/base/keycodes.h
    ${VST3_SDK_PATH}/pluginterfaces/base/pluginbasefwd.h
    ${VST3_SDK_PATH}/pluginterfaces/base/smartpointer.h
    ${VST3_SDK_PATH}/pluginterfaces/base/typesizecheck.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ucolorspec.h
    ${VST3_SDK_PATH}/pluginterfaces/base/ustring.cpp
    ${VST3_SDK_PATH}/pluginterfaces/base/ustring.h
    ${VST3_SDK_PATH}/pluginterfaces/vst/ivstmidicontrollers.h
    )

set(VST_SDK_COMMON_SRC
    ${VST3_SDK_PATH}/public.sdk/source/common/commoniids.cpp
    ${VST3_SDK_PATH}/public.sdk/source/common/commonstringconvert.cpp
    ${VST3_SDK_PATH}/public.sdk/source/common/commonstringconvert.h
    ${VST3_SDK_PATH}/public.sdk/source/common/openurl.cpp
    ${VST3_SDK_PATH}/public.sdk/source/common/openurl.h
    ${VST3_SDK_PATH}/public.sdk/source/common/threadchecker.h
    ${VST3_SDK_PATH}/public.sdk/source/common/pluginview.cpp
    ${VST3_SDK_PATH}/public.sdk/source/common/pluginview.h
    ${VST3_SDK_PATH}/public.sdk/source/common/memorystream.cpp
    ${VST3_SDK_PATH}/public.sdk/source/common/memorystream.h
    ${VST3_SDK_PATH}/public.sdk/source/main/pluginfactory.cpp
    ${VST3_SDK_PATH}/public.sdk/source/main/pluginfactory.h
    )

set(VST_SDK_HOSTING_SRC
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/connectionproxy.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/connectionproxy.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/eventlist.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/eventlist.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/hostclasses.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/hostclasses.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/module.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/module.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/parameterchanges.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/parameterchanges.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/pluginterfacesupport.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/pluginterfacesupport.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/processdata.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/processdata.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/utility/optional.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/utility/stringconvert.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/utility/stringconvert.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/utility/uid.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/utility/versionparser.h
    ${VST3_SDK_PATH}/public.sdk/source/vst/vstinitiids.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/plugprovider.cpp
    ${VST3_SDK_PATH}/public.sdk/source/vst/hosting/plugprovider.h
    )

target_sources(vst3sdk PRIVATE
    ${VST_BASE_SRC}
    ${VST_PLUGIN_INTERFACES_SRC}
    ${VST_SDK_COMMON_SRC}
    ${VST_SDK_HOSTING_SRC}
    ${PLATFORM_SRC}
    )

target_include_directories(vst3sdk PUBLIC
    ${VST3_SDK_PATH}
    )

target_no_warning(vst3sdk -w)
# No warnings from its headers either
set_target_properties(vst3sdk PROPERTIES SYSTEM ON)

if (CC_IS_MSVC)
    # C++20 changed u8"" literals from const char* to const char8_t*, breaking
    # VST SDK's module_win32.cpp which passes them to functions expecting std::string.
    target_compile_options(vst3sdk PRIVATE /Zc:char8_t-)
endif()

if (CC_IS_CLANG)
    target_compile_options(vst3sdk PRIVATE -fobjc-arc)
endif()
