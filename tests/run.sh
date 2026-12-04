#!/bin/sh
# Host tests for the PiSCSI protocol code (piscsi.c + nanopb).
#
# Generates the nanopb C code and the Python Protobuf module from PiSCSI's
# piscsi_interface.proto (in the third_party/piscsi submodule), builds
# piscsi.c for this computer (not for the 68K), and runs test_protocol.py,
# which checks piscsi.c against Google's Protobuf library.
#
# Needs a C compiler, the git submodules and the project's Python
# environment (.venv with protobuf and grpcio-tools; see README.md).
set -e
cd "$(dirname "$0")/.."
OUT=tests/build
mkdir -p $OUT

# The same nanopb command as the app's build (CMakeLists.txt).
.venv/bin/python third_party/nanopb/generator/nanopb_generator.py \
    -I third_party/piscsi/proto -f proto/piscsi_interface.options \
    -D $OUT third_party/piscsi/proto/piscsi_interface.proto

cc -std=c99 -Wall -Wextra -Wno-unused-parameter -DPB_BUFFER_ONLY \
    -I tests/host -I . -I $OUT -I third_party/nanopb \
    -o $OUT/piscsi-host \
    tests/host_main.c piscsi.c $OUT/piscsi_interface.pb.c \
    third_party/nanopb/pb_common.c third_party/nanopb/pb_encode.c \
    third_party/nanopb/pb_decode.c

.venv/bin/python -m grpc_tools.protoc -I third_party/piscsi/proto \
    --python_out=$OUT third_party/piscsi/proto/piscsi_interface.proto

.venv/bin/python tests/test_protocol.py
