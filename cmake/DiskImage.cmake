# DiskImage.cmake - a disk image holding several Mac files.
#
# Retro68's Rez writes a disk image with one file in it (--cc name.dsk,
# as add_application does). This module puts several files on one image,
# the same way Rez does it (Retro68's ResourceFiles/ResourceFile.cc):
# an HFS volume made with libhfs, sized to fit the files. Here libhfs is
# used through the hfsutils commands that Retro68 builds next to Rez
# (hformat, hmount, hcopy, humount).
#
# Usage, after include(cmake/DiskImage.cmake):
#
#   add_disk_image(<target>
#       OUTPUT  <file>              the image, in the build directory
#       VOLUME  <volume name>       at most 27 characters
#       FILES   <file>.bin ...      MacBinary files (relative paths are in
#                                   the build directory)
#       [FORMAT dsk|diskcopy42]     default: dsk
#       [DESKTOP <file>.bin]        the Finder's Desktop file (MacBinary)
#       [DEPENDS <target> ...])     targets that make those files
#
# FORMAT dsk: a raw HFS volume, like Rez's .dsk (for emulators), sized as
# Rez sizes its images: a multiple of 800 KB.
#
# FORMAT diskcopy42: a Disk Copy 4.2 image, which Apple's Disk Copy opens
# on the Mac. The format only has floppy disk sizes: 800 KB, or 1440 KB if
# the files don't fit. The raw volume is converted by dsk2img
# (tools/dsk2img), built once with this computer's C compiler. On the
# Mac, the file needs type 'dImg' and creator 'dCpy', or Disk Copy won't
# open it, and a file on this computer has no type and creator: so the
# image is also written as MacBinary, <file>.bin, which keeps them (Rez
# writes it, with the image as its data fork). Decode that one on the
# Mac, or copy it onto a disk image with hfsutils' hcopy -m (ADR-0025).
#
# DESKTOP: a Desktop file for the Finder, put in the root folder as the
# invisible file "Desktop" (ADR-0027). The Finder keeps its desktop
# database, which says which icon each file gets, on each volume; on a
# volume it can't write to (a disk image that Disk Copy mounts read-only)
# it can't make one, and shows generic icons unless the volume brings its
# own. On small volumes the database is that old-format resource file
# (type 'FNDR', creator 'ERIK'); larger ones use a "Desktop DB" file that
# this module can't write, so DESKTOP is only allowed on volumes of 2 MB
# or less. Making the file is up to the caller (with Rez: PiSCSI's is
# desktop.r).
#
# <target> is a new target, built by default (ALL), that makes the image
# whenever one of the files changes.
#
# The same file is also the script that makes the image at build time
# (cmake -P), when the files exist and their sizes are known.
#
# Nothing here is specific to PiSCSI: it is meant to be contributed to
# Retro68, next to add_application.cmake (ADR-0024).

if(CMAKE_VERSION VERSION_LESS 3.14)
    message(FATAL_ERROR "DiskImage.cmake needs CMake 3.14 or later (file(SIZE))")
endif()

# ---------------------------------------------------------------------------
# Script mode: cmake -DOUTPUT=... -DVOLUME=... -DHFS_BIN=... -DFILES=a|b
#                    -DFORMAT=dsk|diskcopy42 [-DDSK2IMG=... -DREZ=...]
#                    [-DDESKTOP=...]
#                    -P DiskImage.cmake

