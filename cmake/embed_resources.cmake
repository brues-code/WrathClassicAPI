# embed_resources.cmake — embed the `!!!WrathClassicAPI` addon and the
# built-in textures as Win32 RCDATA resources.
#
# Runs at configure time. It writes two files into OUT_DIR:
#
#   embedded.rc           one `<id> RCDATA "<path>"` line per pack; rc.exe
#                         reads each gzipped pack from disk.
#   embedded_resources.h  each pack's resource ID and each file's place in
#                         it, which the DLL loads through src/embed/Resource.h:
#
#     namespace Addons::Embedded::Manifest {
#         constexpr int kResourceId = 1;
#         struct File { const char *path; int index; };
#         constexpr File kFiles[] = { ... };
#         constexpr size_t kFileCount = ...;
#     }
#     namespace Texture::Builtin::Manifest {
#         constexpr int kResourceId = 2;
#         struct File { const char *path; int index; };
#         constexpr File kFiles[] = { ... };
#         constexpr size_t kFileCount = ...;
#     }
#
# Each resource is a pack: one gzip stream of several files, which
# pack_files.cmake joins at build time into `OUT_DIR/embed/<name>.pack.gz`.
# A pack compresses each file against the files before it, so the addon text
# packs to about a quarter of its size. The DLL inflates a whole pack with
# the engine's zlib on first use (src/embed/Resource.cpp).
#
# Addon file paths are relative to the addon folder, in backslash form
# (`Util\Constants.lua`) — what src/addons/Embedded.cpp leaves after it
# strips `Interface\AddOns\<addon>\` from the path the engine asks for.
# Texture paths are relative to TEXTURES_ROOT, where each file sits at its
# game path (`Textures\UnitSelectTexture-Full.blp`), for
# src/texture/Builtin.cpp. The DLL compares both ignoring case. A file's
# index is its place in its pack, which is in path order.
#
# The `.toc` is the one file that is not embedded verbatim: its
# `## Version:` line is stamped with ADDON_VERSION into a copy under OUT_DIR,
# so a release build is a pure function of `-DWRATHCLASSICAPI_TAG` and the
# source toc stays `DEV`. The developer marker `.wrathclassicapi-dev` is never
# embedded: it must reflect on-disk presence only (see DiskHasDevMarker in
# src/addons/Embedded.cpp).
#
# Rebuild triggers: adding or removing a file reconfigures through the
# CONFIGURE_DEPENDS glob; editing the toc reconfigures through
# CMAKE_CONFIGURE_DEPENDS; editing any other file re-packs its pack through
# the pack's custom command, which recompiles the .rc through its
# OBJECT_DEPENDS.
#
# Usage:
#   embed_resources(TARGET <t> ADDON_DIR <dir> ADDON_VERSION <v>
#                   TEXTURES_ROOT <dir> OUT_DIR <dir>)

