# SimpleTextFile.cmake - a text file from the source tree as a SimpleText
# document, in MacBinary.
#
# A text file in a git repository has Unix line endings (LF, or CR LF
# after a checkout on Windows), and on this computer it has no type and
# creator. On a classic Mac, a line ends with a CR, and a document opens
# in SimpleText when its type is 'TEXT' and its creator 'ttxt'. This
# module converts the line endings and has Rez write the result as
# MacBinary, which keeps the type and creator: the same Rez call that
# DiskImage.cmake uses for its .img.bin (Rez's --data copies a file into
# the data fork as it is, so the line endings are converted first).
#
# Usage, after include(cmake/SimpleTextFile.cmake):
#
#   add_simpletext_file(<target>
#       INPUT  <file>.txt           in the source directory, ASCII only
#       OUTPUT <name>.bin)          in the build directory
#
# The Mac file's name is the output's name without .bin (at most 31
# characters). The result can go in add_disk_image's FILES, with <target>
# in its DEPENDS.
#
# The text must be ASCII: the build stops at any other byte. (A Mac
# reads the bytes as MacRoman, and a UTF-8 file's accents and dashes
# would come out as wrong characters. SimpleText would need them
# converted; that is left for later.) It must also fit in SimpleText,
# which edits with TextEdit: at most 32,767 characters.
#
# Each line break becomes a hard line break in SimpleText, which wraps
# long lines to its window by itself: write each paragraph as one line.
#
# <target> is a new target, built by default (ALL), that remakes the
# document when the text changes.
#
# The same file is also the script that does it at build time (cmake -P).
#
# Nothing here is specific to PiSCSI: like DiskImage.cmake, it is meant
# to be contributed to Retro68 (ADR-0026).

# ---------------------------------------------------------------------------
# Script mode: cmake -DINPUT=... -DOUTPUT=... -DREZ=... -P SimpleTextFile.cmake

if(CMAKE_SCRIPT_MODE_FILE)
    # Check the bytes, read as hexadecimal digits, two per byte: a byte
    # that is not ASCII starts with 8 to f; a 0 byte would end CMake's
    # string below. (..)* keeps the match on a byte boundary.
    file(READ "${INPUT}" hex HEX)
    if(hex MATCHES "^(..)*([89a-f].|00)")
        string(LENGTH "${CMAKE_MATCH_0}" offset)
        math(EXPR offset "${offset} / 2 - 1")
        message(FATAL_ERROR "${INPUT}: byte ${offset} is not ASCII; "
            "a SimpleText document from add_simpletext_file must be "
            "plain ASCII")
    endif()

    # Line endings: CR LF (Windows) and LF (Unix) become CR (Mac).
    file(READ "${INPUT}" text)
    string(REPLACE "\r\n" "\r" text "${text}")
    string(REPLACE "\n" "\r" text "${text}")

    string(LENGTH "${text}" length)
    if(length GREATER 32767)
        message(FATAL_ERROR "${INPUT}: ${length} characters, more than "
            "SimpleText opens (32,767)")
    endif()

    # Rez picks MacBinary from the .bin extension and takes the data fork
    # from the converted text (--data). It needs a source file: an empty
    # one (no resources).
    set(data "${OUTPUT}.data")
    set(empty_r "${OUTPUT}.empty.r")
    file(WRITE "${data}" "${text}")
    file(WRITE "${empty_r}" "")
    execute_process(
        COMMAND ${REZ} "${empty_r}" -o "${OUTPUT}" -t TEXT -c ttxt
                --data "${data}"
        RESULT_VARIABLE result ERROR_VARIABLE errors)
    file(REMOVE "${data}" "${empty_r}")
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Rez: ${errors}")
    endif()
    return()
endif()

# ---------------------------------------------------------------------------
# Configure mode: the add_simpletext_file function

include_guard(GLOBAL)

set(_SIMPLETEXT_FILE_SCRIPT "${CMAKE_CURRENT_LIST_FILE}")

# Rez: Retro68's toolchain file sets REZ.
if(NOT REZ)
    find_program(REZ Rez HINTS "${RETRO68_ROOT}/bin")
endif()

function(add_simpletext_file target)
    cmake_parse_arguments(ARG "" "INPUT;OUTPUT" "" ${ARGN})
    if(NOT ARG_INPUT OR NOT ARG_OUTPUT)
        message(FATAL_ERROR "add_simpletext_file: INPUT and OUTPUT are needed")
    endif()
    if(NOT ARG_OUTPUT MATCHES "\\.bin$")
        message(FATAL_ERROR "add_simpletext_file: OUTPUT must end in .bin")
    endif()
    get_filename_component(name "${ARG_OUTPUT}" NAME)
    string(LENGTH "${name}" name_length)
    if(name_length GREATER 35)      # 31 + ".bin"
        message(FATAL_ERROR "add_simpletext_file: ${name}: a Mac file "
            "name has at most 31 characters (without .bin)")
    endif()

    get_filename_component(input "${ARG_INPUT}" ABSOLUTE
                           BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    get_filename_component(output "${ARG_OUTPUT}" ABSOLUTE
                           BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")

    add_custom_command(
        OUTPUT  "${output}"
        COMMAND ${CMAKE_COMMAND}
                "-DINPUT=${input}"
                "-DOUTPUT=${output}"
                "-DREZ=${REZ}"
                -P "${_SIMPLETEXT_FILE_SCRIPT}"
        DEPENDS "${input}" "${_SIMPLETEXT_FILE_SCRIPT}"
        COMMENT "Building the SimpleText document ${ARG_OUTPUT}"
        VERBATIM)
    add_custom_target(${target} ALL DEPENDS "${output}")
endfunction()