if(CMAKE_SCRIPT_MODE_FILE)
    # FILES is separated with | (a ; would split the -D argument).
    string(REPLACE "|" ";" files "${FILES}")

    # The space needed, as Rez computes it: the files, plus 20 KB for the
    # volume's own structures (boot blocks, directory). Each MacBinary
    # file is a little bigger than its two forks together (a 128-byte
    # header, each fork padded to 128 bytes); add 1 KB per file too, since
    # HFS rounds each fork up to a whole 512-byte block.
    set(needed 20480)
    foreach(f IN LISTS files DESKTOP)
        file(SIZE "${f}" fsize)
        math(EXPR needed "${needed} + ${fsize} + 1024")
    endforeach()

    if(FORMAT STREQUAL "diskcopy42")
        # Only floppy sizes exist in the Disk Copy 4.2 format.
        if(needed LESS_EQUAL 819200)
            set(size 819200)
        elseif(needed LESS_EQUAL 1474560)
            set(size 1474560)
        else()
            message(FATAL_ERROR "${OUTPUT}: the files need ${needed} bytes, "
                "more than a Disk Copy 4.2 image holds (1440 KB)")
        endif()
        # The raw volume is made first, then converted.
        set(volume_file "${OUTPUT}.tmp.dsk")
    else()
        # Rounded up to the next multiple of 800 KB (the size of a
        # double-sided floppy disk), as Rez does.
        math(EXPR size "${needed} + 819200 - ${needed} % 819200")
        set(volume_file "${OUTPUT}")
    endif()
    math(EXPR kilobytes "${size} / 1024")

    # The old Desktop file is only used on small volumes (see DESKTOP
    # above).
    if(DESKTOP AND size GREATER 2097152)
        message(FATAL_ERROR "${OUTPUT}: DESKTOP needs a volume of 2 MB or "
            "less, and the files need ${kilobytes} KB")
    endif()

    # hmount remembers the open volume in $HOME/.hcwd, and the other
    # commands read it there: keep it next to the image, not in the
    # user's home folder.
    get_filename_component(dir "${OUTPUT}" DIRECTORY)
    set(ENV{HOME} "${dir}")

    # Run a command; stop the build if it fails.
    macro(run)
        execute_process(COMMAND ${ARGN} RESULT_VARIABLE result
                        OUTPUT_QUIET ERROR_VARIABLE errors)
        if(NOT result EQUAL 0)
            message(FATAL_ERROR "${ARGN}: ${errors}")
        endif()
    endmacro()

    file(REMOVE "${OUTPUT}" "${volume_file}")
    run(dd if=/dev/zero "of=${volume_file}" bs=1024 count=${kilobytes})
    run(${HFS_BIN}/hformat -l "${VOLUME}" "${volume_file}")
    run(${HFS_BIN}/hmount "${volume_file}")
    foreach(f IN LISTS files)
        # -m: the file is MacBinary: copy its forks, type and creator.
        # ":" is the volume's root folder.
        run(${HFS_BIN}/hcopy -m "${f}" :)
    endforeach()
    if(DESKTOP)
        # Named "Desktop" whatever the MacBinary file says, and made
        # invisible (+i; hcopy keeps the type and creator, 'FNDR' and
        # 'ERIK', from the MacBinary header).
        run(${HFS_BIN}/hcopy -m "${DESKTOP}" :Desktop)
        run(${HFS_BIN}/hattrib +i :Desktop)
    endif()
    run(${HFS_BIN}/humount)

    if(FORMAT STREQUAL "diskcopy42")
        run(${DSK2IMG} "${volume_file}" "${OUTPUT}" "${VOLUME}")
        file(REMOVE "${volume_file}")

        # The MacBinary copy, with Disk Copy's type and creator. Rez picks
        # MacBinary from the .bin extension, takes the data fork from the
        # image (--data), and names the file after the output without
        # .bin. It needs a source file: an empty one (no resources).
        set(empty_r "${OUTPUT}.empty.r")
        file(WRITE "${empty_r}" "")
        run(${REZ} "${empty_r}" -o "${OUTPUT}.bin" -t dImg -c dCpy
            --data "${OUTPUT}")
        file(REMOVE "${empty_r}")
    endif()
    return()
endif()

# ---------------------------------------------------------------------------
# Configure mode: the add_disk_image function

include_guard(GLOBAL)

set(_DISK_IMAGE_SCRIPT "${CMAKE_CURRENT_LIST_FILE}")
get_filename_component(_DISK_IMAGE_DSK2IMG_SOURCE
                       "${CMAKE_CURRENT_LIST_DIR}/../tools/dsk2img" ABSOLUTE)

# hfsutils, in Retro68's bin folder (next to Rez).
find_program(HFORMAT_PROGRAM hformat HINTS "${RETRO68_ROOT}/bin")
if(NOT HFORMAT_PROGRAM)
    message(FATAL_ERROR "hformat (hfsutils, built with Retro68) not found")
endif()
get_filename_component(_DISK_IMAGE_HFS_BIN "${HFORMAT_PROGRAM}" DIRECTORY)

