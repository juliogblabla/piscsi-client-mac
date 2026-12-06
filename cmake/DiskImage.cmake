# DiskImage.cmake - a disk image (.dsk) holding several Mac files.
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
#       OUTPUT  <name>.dsk          the image, in the build directory
#       VOLUME  <volume name>       at most 27 characters
#       FILES   <file>.bin ...      MacBinary files (relative paths are in
#                                   the build directory)
#       [DEPENDS <target> ...])     targets that make those files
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
#                    -P DiskImage.cmake

if(CMAKE_SCRIPT_MODE_FILE)
    # FILES is separated with | (a ; would split the -D argument).
    string(REPLACE "|" ";" files "${FILES}")

    # The size, as Rez computes it: the files, plus 20 KB for the volume's
    # own structures (boot blocks, directory), rounded up to the next
    # multiple of 800 KB (the size of a double-sided floppy disk). Each
    # MacBinary file is a little bigger than its two forks together (a
    # 128-byte header, each fork padded to 128 bytes); add 1 KB per file
    # too, since HFS rounds each fork up to a whole 512-byte block.
    set(size 20480)
    foreach(f IN LISTS files)
        file(SIZE "${f}" fsize)
        math(EXPR size "${size} + ${fsize} + 1024")
    endforeach()
    math(EXPR size "${size} + 819200 - ${size} % 819200")
    math(EXPR kilobytes "${size} / 1024")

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

    file(REMOVE "${OUTPUT}")
    run(dd if=/dev/zero "of=${OUTPUT}" bs=1024 count=${kilobytes})
    run(${HFS_BIN}/hformat -l "${VOLUME}" "${OUTPUT}")
    run(${HFS_BIN}/hmount "${OUTPUT}")
    foreach(f IN LISTS files)
        # -m: the file is MacBinary: copy its forks, type and creator.
        # ":" is the volume's root folder.
        run(${HFS_BIN}/hcopy -m "${f}" :)
    endforeach()
    run(${HFS_BIN}/humount)
    return()
endif()

# ---------------------------------------------------------------------------
# Configure mode: the add_disk_image function

set(_DISK_IMAGE_SCRIPT "${CMAKE_CURRENT_LIST_FILE}")

# hfsutils, in Retro68's bin folder (next to Rez).
find_program(HFORMAT_PROGRAM hformat HINTS "${RETRO68_ROOT}/bin")
if(NOT HFORMAT_PROGRAM)
    message(FATAL_ERROR "hformat (hfsutils, built with Retro68) not found")
endif()
get_filename_component(_DISK_IMAGE_HFS_BIN "${HFORMAT_PROGRAM}" DIRECTORY)

function(add_disk_image target)
    cmake_parse_arguments(ARG "" "OUTPUT;VOLUME" "FILES;DEPENDS" ${ARGN})
    if(NOT ARG_OUTPUT OR NOT ARG_VOLUME OR NOT ARG_FILES)
        message(FATAL_ERROR "add_disk_image: OUTPUT, VOLUME and FILES are needed")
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

    add_custom_command(
        OUTPUT  "${output}"
        COMMAND ${CMAKE_COMMAND}
                "-DOUTPUT=${output}"
                "-DVOLUME=${ARG_VOLUME}"
                "-DHFS_BIN=${_DISK_IMAGE_HFS_BIN}"
                "-DFILES=${files_arg}"
                -P "${_DISK_IMAGE_SCRIPT}"
        DEPENDS ${files} "${_DISK_IMAGE_SCRIPT}"
        COMMENT "Building the disk image ${ARG_OUTPUT}"
        VERBATIM)
    add_custom_target(${target} ALL DEPENDS "${output}")
    if(ARG_DEPENDS)
        # Make sure the targets that make the files run first.
        add_dependencies(${target} ${ARG_DEPENDS})
    endif()
endfunction()