set(_EMBED_PACK_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/pack_files.cmake")

# Write `content` to `path` only when it differs, so an unchanged
# reconfigure does not touch the file and trigger a rebuild.
function(_embed_write_if_changed path content)
    set(tmp "${path}.tmp")
    file(WRITE "${tmp}" "${content}")
    configure_file("${tmp}" "${path}" COPYONLY)
    file(REMOVE "${tmp}")
endfunction()

# Add the build-time command that packs `ARGN` (absolute paths, in pack
# order) into `<out_dir>/embed/<name>.pack.gz`, and set `gz` in the caller
# to that path. The paths reach the script through a generated list file:
# the addon's paths are too long for one command line.
function(_embed_pack out_dir name)
    set(pack "${out_dir}/embed/${name}.pack")
    set(list "set(FILES\n")
    foreach(path ${ARGN})
        string(APPEND list "    [==[${path}]==]\n")
    endforeach()
    string(APPEND list ")\n")
    _embed_write_if_changed("${pack}.cmake" "${list}")
    add_custom_command(
        OUTPUT "${pack}.gz"
        COMMAND "${CMAKE_COMMAND}" "-DLIST=${pack}.cmake" "-DOUT=${pack}.gz"
                -P "${_EMBED_PACK_SCRIPT}"
        DEPENDS ${ARGN} "${pack}.cmake" "${_EMBED_PACK_SCRIPT}"
        VERBATIM)
    set(gz "${pack}.gz" PARENT_SCOPE)
endfunction()

function(embed_resources)
    cmake_parse_arguments(E "" "TARGET;ADDON_DIR;ADDON_VERSION;TEXTURES_ROOT;OUT_DIR" "" ${ARGN})

    get_filename_component(addon "${E_ADDON_DIR}" NAME)
    set(addon_id 1)
    set(textures_id 2)

    file(GLOB_RECURSE files CONFIGURE_DEPENDS RELATIVE "${E_ADDON_DIR}" "${E_ADDON_DIR}/*")
    list(FILTER files EXCLUDE REGEX "(^|/)\\.wrathclassicapi-dev$")
    list(SORT files) # deterministic indexes
    set(paths "")
    set(manifest "")
    set(index 0)
    foreach(rel ${files})
        set(abs "${E_ADDON_DIR}/${rel}")
        if(rel MATCHES "\\.toc$")
            file(READ "${abs}" toc)
            string(REGEX REPLACE "## Version:[^\n\r]*"
                   "## Version: ${E_ADDON_VERSION}" toc "${toc}")
            set(stamped "${E_OUT_DIR}/embed/${rel}")
            _embed_write_if_changed("${stamped}" "${toc}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${abs}")
            set(abs "${stamped}")
        endif()
        list(APPEND paths "${abs}")
        string(REPLACE "/" "\\\\" rel_bs "${rel}")
        string(APPEND manifest "    { \"${rel_bs}\", ${index} },\n")
        math(EXPR index "${index} + 1")
    endforeach()
    _embed_pack("${E_OUT_DIR}" "${addon}" ${paths})
    set(addon_gz "${gz}")

    file(GLOB_RECURSE textures CONFIGURE_DEPENDS RELATIVE
         "${E_TEXTURES_ROOT}" "${E_TEXTURES_ROOT}/*")
    list(SORT textures) # deterministic indexes
    set(texture_paths "")
    set(texture_manifest "")
    set(index 0)
    foreach(rel ${textures})
        list(APPEND texture_paths "${E_TEXTURES_ROOT}/${rel}")
        string(REPLACE "/" "\\\\" rel_bs "${rel}")
        string(APPEND texture_manifest "    { \"${rel_bs}\", ${index} },\n")
        math(EXPR index "${index} + 1")
    endforeach()
    _embed_pack("${E_OUT_DIR}" "Textures" ${texture_paths})
    set(textures_gz "${gz}")

    _embed_write_if_changed("${E_OUT_DIR}/embedded.rc"
"// Generated by cmake/embed_resources.cmake - do not edit.

${addon_id} RCDATA \"${addon_gz}\"
${textures_id} RCDATA \"${textures_gz}\"
")
    _embed_write_if_changed("${E_OUT_DIR}/embedded_resources.h"
"// Generated by cmake/embed_resources.cmake — do not edit.
// The RCDATA resources in embedded.rc that pack the `${addon}` addon and the
// built-in textures, and each embedded file's place in them. Load them
// through src/embed/Resource.h.

#pragma once

#include <cstddef>

namespace Addons::Embedded::Manifest {

constexpr int kResourceId = ${addon_id};

struct File {
    const char *path; // relative to the addon folder
    int index;        // its place in the pack
};

constexpr File kFiles[] = {
${manifest}};

constexpr size_t kFileCount = sizeof(kFiles) / sizeof(kFiles[0]);

} // namespace Addons::Embedded::Manifest

namespace Texture::Builtin::Manifest {

constexpr int kResourceId = ${textures_id};

struct File {
    const char *path; // the game path
    int index;        // its place in the pack
};

constexpr File kFiles[] = {
${texture_manifest}};

constexpr size_t kFileCount = sizeof(kFiles) / sizeof(kFiles[0]);

} // namespace Texture::Builtin::Manifest
")

    add_custom_target(${E_TARGET}_embed DEPENDS "${addon_gz}" "${textures_gz}")
    add_dependencies(${E_TARGET} ${E_TARGET}_embed)
    target_sources(${E_TARGET} PRIVATE "${E_OUT_DIR}/embedded.rc")
    set_source_files_properties("${E_OUT_DIR}/embedded.rc" PROPERTIES
        OBJECT_DEPENDS "${addon_gz};${textures_gz}")
endfunction()