# Rez, for FORMAT diskcopy42's MacBinary copy: Retro68's toolchain file
# sets REZ.
if(NOT REZ)
    find_program(REZ Rez HINTS "${RETRO68_ROOT}/bin")
endif()

# dsk2img, for FORMAT diskcopy42: a program for this computer, not for
# the Mac, so it is built as a separate CMake project, configured without
# the caller's toolchain file (as png2rez is). Added the first time it is
# needed; BUILD_ALWAYS makes a changed source rebuild it (a quick no-op
# otherwise).
function(_disk_image_dsk2img exe_var)
    set(binary_dir "${CMAKE_BINARY_DIR}/dsk2img-host")
    set(exe "${binary_dir}/dsk2img${CMAKE_HOST_EXECUTABLE_SUFFIX}")
    if(NOT TARGET dsk2img_host)
        include(ExternalProject)
        ExternalProject_Add(dsk2img_host
            SOURCE_DIR "${_DISK_IMAGE_DSK2IMG_SOURCE}"
            BINARY_DIR "${binary_dir}"
            CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release
                       -DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>
            INSTALL_COMMAND ""
            BUILD_ALWAYS TRUE
            BUILD_BYPRODUCTS "${exe}")
    endif()
    set(${exe_var} "${exe}" PARENT_SCOPE)
endfunction()

function(add_disk_image target)
    cmake_parse_arguments(ARG "" "OUTPUT;VOLUME;FORMAT;DESKTOP"
                          "FILES;DEPENDS" ${ARGN})
    if(NOT ARG_OUTPUT OR NOT ARG_VOLUME OR NOT ARG_FILES)
        message(FATAL_ERROR "add_disk_image: OUTPUT, VOLUME and FILES are needed")
    endif()
    if(NOT ARG_FORMAT)
        set(ARG_FORMAT dsk)
    endif()
    if(NOT ARG_FORMAT MATCHES "^(dsk|diskcopy42)$")
        message(FATAL_ERROR "add_disk_image: FORMAT is dsk or diskcopy42")
    endif()

    get_filename_component(output "${ARG_OUTPUT}" ABSOLUTE
                           BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    set(files "")
    foreach(f IN LISTS ARG_FILES)
        get_filename_component(f "${f}" ABSOLUTE
                               BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")
        list(APPEND files "${f}")
    endforeach()
    string(REPLACE ";" "|" files_arg "${files}")

    set(desktop_args "")
    set(desktop_file "")
    if(ARG_DESKTOP)
        get_filename_component(desktop_file "${ARG_DESKTOP}" ABSOLUTE
                               BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")
        set(desktop_args "-DDESKTOP=${desktop_file}")
    endif()

    # FORMAT diskcopy42 also needs dsk2img, built first.
    set(tool_args "")
    set(tool_files "")
    set(extra_outputs "")
    set(tool_targets "")
    if(ARG_FORMAT STREQUAL "diskcopy42")
        _disk_image_dsk2img(dsk2img)
        set(tool_args "-DDSK2IMG=${dsk2img}" "-DREZ=${REZ}")
        set(extra_outputs "${output}.bin")
        set(tool_files "${dsk2img}")
        set(tool_targets dsk2img_host)
    endif()

    add_custom_command(
        OUTPUT  "${output}" ${extra_outputs}
        COMMAND ${CMAKE_COMMAND}
                "-DOUTPUT=${output}"
                "-DVOLUME=${ARG_VOLUME}"
                "-DHFS_BIN=${_DISK_IMAGE_HFS_BIN}"
                "-DFILES=${files_arg}"
                "-DFORMAT=${ARG_FORMAT}"
                ${tool_args}
                ${desktop_args}
                -P "${_DISK_IMAGE_SCRIPT}"
        DEPENDS ${files} ${desktop_file} "${_DISK_IMAGE_SCRIPT}"
                ${tool_files}
        COMMENT "Building the disk image ${ARG_OUTPUT}"
        VERBATIM)
    add_custom_target(${target} ALL DEPENDS "${output}")
    if(ARG_DEPENDS OR tool_targets)
        # Make sure the targets that make the files (and the tool) run
        # first.
        add_dependencies(${target} ${ARG_DEPENDS} ${tool_targets})
    endif()
endfunction()
